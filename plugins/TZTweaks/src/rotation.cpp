#include "rotation.hpp"

#include "zone_data.hpp"

#include <d2rl_ui/alarm.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace rotation {

namespace {

using app::IsInGame;

constexpr int     MaxAttempts      = 3;
constexpr DWORD64 JoinDelayMs      = 2'000; // lets the game send its own zone first
constexpr DWORD64 RotationDelayMs  = 750;
constexpr DWORD64 VerifyDelayMs    = 1'500;
constexpr DWORD64 EditDelayMs      = 600;   // several changes in a row apply once
constexpr DWORD64 OwnPacketWindow  = 3'000; // updates this soon after a command are our own

enum class Job {
	None,
	Refresh, // turn everything off, then the wanted zone on
	Verify,  // correct only the differences
};

// The client game thread writes the packet state, and the UI thread runs the jobs.
// Never hold this lock during a call into the SDK or D2RCore.
std::mutex        Lock;
tz::Settings      Settings;
tz::PacketDecoder Decoder;
tz::LevelSet      Active;
tz::LevelSet      Native; // the last zone that the game chose itself
int               Replacement      = -1; // the zone that the plugin shows instead of Native
bool              OneOff           = false; // Replacement is the player's choice, until the next zone change
uint64_t          Period           = 0;  // the period of the plugin's own rotation that Replacement belongs to
bool              Readable         = true;
bool              Awaiting         = false; // commands were sent and no zone update came back yet
bool              Stalled          = false; // a job had to wait for that update
bool              GaveUp           = false;
Job               Pending          = Job::None;
DWORD64           PendingAt        = 0;
DWORD64           LastCommandAt    = 0;
int               Attempts         = 0;
std::string_view  Message; // a key of strings.json, or empty

ui::Alarm         Timer; // for the next pending job or the end of a rotation period

// The English name, for the log.
auto LogName(int zone) -> std::string {
	return tz::IsZone(zone) ? tz::Zones()[static_cast<size_t>(zone)].name : "none";
}

// A status text before translation. It is made under Lock and translated after it.
struct Line {
	std::string_view key;        // of strings.json, or empty for no text
	std::vector<int> zones = {}; // the first values of the text
	std::string      value = {}; // the value after them
};

auto Translate(const Line& line) -> std::string {
	if (line.key.empty()) return {};
	if (line.zones.empty()) return app::Text.Get(line.key, { line.value });
	const auto first = ZoneName(line.zones[0]);
	if (line.zones.size() == 1) return app::Text.Get(line.key, { first, line.value });
	return app::Text.Get(line.key, { first, ZoneName(line.zones[1]), line.value });
}

auto LevelList(const tz::LevelSet& levels) -> std::string {
	std::string text;
	for (const int level : levels) text += (text.empty() ? "" : ",") + std::to_string(level);
	return text.empty() ? "none" : text;
}

// The zone that the plugin must keep active, or -1 to leave the game's own zone. The caller holds Lock.
auto WantedZone() -> int {
	if (!app::Check.Ok()) return -1;
	return Settings.enabled ? Settings.zone : Replacement;
}

// The levels that must be active. Empty if the game's own zone is wanted but not known. The caller holds Lock.
auto Target() -> tz::LevelSet { return WantedZone() >= 0 ? tz::LevelsOf(WantedZone()) : Native; }

// The level cap applies only to a zone that the player chose. The caller holds Lock.
auto ActiveCap() -> int { return Settings.enabled || OneOff ? Settings.maxLevel : 0; }

// Call this after a change of Native, the allowed zones, or the zone length, and regularly while the plugin's own
// rotation runs. The caller holds Lock.
void UpdateReplacement() {
	if (!app::Check.Ok()) return;
	const auto now = static_cast<uint64_t>(std::time(nullptr));
	if (Settings.minutes > 0) {
		// The game reads its own zone length only at startup, so the plugin runs the rotation instead.
		const uint64_t period = now / (static_cast<uint64_t>(Settings.minutes) * 60);
		if (Replacement >= 0 && period == Period && (OneOff || !Settings.disabled.contains(Replacement))) return;
		OneOff      = false;
		Replacement = tz::RotationZone(Settings.disabled, Settings.minutes, period, Replacement);
		Period      = period;
		return;
	}
	if (OneOff) return; // OnServerCommand ends it when the game changes its zone
	const int native = tz::ZoneOf(Native);
	if (native < 0 || !Settings.disabled.contains(native)) {
		Replacement = -1;
	} else if (Replacement < 0 || Settings.disabled.contains(Replacement)) {
		Replacement = tz::PickZone(Settings.disabled, native, now / (static_cast<uint64_t>(tz::Data().minutes) * 60));
	}
}

// The time until the next terror zone change. The caller holds Lock.
auto Countdown() -> std::string {
	const auto left = tz::SecondsLeft(Settings.minutes > 0 ? Settings.minutes : tz::Data().minutes, static_cast<uint64_t>(std::time(nullptr)));
	char       text[32] {};
	std::snprintf(text, sizeof(text), "%d:%02d", static_cast<int>(left / 60), static_cast<int>(left % 60));
	return text;
}

// The caller holds Lock.
auto StatusLine() -> Line {
	if (!app::Check.Ok()) return { "PluginOff", {}, app::Check.Problem() };
	if (!IsInGame()) return { "NotInGame" };
	if (!Message.empty()) return { Message };
	if (!Readable) return { "Unreadable" };
	if (Pending == Job::Verify && Active != Target()) return { "Changing" };
	if (!Settings.enabled && OneOff) return { "Stays", { Replacement }, Countdown() };
	if (!Settings.enabled && Settings.minutes == 0 && Replacement >= 0) return { "OffFor", { tz::ZoneOf(Native), Replacement }, Countdown() };
	if (!Settings.enabled) return { "NextIn", {}, Countdown() };
	return {};
}

// The zone that the game chose itself, or -1 if it is not known or not allowed. The caller holds Lock.
auto AllowedNative() -> int {
	const int native = tz::ZoneOf(Native);
	return Settings.disabled.contains(native) ? -1 : native;
}

// The caller holds Lock.
void Schedule(Job job, DWORD64 delay) {
	Pending   = job;
	PendingAt = GetTickCount64() + delay;
	Attempts  = 0;
	GaveUp    = false;
}

void RunJob(const D2RL::PluginContext* context, Job job) {
	std::vector<std::string> commands;
	std::string              log;
	{
		const std::scoped_lock guard(Lock);
		if (!app::Check.Ok()) return;
		const int              wanted = WantedZone();
		const auto             target = Target();
		if (target.empty()) return;
		if (Awaiting) {
			// A paused game keeps the commands and runs all of them later. More toggles from an old state would then
			// leave a wrong zone on, so wait for the update. OnServerCommand applies the wanted zone after it.
			Message = "NoAnswer";
			if (!Stalled) log = "No terror zone update came back yet. No more commands until it does.";
			Stalled = true;
		} else if (!Readable) {
			// The command is a toggle. Without the current state it could turn off the wrong level.
			Message = "NotChanged";
			GaveUp  = true;
			log     = "Unreadable terror zone update, nothing changed. Entries: " + Decoder.Hex();
		} else if (job == Job::Verify && Active == target) {
			Message = {};
			log = "Confirmed: " + LogName(wanted >= 0 ? wanted : tz::ZoneOf(Native)) + " is the terror zone. Entries: " + Decoder.Hex();
		} else if (job == Job::Verify && Attempts >= MaxAttempts) {
			Message = "KeptOther";
			GaveUp  = true;
			log     = "Gave up. Wanted levels " + LevelList(target) + ", active levels " + LevelList(Active) + ".";
		} else {
			const int  cap = ActiveCap();
			const bool all = job == Job::Refresh;
			for (const int level : all ? Active : tz::Minus(Active, target)) commands.push_back(tz::DesecrateCommand(level, 0));
			for (const int level : all ? target : tz::Minus(target, Active)) commands.push_back(tz::DesecrateCommand(level, cap));
			log = "Active levels " + LevelList(Active) + ", changing to " + LevelList(target) + ".";
			Message = {};
			Awaiting      = !commands.empty();
			LastCommandAt = GetTickCount64();
			++Attempts;
			Pending   = Job::Verify;
			PendingAt = LastCommandAt + VerifyDelayMs;
		}
	}

	if (!log.empty()) context->LogInfo(log.c_str());
	bool accepted = false;
	for (const auto& command : commands) {
		context->LogInfo(("Running: " + command).c_str());
		if (app::Execute(command.c_str())) accepted = true;
		else context->LogWarn(("D2RLoader did not accept: " + command).c_str());
	}
	if (!commands.empty() && !accepted) {
		const std::scoped_lock guard(Lock);
		Awaiting = false; // no update can come
	}
}

// Nothing here repeats by itself. A timer runs only for a pending job or for the end of a rotation period.
void __cdecl OnTimer(const D2RL::PluginContext* context, void*) noexcept {
	Job                    job = Job::None;
	std::string            rotated;
	std::optional<DWORD64> next;
	{
		const std::scoped_lock guard(Lock);
		if (!Timer.Fire(GetTickCount64())) return;
		// The plugin's own rotation has no event for the end of a period, so check it here.
		if (Settings.minutes > 0 && !Settings.enabled && Pending != Job::Refresh && IsInGame()) {
			const int  before = Replacement;
			const bool oneOff = OneOff;
			UpdateReplacement();
			if (Replacement != before || OneOff != oneOff) {
				rotated = "Rotation: " + LogName(before) + " to " + LogName(Replacement) + ". " + std::to_string(Settings.disabled.size()) + " zones are off.";
				Schedule(Job::Refresh, 0);
			}
		}
		if (Pending != Job::None && GetTickCount64() >= PendingAt) {
			job     = Pending;
			Pending = Job::None;
		}
	}
	if (!rotated.empty()) context->LogInfo(rotated.c_str());
	if (job != Job::None && IsInGame()) RunJob(context, job);
	app::Dirty = true;

	{
		const std::scoped_lock guard(Lock);
		const auto             now = GetTickCount64();
		if (Pending != Job::None) next = PendingAt > now ? PendingAt - now : 0;
		if (Settings.minutes > 0 && !Settings.enabled && IsInGame()) {
			const auto    clock    = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
			const DWORD64 rotation = tz::SecondsLeft(Settings.minutes, clock / 1'000) * 1'000 - clock % 1'000;
			next                   = std::min(next.value_or(rotation), rotation);
		}
	}
	if (next) Wake(context, *next);
}

}

auto ZoneName(int zone) -> std::string {
	if (!tz::IsZone(zone)) return app::Text.Get("NoZone");
	const auto& entry = tz::Zones()[static_cast<size_t>(zone)];
	std::string name;
	for (const auto key : tz::NameKeys(entry.id)) {
		if (!name.empty()) name += " / ";
		name += key.starts_with("d2r:") ? app::Text.Game(key, key.substr(4)) : app::Text.Get(key);
	}
	return name.empty() ? entry.name : name; // a zone of a mod has only the name from its id
}

void Load(const D2RL::PluginContext* context) {
	// Assigned once, so that the game thread does not see the defaults while a changed file is read.
	const auto use = [](const auto& settings) {
		const std::scoped_lock guard(Lock);
		Settings = settings;
	};
	if (!app::Check.Ok()) return use(decltype(Settings) {});
	if (!context->EnsureConfig(tz::FormatSettings({}).c_str())) context->LogWarn("Could not create the config file.");
	uint32_t size = 0;
	(void)context->ReadConfig(nullptr, 0, &size);
	std::string text(size, '\0');
	if (size == 0 || !context->ReadConfig(text.data(), size)) return use(decltype(Settings) {});
	use(tz::ParseSettings(text.c_str()));
}

void Save(const D2RL::PluginContext* context) {
	std::string text;
	{
		const std::scoped_lock guard(Lock);
		if (!app::Check.Ok()) return;
		text = tz::FormatSettings(Settings);
	}
	if (!context->WriteConfig(text.c_str())) context->LogWarn("Could not save the settings.");
}

auto Read() -> Snapshot {
	const bool inGame = IsInGame();
	Snapshot   now;
	Line       status;
	Line       list;
	{
		const std::scoped_lock guard(Lock);
		now    = { .settings = Settings, .changing = Pending != Job::None || Awaiting, .wanted = WantedZone(), .cap = ActiveCap(), .allowedNative = AllowedNative(), .problem = app::Check.Problem() };
		status = StatusLine();
		if (Readable && inGame) now.active = tz::ZoneOf(Active);
		if (!now.problem.empty()) list = { "PluginOff", {}, now.problem };
		else if (!Message.empty()) list = { Message };
		else if (Settings.enabled) list = { "Forced", { Settings.zone } };
		else if (inGame && Settings.minutes == 0 && !OneOff && Replacement >= 0 && Pending == Job::None) list = { "Replaced", { tz::ZoneOf(Native) } };
		else list = status;
	}
	now.status     = Translate(status);
	now.listStatus = Translate(list);
	return now;
}

// Without Force, the chosen zone stays only until the next zone change.
void Choose(const tz::Choice& choice) {
	const std::scoped_lock guard(Lock);
	if (!app::Check.Ok()) return;
	const int capBefore = ActiveCap();
	Settings.enabled  = choice.force;
	Settings.zone     = choice.zone;
	Settings.maxLevel = choice.cap;
	Settings.minutes  = choice.minutes;
	Message = {};

	// The game's own zone without a cap needs nothing from the plugin.
	const bool native = Settings.minutes == 0 && Settings.maxLevel == 0 && choice.zone == tz::ZoneOf(Native) && !Settings.disabled.contains(choice.zone);
	OneOff            = IsInGame() && !Settings.enabled && !native;
	Replacement       = OneOff ? choice.zone : -1;
	if (OneOff && Settings.minutes > 0) Period = static_cast<uint64_t>(std::time(nullptr)) / (static_cast<uint64_t>(Settings.minutes) * 60);
	UpdateReplacement();
	if (IsInGame() && (Awaiting || Active != Target() || ActiveCap() != capBefore)) Schedule(Job::Refresh, 0);
}

auto Allow(const tz::ZoneSet& zones, bool flip) -> bool {
	const std::scoped_lock guard(Lock);
	if (!app::Check.Ok()) return false;
	Message = {};
	// A click turns a zone off only if it is on, and an act only if all of its zones are on.
	const bool allowed = !flip || std::any_of(zones.begin(), zones.end(), [](int zone) { return Settings.disabled.contains(zone); });
	const int  before  = WantedZone();
	if (!tz::SetAllowed(Settings.disabled, zones, allowed)) {
		Message = "MustStay";
		return false;
	}
	if (!allowed && zones.contains(Replacement)) OneOff = false;
	UpdateReplacement();
	if (WantedZone() != before) Schedule(Job::Refresh, EditDelayMs);
	return true;
}

void Wake(const D2RL::PluginContext* context, uint64_t delay) {
	{
		const std::scoped_lock guard(Lock);
		if (!Timer.Request(GetTickCount64() + delay)) return;
	}
	if (app::Threads->runOnUiThreadAfter(context, static_cast<uint32_t>(delay), OnTimer, nullptr) == D2RL::Threads::Result::Success) return;
	context->LogWarn("Could not queue the terror zone update.");
	const std::scoped_lock guard(Lock);
	Timer.Failed();
}

void __cdecl OnServerCommand(const D2RL::PluginContext* context, const D2RL::Network::ServerCommandEvent* event, void*) noexcept {
	if (!D2RL::Network::HasServerCommandEventField(event, D2RL::Network::ServerCommandEventRequiredSize) || event->opcode != DesecrateOpcode) return;

	if (!app::Check.Ok()) return;
	if (!tz::PacketDecoder::ValidShape(event->bytes, event->size)) {
		app::Check.Fail(context, "the terror zone update of the game has a new format");
		app::Dirty = true;
		return;
	}

	std::string log;
	{
		const std::scoped_lock guard(Lock);
		const int              before = Decoder.Offset();
		if (!Decoder.Add(event->bytes, event->size)) return;
		Readable         = Decoder.Levels(Active);
		Awaiting         = false;
		if (Stalled) {
			// The late commands run now. Let all of their updates arrive, then apply the wanted zone once.
			Stalled       = false;
			LastCommandAt = GetTickCount64();
			Message = {};
			Schedule(Job::Refresh, VerifyDelayMs);
			log = "The late terror zone update came. Applying the wanted zone again.";
		}
		if (before < 0 && Decoder.Offset() >= 0) {
			log = "Terror zone level IDs are at entry offset " + std::to_string(Decoder.Offset()) + ". Entries: " + Decoder.Hex();
		}

		if (Readable && GetTickCount64() - LastCommandAt > OwnPacketWindow) {
			// The game can add its new zone beside the one from the plugin. The plugin's zone alone is not the game's choice.
			const auto   ours = tz::LevelsOf(WantedZone());
			tz::LevelSet chosen;
			bool         ended = false; // the game changed its zone, so the plugin's zone must go
			if (tz::ZoneOf(Active) >= 0) {
				if (Native.empty() || Active != ours) chosen = Active;
			} else if (const auto rest = tz::Minus(Active, ours); tz::ZoneOf(rest) >= 0) {
				chosen = rest;
			}
			if (!chosen.empty() && chosen != Native) {
				Native      = chosen;
				GaveUp      = false;
				if (Settings.minutes == 0) {
					ended       = Replacement >= 0;
					Replacement = -1;
					OneOff      = false;
				}
			}
			UpdateReplacement();
			if ((WantedZone() >= 0 || ended) && !GaveUp && Pending == Job::None && Active != Target()) {
				Schedule(Job::Verify, RotationDelayMs);
			}
		}
	}
	if (!log.empty()) context->LogInfo(log.c_str());
	Wake(context, 0);
}

void __cdecl OnGameplay(const D2RL::PluginContext* context, const D2RL::Lifecycle::GameplayEvent* event, void*) noexcept {
	if (!D2RL::Lifecycle::HasGameplayEventField(event, D2RL::Lifecycle::GameplayEventRequiredSize)) return;
	bool wake = false;
	{
		const std::scoped_lock guard(Lock);
		if (event->kind == D2RL::Lifecycle::GameplayEventKind::GameLeft) {
			Decoder.Reset();
			Active.clear();
			Native.clear();
			Replacement = -1;
			OneOff      = false;
			Message = {};
			Readable      = true;
			Awaiting      = false;
			Stalled       = false;
			Pending       = Job::None;
			LastCommandAt = 0;
		} else if (event->kind == D2RL::Lifecycle::GameplayEventKind::LocalPlayerReady) {
			UpdateReplacement();
			if (WantedZone() >= 0) Schedule(Job::Refresh, JoinDelayMs);
			wake = true;
		}
	}
	app::Dirty = true;
	if (wake) Wake(context, 0);
}

}
