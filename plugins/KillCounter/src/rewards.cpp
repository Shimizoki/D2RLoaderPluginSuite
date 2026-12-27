#include "rewards.hpp"

#include "tracker.hpp"
#include "treasure.hpp"

#include <windows.h>

#include <algorithm>
#include <memory>
#include <vector>

namespace rewards {

namespace {

using app::Lock;
using app::Now;
namespace Items = D2RL::Items;

constexpr uint32_t Gold          = Items::MakeItemCode('g', 'l', 'd');
constexpr int      TreasureRolls = 16; // tries when a roll gives nothing

// One claim at a time. It ends by itself, in case the host of a TCP/IP game never answers.
constexpr uint64_t    BusyMs    = 10'000;
std::atomic<uint64_t> BusyUntil = 0;

void Log(const D2RL::PluginContext* context, const std::string& text) { context->LogError(("Reward: " + text).c_str()); }

auto PickUp(const D2RL::PluginContext* context, D2RL::PlayerHandle player, D2RL::UnitHandle unit, D2RL::ItemHandle item, bool gold) -> bool {
	if (app::Items->serviceSize < D2RL::ItemServiceGroundPickupFieldEnd) return false;
	Items::GroundPickupRequest request {};
	Items::GroundPickupResult  result {};
	request.structSize  = Items::GroundPickupRequestSize;
	request.player      = player;
	request.item        = item;
	request.maxDistance = 50;
	request.placement   = gold ? Items::GroundPickupPlacement::Automatic : Items::GroundPickupPlacement::Place;
	if (!gold) {
		request.place.structSize = Items::ItemPlaceSize;
		request.place.owner      = unit;
		request.place.container  = Items::ItemContainer::Inventory;
		request.place.placement  = Items::Placement::Automatic;
	}
	result.structSize = Items::GroundPickupResultSize;
	return app::Items->pickUpGroundItem(context, &request, &result) == Items::Result::Success;
}

struct Ground {
	std::vector<uint32_t>                             ids; // runtime ids, because handles can differ between two listings
	std::vector<std::pair<D2RL::ItemHandle, uint32_t>> fresh;
};

auto __cdecl NoteOld(const D2RL::PluginContext*, const Items::ItemInfo* info, void* data) noexcept -> D2RL::Inventory::IterationAction {
	static_cast<Ground*>(data)->ids.push_back(info->runtimeId);
	return D2RL::Inventory::IterationAction::Continue;
}

auto __cdecl NoteNew(const D2RL::PluginContext*, const Items::ItemInfo* info, void* data) noexcept -> D2RL::Inventory::IterationAction {
	auto& ground = *static_cast<Ground*>(data);
	if (std::find(ground.ids.begin(), ground.ids.end(), info->runtimeId) == ground.ids.end()) ground.fresh.emplace_back(info->handle, info->code);
	return D2RL::Inventory::IterationAction::Continue;
}

// The classes of a bank, to change for one roll. Empty if they do not look as expected, then "no drop" stays.
auto Classes(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank) -> std::span<kc::treasure::Class> {
	D2RL::DataTables::TableView table {};
	table.structSize = D2RL::DataTables::TableViewSize;
	if (app::Tables->getTable(context, bank, D2RL::DataTables::TableId::TreasureClasses, &table) != D2RL::DataTables::Result::Success || table.rows == nullptr ||
	    table.rowSize != sizeof(kc::treasure::Class)) {
		return {};
	}
	MEMORY_BASIC_INFORMATION memory {};
	if (VirtualQuery(table.rows, &memory, sizeof(memory)) == 0 || memory.Protect != PAGE_READWRITE) return {};
	// The view is read-only in the SDK: only WithoutNoDrop writes, on the game thread, and it puts the values back.
	return { const_cast<kc::treasure::Class*>(static_cast<const kc::treasure::Class*>(table.rows)), table.rowCount };
}

// Rolls the treasure class at the player without "no drop", and picks up what fell.
auto GiveTreasure(const D2RL::PluginContext* context, D2RL::PlayerHandle player, const std::string& name, int level) -> bool {
	if (app::World == nullptr) {
		Log(context, "tc= needs D2RLoader 1.4.2 or later.");
		return false;
	}
	D2RL::UnitHandle      unit = D2RL::InvalidUnitHandle;
	D2RL::Units::UnitInfo info {};
	info.structSize = sizeof(info);
	if (app::Units->handleFromPlayer(context, player, &unit) != D2RL::Units::Result::Success || app::Units->getUnitInfo(context, unit, &info) != D2RL::Units::Result::Success) return false;

	D2RL::DataTables::RowView row {};
	row.structSize = D2RL::DataTables::RowViewSize;
	if (app::Tables->findRowByName(context, info.bank, D2RL::DataTables::TableId::TreasureClasses, name.c_str(), &row) != D2RL::DataTables::Result::Success || row.rowIndex == 0) {
		Log(context, "there is no treasure class " + name);
		return false;
	}

	Ground     ground;
	const bool listed = app::Inventory->forEachGroundItem(context, player, nullptr, NoteOld, &ground) == D2RL::Inventory::Result::Success;

	D2RL::World::TreasureRollRequest roll {};
	roll.structSize    = D2RL::World::TreasureRollRequestSize;
	roll.treasureClass = row.rowIndex;
	roll.player        = unit;
	roll.source        = D2RL::InvalidUnitHandle;
	roll.levelId       = info.levelId;
	roll.x             = static_cast<int32_t>(info.x);
	roll.y             = static_cast<int32_t>(info.y);
	roll.itemLevel     = static_cast<uint32_t>(level); // 0 = the level of the area
	uint32_t count     = 0;
	{
		const auto classes = Classes(context, info.bank);
		if (classes.empty()) Log(context, "the treasure classes do not look as expected, so \"no drop\" stays.");
		const kc::treasure::WithoutNoDrop certain(classes, row.rowIndex);
		context->LogInfo(("Reward: " + name + ": \"no drop\" removed from " + std::to_string(certain.Changed()) + " of " + std::to_string(certain.Classes()) + " classes.").c_str());
		for (int i = 0; i < TreasureRolls && count == 0; ++i) {
			if (app::World->rollTreasureClass(context, &roll, &count) != D2RL::World::Result::Success) {
				Log(context, "the roll of " + name + " failed.");
				return false;
			}
		}
	}
	if (count == 0) {
		Log(context, name + " gave nothing, so the claim is not used.");
		return false;
	}
	if (listed) (void)app::Inventory->forEachGroundItem(context, player, nullptr, NoteNew, &ground);
	for (const auto& [item, code] : ground.fresh) (void)PickUp(context, player, unit, item, code == Gold); // what does not fit stays on the ground
	return true;
}

// Properties of the mods that pass their chance.
auto Properties(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank, const kc::Output& output, uint32_t seed) -> std::vector<Items::PropertySpec> {
	std::vector<Items::PropertySpec> properties;
	for (const auto& mod : output.mods) {
		if (mod.code.empty()) continue;
		const int chance = kc::ParseInt(mod.chance).value_or(0);
		seed             = seed * 1'103'515'245U + 12'345U;
		if (chance > 0 && static_cast<int>((seed >> 16) % 100) >= chance) continue;

		D2RL::DataTables::RowView row {};
		row.structSize = D2RL::DataTables::RowViewSize;
		if (app::Tables->findRowByName(context, bank, D2RL::DataTables::TableId::Properties, mod.code.c_str(), &row) != D2RL::DataTables::Result::Success) {
			Log(context, "there is no property " + mod.code);
			continue;
		}
		int parameter = kc::ParseInt(mod.param).value_or(0);
		if (!mod.param.empty() && !kc::ParseInt(mod.param)) { // a skill by its name
			D2RL::DataTables::RowView skill {};
			skill.structSize = D2RL::DataTables::RowViewSize;
			if (app::Tables->findRowByName(context, bank, D2RL::DataTables::TableId::Skills, mod.param.c_str(), &skill) == D2RL::DataTables::Result::Success) parameter = static_cast<int>(skill.rowIndex);
		}
		properties.push_back({ row.rowIndex, parameter, kc::ParseInt(mod.min).value_or(0), kc::ParseInt(mod.max).value_or(0) });
	}
	return properties;
}

auto GiveOutput(const D2RL::PluginContext* context, D2RL::PlayerHandle player, const kc::Output& output) -> bool {
	const auto request = kc::ParseOutput(output.item);
	if (!request) {
		Log(context, "cannot read the output " + output.item);
		return false;
	}
	D2RL::UnitHandle        unit = D2RL::InvalidUnitHandle;
	D2RL::Units::PlayerInfo info { .structSize = sizeof(D2RL::Units::PlayerInfo) };
	D2RL::Units::UnitInfo   where {};
	where.structSize = sizeof(where);
	if (app::Units->handleFromPlayer(context, player, &unit) != D2RL::Units::Result::Success || app::Units->getPlayerInfo(context, unit, &info) != D2RL::Units::Result::Success ||
	    app::Units->getUnitInfo(context, unit, &where) != D2RL::Units::Result::Success) {
		return false;
	}
	// lvl, plus plvl percent of the player level, as in the cube. ilvl needs an input item, and there is none.
	const int level = kc::ParseInt(output.level).value_or(0) + kc::ParseInt(output.playerLevel).value_or(0) * static_cast<int>(info.level) / 100;

	if (!request->treasureClass.empty()) return GiveTreasure(context, player, request->treasureClass, std::clamp(level, 0, 127));

	const auto     properties = Properties(context, where.bank, output, static_cast<uint32_t>(GetTickCount64()));
	const auto&    code       = request->code;
	Items::ItemCreateSpec spec {};
	spec.structSize      = Items::ItemCreateSpecSize;
	spec.code            = Items::MakeItemCode(code[0], code.size() > 1 ? code[1] : ' ', code.size() > 2 ? code[2] : ' ', code.size() > 3 ? code[3] : ' ');
	spec.quality         = static_cast<Items::Quality>(request->quality);
	spec.qualityRecordId = Items::RandomQualityRecord;
	spec.itemLevel       = static_cast<uint32_t>(std::clamp(level != 0 ? level : static_cast<int>(info.level), 1, 99));
	spec.quantity        = request->amount > 0 ? static_cast<uint32_t>(request->amount) : Items::DefaultValue;
	spec.durability      = Items::DefaultValue;
	spec.socketCount     = static_cast<uint32_t>(request->sockets);
	spec.stateFlags      = Items::ItemStateIdentified | (request->ethereal ? Items::ItemStateEthereal : 0U);
	spec.propertyCount   = static_cast<uint32_t>(properties.size());
	spec.properties      = properties.empty() ? nullptr : properties.data();
	spec.destination.structSize = Items::ItemDestinationSize;
	spec.destination.container  = Items::ItemContainer::Inventory;
	spec.destination.placement  = Items::Placement::Automatic;
	// Gold in the inventory grid does not count, so it drops and is picked up.
	const bool gold = spec.code == Gold;
	if (gold) spec.destination.container = Items::ItemContainer::Ground;

	bool any = false;
	for (int copy = 0; copy < request->copies; ++copy) {
		D2RL::ItemHandle item {};
		const auto       result = app::Items->createItem(context, player, &spec, &item);
		if (result != Items::Result::Success) {
			Log(context, "could not create " + code + ", result " + std::to_string(static_cast<uint32_t>(result)));
			break;
		}
		if (gold) (void)PickUp(context, player, unit, item, true);
		any = true;
	}
	return any;
}

struct Pending {
	D2RL::PlayerHandle player;
	kc::Reward         reward;
};

void __cdecl OnGameThread(const D2RL::PluginContext* context, void* data) noexcept {
	const std::unique_ptr<Pending> pending(static_cast<Pending*>(data));
	Finish(context, pending->reward.hash, Give(context, pending->player, pending->reward));
}

}

auto Give(const D2RL::PluginContext* context, D2RL::PlayerHandle player, const kc::Reward& reward) -> bool {
	bool first = true;
	for (const auto& output : reward.outputs) {
		if (output.item.empty()) continue;
		// Nothing is given yet if the first one fails, so the claim is not used. A later failure is only in the log.
		if (!GiveOutput(context, player, output) && first) return false;
		first = false;
	}
	return !first;
}

void Finish(const D2RL::PluginContext* context, uint64_t reward, bool given) {
	bool recorded = false;
	{
		const std::scoped_lock guard(Lock);
		Now.message = given ? "" : "The reward could not be given. Make room in the inventory, or see the log.";
		if (const auto* found = given ? Now.FindReward(reward) : nullptr; found != nullptr) {
			kc::Claim(Now.progress, *found);
			recorded = true;
		}
	}
	BusyUntil = 0;
	if (recorded) {
		tracker::Changed();
		tracker::Save(context); // a claim is written at once
	}
	app::Dirty = true;
}

void Claim(const D2RL::PluginContext* context, uint64_t reward) {
	auto pending = std::make_unique<Pending>();
	{
		const std::scoped_lock guard(Lock);
		const auto*            found = Now.FindReward(reward);
		if (found == nullptr || Now.character.empty()) return;
		const auto* monster = Now.catalog.Resolve(found->id);
		if (!kc::StateOf(Now.progress, *found, monster ? std::optional(monster->key) : std::nullopt).ready) return;
		pending->reward = *found;
	}
	if (GetTickCount64() < BusyUntil) return;
	BusyUntil = GetTickCount64() + BusyMs;
	if (tracker::ClaimFromHost(context, reward)) return;
	if (app::Inventory->getLocalPlayer(context, &pending->player) != D2RL::Inventory::Result::Success ||
	    app::Threads->runOnGameThread(context, OnGameThread, pending.get()) != D2RL::Threads::Result::Success) {
		Finish(context, reward, false);
		return;
	}
	(void)pending.release();
}

}
