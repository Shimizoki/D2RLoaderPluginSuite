#include "multiplier.hpp"

#include "app.hpp"
#include "report.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace multiplier {

namespace {

constexpr int    MaxTries    = 3;
constexpr size_t MaxQueued   = 256; // safety cap so a huge pack can't stall a frame

struct PendingRoll {
	uint32_t         treasureClass = 0;
	D2RL::UnitHandle player        = D2RL::InvalidUnitHandle;
	D2RL::UnitHandle source        = D2RL::InvalidUnitHandle;
	uint32_t         levelId       = 0;
	int32_t          x             = 0;
	int32_t          y             = 0;
	uint32_t         itemLevel     = 0;
	int              remaining     = 0;
	int              tries         = 0;
};

std::mutex               SettingsLock;
settings::Values         CurrentSettings = settings::Defaults();

std::mutex               StatsLock;
app::Stats               CurrentStats;

// Host game thread only:
std::vector<PendingRoll> Queue;
bool                     Rolling = false;
std::mt19937             Rng { std::random_device {}() };

bool                     ListenerWorks = false;
thread_local bool        Reported      = false; // a treasure roll event came
thread_local bool        InExtraDrop   = false;
thread_local uint32_t    ExtraDropItems = 0;
thread_local bool        BlockedDrop    = false;
thread_local void**      Container      = nullptr; // { game, object, player } of the chest or breakable in work
thread_local void**      Rack           = nullptr; // { game, object, player } of the armor stand or rack in work
thread_local bool        RackRefused    = false;   // the type weights let the rack make nothing

auto RollExtra(const settings::Values& cfg) -> int {
	std::uniform_int_distribution<int> dist(0, 9);
	return settings::ExtraRolls(cfg.extraTenths, dist(Rng));
}

auto SourceEnabled(const settings::Values& cfg, D2RL::World::TreasureSource source) -> bool {
	using enum D2RL::World::TreasureSource;
	switch (source) {
		case Monster: return cfg.monsters;
		case Chest: return cfg.chests;
		case FindItem: return cfg.findItem;
		case Quest: return cfg.quests;
		case Plugin: return cfg.pluginRolls; // our own extra rolls never get here (Rolling)
	}
	return false;
}

// True if a multiplier below 1x takes this drop away.
auto Blocks(const settings::Values& cfg) -> bool {
	std::uniform_int_distribution<int> dist(0, 9);
	return cfg.extraTenths < 0 && !settings::KeepDrop(cfg.extraTenths, dist(Rng));
}

void RecordBlocked() {
	{
		const std::scoped_lock lock(StatsLock);
		++CurrentStats.blocked;
	}
	report::Count("multiplier, blocked drop");
	app::Dirty.store(true, std::memory_order_relaxed);
}

void RecordRoll(bool ok, uint32_t items) {
	const std::scoped_lock lock(StatsLock);
	if (ok) {
		++CurrentStats.extraRolls;
		CurrentStats.extraItems += items;
	} else {
		++CurrentStats.failed;
	}
	app::Dirty.store(true, std::memory_order_relaxed);
}

void __cdecl OnHostFrame(const D2RL::PluginContext* context, const D2RL::Threads::HostFrameEvent*, void*) noexcept {
	if (Queue.empty() || app::World == nullptr) return;

	// Move current queue out so any new rolls during this frame go into the next tick.
	std::vector<PendingRoll> batch;
	batch.swap(Queue);

	Rolling = true;
	for (auto& item : batch) {
		while (item.remaining > 0) {
			D2RL::World::TreasureRollRequest request {
				.structSize    = D2RL::World::TreasureRollRequestSize,
				.treasureClass = item.treasureClass,
				.player        = item.player,
				.source        = item.source,
				.levelId       = item.source == D2RL::InvalidUnitHandle ? item.levelId : 0U,
				.x             = item.source == D2RL::InvalidUnitHandle ? item.x : 0,
				.y             = item.source == D2RL::InvalidUnitHandle ? item.y : 0,
				.itemLevel     = item.itemLevel <= 127 ? item.itemLevel : 0U,
			};
			uint32_t   count  = 0;
			const auto result = app::World->rollTreasureClass(context, &request, &count);
			if (result == D2RL::World::Result::Success) {
				--item.remaining;
				item.tries = 0;
				RecordRoll(true, count);
				report::Count("multiplier, extra roll");
				continue;
			}
			if (result == D2RL::World::Result::Busy && item.tries < MaxTries) {
				++item.tries;
				Queue.push_back(item);
				break;
			}
			// If the source unit vanished, fall back once to its saved point.
			if (item.source != D2RL::InvalidUnitHandle && item.levelId != 0) {
				item.source = D2RL::InvalidUnitHandle;
				item.tries  = 0;
				continue;
			}
			RecordRoll(false, 0);
			report::Count("multiplier, failed roll");
			break;
		}
	}
	Rolling = false;
}

}

auto Register(const D2RL::PluginContext* context) -> bool {
	if (app::Threads == nullptr) return false;
	const D2RL::Threads::HostFrameCallbackRegistration registration {
		.structSize  = D2RL::Threads::HostFrameCallbackRegistrationSize,
		.everyFrames = 1, // zero is not permitted
		.callback    = OnHostFrame,
	};
	D2RL::Threads::CallbackHandle handle = D2RL::Threads::InvalidCallbackHandle;
	return app::Threads->registerHostFrameCallback(context, &registration, &handle) == D2RL::Threads::Result::Success;
}

void OnTreasureRoll(const D2RL::PluginContext* context, const D2RL::World::TreasureRollEvent* event, D2RL::World::TreasureRollDecision* decision) noexcept {
	Reported    = true;
	BlockedDrop = false; // this roll decides for itself, by its source
	if (Rolling || event == nullptr || decision == nullptr) return;
	if (decision->action == D2RL::World::TreasureRollAction::Skip || decision->treasureClass == 0) return;

	const auto cfg = app::ReadSettings();
	if (!SourceEnabled(cfg, event->source)) return;
	// Below 1x leaves the rolls of other plugins alone: a blocked reward could be lost.
	if (event->source != D2RL::World::TreasureSource::Plugin && Blocks(cfg)) {
		decision->action = D2RL::World::TreasureRollAction::Skip;
		RecordBlocked();
		return;
	}
	if (cfg.extraTenths <= 0 || event->player == D2RL::InvalidUnitHandle) return;

	const int extra = RollExtra(cfg);
	if (extra <= 0 || Queue.size() >= MaxQueued) return;

	PendingRoll pending {
		.treasureClass = decision->treasureClass,
		.player        = event->player,
		.source        = event->unit,
		.itemLevel     = event->itemLevel,
		.remaining     = extra,
	};

	// Save the unit's position as a fallback in case the unit is removed before the next frame.
	if (app::Units != nullptr) {
		D2RL::Units::UnitInfo info { .structSize = D2RL::Units::UnitInfoSize };
		const auto            who = event->unit != D2RL::InvalidUnitHandle ? event->unit : event->player;
		if (app::Units->getUnitInfo(context, who, &info) == D2RL::Units::Result::Success) {
			pending.levelId = info.levelId;
			pending.x       = static_cast<int32_t>(info.x);
			pending.y       = static_cast<int32_t>(info.y);
		}
	}

	Queue.push_back(pending);
}

void SeesRolls() { ListenerWorks = true; }

void OnItemGeneration() noexcept {
	if (InExtraDrop) ++ExtraDropItems;
}

auto RackInWork() -> void** { return Rack; }

void RefuseRackItem() { RackRefused = true; }

auto Blocking() -> bool { return BlockedDrop; }

auto ContainerInWork() -> void** { return Container; }

auto ContainerDrop(ContainerDropFn drop, void** operate, int32_t mode) -> int64_t {
	// For the whole drop, also the extra ones: items of it can need a quality roll.
	struct InWork {
		void** const before;
		~InWork() { Container = before; }
	} const inWork { std::exchange(Container, operate) };

	// A breakable sends no roll event, so the decision is made here. A reported roll in the call takes it back.
	const bool outer = BlockedDrop;
	if (ListenerWorks && !Rolling) {
		const auto cfg = app::ReadSettings();
		BlockedDrop    = cfg.chests && Blocks(cfg);
	}
	const bool before   = std::exchange(Reported, false);
	const auto result   = drop(operate, mode);
	if (std::exchange(BlockedDrop, outer)) RecordBlocked();
	const bool reported = std::exchange(Reported, before);
	if (reported || Rolling || !ListenerWorks) return result;

	const auto cfg = app::ReadSettings();
	if (cfg.extraTenths <= 0 || !cfg.chests) return result;
	const int extra = RollExtra(cfg);
	report::Line("CONTAINER\textra=" + std::to_string(extra));

	Rolling     = true;
	InExtraDrop = true;
	for (int i = 0; i < extra; ++i) {
		ExtraDropItems = 0;
		(void)drop(operate, mode);
		RecordRoll(true, ExtraDropItems);
		report::Count("multiplier, extra container drop");
	}
	InExtraDrop = false;
	Rolling     = false;
	return result;
}

auto RackOperate(RackOperateFn operate, void** block) -> int {
	void** const before = std::exchange(Rack, block);
	const int    result = operate(block);
	Rack                = before;
	return result;
}

auto RackItem(RackItemFn make, void* game, void* room, const void* position, int32_t unknown1, int32_t unknown2, void* unknown3) -> void* {
	const auto cfg     = app::ReadSettings();
	const bool applies = Rack != nullptr && cfg.chests;
	// The operate functions of stands and racks do not use the item, so it is safe to make none.
	if (applies && Blocks(cfg)) {
		RecordBlocked();
		return nullptr;
	}
	RackRefused      = false;
	void* const item = make(game, room, position, unknown1, unknown2, unknown3);
	// With every type at never there is nothing to make more of.
	if (!applies || cfg.extraTenths <= 0 || (item == nullptr && RackRefused)) return item;
	const int extra = RollExtra(cfg);
	report::Line("RACK\textra=" + std::to_string(extra));
	for (int i = 0; i < extra; ++i) {
		const bool made = make(game, room, position, unknown1, unknown2, unknown3) != nullptr;
		RecordRoll(made, made ? 1U : 0U);
		report::Count("multiplier, extra rack item");
	}
	return item;
}

}

namespace app {

namespace {

// Names the file, so that a report shows where the write failed.
void WarnConfig(const D2RL::PluginContext* context, const char* failed) {
	std::string text = std::string("Drop Tweaks could not ") + failed + " the settings file";
	if (context->pluginConfigPath != nullptr) {
		const auto path = std::filesystem::path(context->pluginConfigPath).u8string();
		text += ": " + std::string(path.begin(), path.end());
	} else {
		text += ": D2RLoader gave no path";
	}
	context->LogWarn(text.c_str());
}

}

auto ReadSettings() -> settings::Values {
	const std::scoped_lock lock(multiplier::SettingsLock);
	return multiplier::CurrentSettings;
}

void WriteSettings(const settings::Values& values) {
	{
		const std::scoped_lock lock(multiplier::SettingsLock);
		multiplier::CurrentSettings = values;
	}
	report::SetEnabled(values.logRolls);
	Dirty.store(true, std::memory_order_relaxed);
}

void SaveSettings(const D2RL::PluginContext* context) {
	if (context == nullptr) return;
	const auto text = settings::Format(ReadSettings());
	if (!context->WriteConfig(text.c_str())) WarnConfig(context, "save");
}

void LoadSettings(const D2RL::PluginContext* context) {
	if (context == nullptr) return;
	const auto def = settings::Format(settings::Defaults());
	if (!context->EnsureConfig(def.c_str())) WarnConfig(context, "create");
	uint32_t needed = 0;
	(void)context->ReadConfig(nullptr, 0, &needed);
	if (needed == 0) {
		WriteSettings(settings::Defaults());
		return;
	}
	std::string text(needed, '\0');
	if (!context->ReadConfig(text.data(), needed, &needed)) {
		WriteSettings(settings::Defaults());
		return;
	}
	if (!text.empty() && text.back() == '\0') text.pop_back();
	WriteSettings(settings::Parse(text));
}

auto ReadStats() -> Stats {
	const std::scoped_lock lock(multiplier::StatsLock);
	return multiplier::CurrentStats;
}

auto KeepChance(std::string_view code) -> int {
	const std::scoped_lock lock(multiplier::SettingsLock);
	return clutter::KeepChance(multiplier::CurrentSettings.clutter, code);
}

auto OddsValue(rarity::Kind kind) -> int {
	const std::scoped_lock lock(multiplier::SettingsLock);
	return multiplier::CurrentSettings.odds[kind];
}

void CountRemoved() {
	{
		const std::scoped_lock lock(multiplier::StatsLock);
		++multiplier::CurrentStats.removed;
	}
	Dirty.store(true, std::memory_order_relaxed);
}

}
