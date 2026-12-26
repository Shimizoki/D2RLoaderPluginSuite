#include "mover.hpp"

#include "arrival.hpp"
#include "relocate.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <mutex>
#include <optional>
#include <vector>

namespace mover {

namespace {

constexpr auto     Found        = D2RL::Units::Result::Success;
constexpr uint32_t StashClass   = 267; // "Bank" in objects.txt
constexpr uint32_t EveryFrames  = 5; // the game has 25 frames per second
constexpr int      MaxTries     = 3;
constexpr int      MaxLoads     = 3;
constexpr int      CloseEnough  = 10; // the game takes the nearest free place, so it can be a bit off
constexpr int      Stray        = 14; // farther from its place than this, the unit goes back
constexpr int      StandStray   = 3;  // the same without Wander
constexpr int      StrollRadius = 4;
constexpr int      PlayerNear   = 8; // no walks while a player is this close, so nobody has to chase the unit
constexpr uint32_t IdleFrames   = 25;
constexpr uint32_t ThinkFrames  = 250; // after this time without a think, the log says so

struct Point {
	int x = 0;
	int y = 0;

	auto operator==(const Point&) const -> bool = default;
};

auto Distance(const Point& a, const Point& b) -> int { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }

std::mutex Lock; // for these two. No calls to the SDK while it is held
Snapshot   Shared { .settings = poi::Defaults(), .status = {} };

bool CanMove = false; // set at load
bool CanLoad = false;

// The rest is only for the host game thread. The frame callback and the monster AI both run there.

struct Tracked {
	D2RL::UnitHandle              unit = D2RL::InvalidUnitHandle;
	D2RL::Lifecycle::UnitIdentity identity {};
	std::optional<uint32_t>       aiRecord; // known after the first think

	std::optional<Point> home;   // where the game put it
	std::optional<Point> wanted; // where it must go
	std::optional<Point> placed; // where it landed
	bool                 moved      = false;
	bool                 playerNear = false;
	int                  tries      = 0;
	int                  loads      = 0; // tries to load the place where the game makes the unit
	uint32_t             thinks     = 0; // calls of the AI in this game
	uint32_t             refusals   = 0; // ... in which the game did not accept the pause
	uint32_t             frames     = 0; // since the unit was seen first
};

poi::AllSettings                          Settings; // a copy, so the AI needs no lock
std::array<Tracked, poi::Pois.size()>     State;
std::array<bool, poi::Towns.size()>       Checked {}; // the place of the stash
uint64_t                                  Generation = 0;
uint64_t                                  GameStart  = 0; // in ms, the time of the first event of the game

struct Seen {
	D2RL::Lifecycle::UnitIdentity identity;
	Point                         at;
};

using Units = std::vector<Seen>;
using Towns = std::array<Units, poi::Towns.size()>;

auto __cdecl OnUnit(const D2RL::PluginContext*, const D2RL::Units::UnitInfo* info, void* data) noexcept -> D2RL::Units::Visit {
	auto& towns = *static_cast<Towns*>(data);
	for (size_t i = 0; i < towns.size(); ++i) {
		if (info->levelId == poi::Towns[i].level) towns[i].push_back({ info->identity, { static_cast<int>(info->x), static_cast<int>(info->y) } });
	}
	return D2RL::Units::Visit::Continue;
}

// The units of these kinds in each town.
auto UnitsInTowns(const D2RL::PluginContext* context, uint32_t kinds) -> Towns {
	using namespace D2RL::Units;
	Towns           towns;
	const UnitQuery query {
		.structSize = UnitQuerySize,
		.flags      = SkipPlayerHelpers,
		.kindMask   = kinds,
		.classId    = D2RL::Lifecycle::InvalidUnitId,
	};
	(void)app::Units->forEachUnit(context, &query, OnUnit, &towns, nullptr);
	return towns;
}

constexpr uint32_t AllKinds = D2RL::Units::KindPlayer | D2RL::Units::KindMonster | D2RL::Units::KindObject;

auto UnitsOf(const D2RL::PluginContext* context, const poi::Poi& what) -> Units { return std::move(UnitsInTowns(context, AllKinds)[static_cast<size_t>(what.act - 1)]); }

auto FindUnit(const Units& units, D2RL::Lifecycle::UnitType type, uint32_t classId) -> std::optional<Seen> {
	const auto unit = std::ranges::find_if(units, [&](const Seen& seen) { return seen.identity.type == type && seen.identity.classId == classId; });
	return unit == units.end() ? std::nullopt : std::optional(*unit);
}

auto HandleOf(const D2RL::PluginContext* context, const Seen& unit) -> D2RL::UnitHandle {
	D2RL::UnitHandle handle = D2RL::InvalidUnitHandle;
	return app::Units->handleFromIdentity(context, &unit.identity, &handle) == Found ? handle : D2RL::InvalidUnitHandle;
}

auto PositionOf(const D2RL::PluginContext* context, D2RL::UnitHandle unit) -> std::optional<Point> {
	D2RL::Units::UnitInfo info { .structSize = D2RL::Units::UnitInfoSize };
	if (app::Units->getUnitInfo(context, unit, &info) != Found) return std::nullopt;
	return Point { static_cast<int>(info.x), static_cast<int>(info.y) };
}

auto FindPlayer(const Units& units) -> std::optional<Seen> {
	const auto unit = std::ranges::find_if(units, [](const Seen& seen) { return seen.identity.type == D2RL::Lifecycle::UnitType::Player; });
	return unit == units.end() ? std::nullopt : std::optional(*unit);
}

// The place of the stash on the map. The game makes the object only when a player is close, so before that this uses the
// place that arrival.cpp knows from the map.
auto FindStash(const Units& units, int act) -> std::optional<Point> {
	if (const auto stash = FindUnit(units, D2RL::Lifecycle::UnitType::Object, StashClass)) return stash->at;
	const auto known = arrival::StashOf(act);
	return known ? std::optional(Point { known->x, known->y }) : std::nullopt;
}

// Tries to move `what` from `at` to state.wanted. `units` are the units of the town, and `stash` is only for the log.
void Place(const D2RL::PluginContext* context, const poi::Poi& what, Tracked& state, const Units& units, const Point& stash, Point& at) {
	const std::string name   = what.name;
	const Point       wanted = *state.wanted;
	++state.tries;
	// If the plugin cannot load rooms, the game looks for the room from this unit, so take the closest one.
	const auto  anchor  = std::ranges::min_element(units, {}, [&](const Seen& seen) { return Distance(seen.at, wanted); });
	const auto  problem = anchor == units.end() ? "no unit near the place" : relocate::Move(context, app::Units, state.unit, HandleOf(context, *anchor), { what.act, poi::TownOf(what).level, wanted.x, wanted.y, CanLoad });
	const Point before  = at;
	at                  = PositionOf(context, state.unit).value_or(at);
	if (at != before) state.moved = true;
	if (Distance(at, wanted) <= CloseEnough) {
		state.placed = at;
		state.tries  = 0;
		context->LogInfo((name + " moved to " + std::to_string(at.x - stash.x) + ", " + std::to_string(at.y - stash.y) + " from the stash.").c_str());
	} else if (state.tries == MaxTries) {
		context->LogWarn(("The game did not move " + name + " to " + std::to_string(wanted.x) + ", " + std::to_string(wanted.y) + " on the map. It is at " + std::to_string(at.x) + ", " + std::to_string(at.y) + (problem.empty() ? "." : ": " + problem + ".")).c_str());
	}
}

// The game makes an NPC when a player comes close to its old place. This does not wait for that. It does not know the
// layout of the town, so it tries the place of each one until the NPC is there.
auto LoadHome(const D2RL::PluginContext* context, const poi::Poi& what, const Seen& player, const Point& stash, Units& units) -> std::optional<Seen> {
	const auto          anchor = HandleOf(context, player);
	std::optional<Seen> self;
	std::string         problem;
	for (auto home = what.homes.begin(); home != what.homes.end() && !self; ++home) {
		if (std::find(what.homes.begin(), home, *home) != home) continue; // the same as before
		problem = relocate::Load(context, app::Units, anchor, what.act, stash.x + home->x, stash.y + home->y);
		units   = UnitsOf(context, what);
		self    = FindUnit(units, D2RL::Lifecycle::UnitType::Monster, what.monster);
	}
	context->LogInfo((std::string("Loaded the old place of ") + what.name + ", which is " + (self ? "there" : "not there") + (problem.empty() ? "." : ": " + problem + ".")).c_str());
	return self;
}

// Moves the unit if it is not where it must be, and returns the text for the player. `units` are the units of its town,
// and this updates them after a change.
auto Follow(const D2RL::PluginContext* context, const poi::Poi& what, const poi::Settings& settings, Tracked& state, Units& units) -> std::string {
	const std::string name   = what.name;
	const auto        player = FindPlayer(units);
	auto              self   = FindUnit(units, D2RL::Lifecycle::UnitType::Monster, what.monster);
	const auto        stash  = FindStash(units, what.act);

	if (!player) state.loads = 0; // nobody is in the town, so try again after the return
	if (!self && player && stash && settings.custom && CanMove && CanLoad && state.loads < MaxLoads) {
		++state.loads;
		self = LoadHome(context, what, *player, *stash, units);
	}
	const auto unit = self ? HandleOf(context, *self) : D2RL::InvalidUnitHandle;
	if (unit != state.unit) {
		state.unit = unit;
		state.wanted.reset();
		state.placed.reset();
		if (unit != D2RL::InvalidUnitHandle) context->LogInfo((name + " found " + std::to_string(GetTickCount64() - GameStart) + " ms after the first frame of the game.").c_str());
	}
	if (unit != D2RL::InvalidUnitHandle) state.loads = 0;
	if (unit == D2RL::InvalidUnitHandle) {
		if (!player) return name + " is not here. Go to the town of this act.";
		return what.absent != nullptr ? what.absent : name + " is not here yet. Walk to the usual place.";
	}

	state.identity = self->identity;
	Point at       = self->at;
	if (!state.home) state.home = at;
	state.playerNear = std::ranges::any_of(units, [&](const Seen& seen) { return seen.identity.type == D2RL::Lifecycle::UnitType::Player && Distance(seen.at, at) <= PlayerNear; });
	if (!stash) return "Cannot move " + name + ": the stash was not found.";

	std::optional<Point> wanted;
	if (settings.custom) wanted = Point { stash->x + settings.x, stash->y + settings.y };
	else if (state.moved) wanted = state.home;
	if (wanted != state.wanted) {
		state.wanted = wanted;
		state.placed.reset();
		state.tries = 0;
	}
	if (state.placed && Distance(at, *state.placed) > (settings.wander ? Stray : StandStray)) state.placed.reset();

	if (wanted && !state.placed && state.tries < MaxTries && CanMove) {
		Place(context, what, state, units, *stash, at);
		units = UnitsOf(context, what);
		if (state.placed && !settings.custom) {
			state.moved = false; // at home again, so the game has the unit back
			state.wanted.reset();
			state.placed.reset();
		}
	}

	state.frames += EveryFrames;
	if (what.walks && state.frames == ThinkFrames && state.thinks == 0) context->LogWarn(("The AI of " + name + " was not seen, so Wander has no effect.").c_str());

	std::string text = name + " is at X " + std::to_string(at.x - stash->x) + ", Y " + std::to_string(at.y - stash->y) + ".";
	if (!CanMove) return "Only Wander works in this version of the game.";
	if (wanted && !state.placed && state.tries >= MaxTries) text += " The place is blocked.";
	return text;
}

// Portals and arriving players do not move later. arrival.cpp gives them their place at the start.
auto ArrivalStatus(const poi::Poi& what, const poi::Settings& settings, std::optional<poi::Offset> player) -> std::string {
	const bool portal = what.kind == poi::Kind::Portal;
	if (!arrival::Works(what.kind)) return "This does not work in this version of the game.";
	std::string text = !settings.custom ? (portal ? "Portals open at the usual place." : "You arrive at the usual place.")
	                                    : (portal ? "The next portal opens here." : "You arrive here next time.");
	if (what.kind == poi::Kind::RedPortal) text = settings.custom ? "It opens here next game." : "It opens next to Anya.";
	if (player) text += " (You: X " + std::to_string(player->x) + ", Y " + std::to_string(player->y) + ")";
	return text;
}

// Every event on the game thread starts with this.
void Update(const D2RL::PluginContext* context, uint64_t generation) {
	if (generation != Generation) {
		Generation = generation;
		State      = {};
		Checked    = {};
		GameStart  = GetTickCount64();
		context->LogInfo("A new game started.");
	}
	const std::scoped_lock guard(Lock);
	Settings = Shared.settings;
}

// Runs when the game made a monster, before it tells the clients about it. So a move here is not visible.
void __cdecl OnSpawned(const D2RL::PluginContext* context, const D2RL::Encounters::MonsterSpawnedEvent* event, void*) noexcept {
	for (size_t i = 0; i < poi::Pois.size(); ++i) {
		const auto& what  = poi::Pois[i];
		const auto  level = poi::TownOf(what).level;
		if (what.kind != poi::Kind::Npc) continue;
		if (event->classId != what.monster || event->levelId != static_cast<int32_t>(level)) continue;
		D2RL::Units::SessionInfo session { .structSize = sizeof(D2RL::Units::SessionInfo) };
		if (app::Units->getSessionInfo(context, &session) != Found) return;
		Update(context, session.generation);

		auto& state = State[i];
		Point at { event->x, event->y };
		context->LogInfo((std::string(what.name) + " was created " + std::to_string(GetTickCount64() - GameStart) + " ms after the start of the game, route " + std::to_string(static_cast<uint32_t>(event->source)) + ".").c_str());
		const bool restored = event->source == D2RL::Encounters::MonsterSpawnSource::Restored; // where it was before, maybe moved
		if (!state.home && !restored) state.home = at;
		if (!Settings[i].custom || !CanMove) return;

		const auto units = UnitsOf(context, what);
		const auto stash = FindStash(units, what.act);
		if (!stash) return; // Follow() does it when the stash is there
		state.unit   = event->monster;
		state.wanted = Point { stash->x + Settings[i].x, stash->y + Settings[i].y };
		state.placed.reset();
		state.tries = 0;
		D2RL::Units::UnitInfo info { .structSize = D2RL::Units::UnitInfoSize };
		if (app::Units->getUnitInfo(context, state.unit, &info) == Found) state.identity = info.identity;
		Place(context, what, state, units, *stash, at);
		return;
	}
}

// True if an NPC that must move is not there yet, in a town with a player.
auto IsMissing(const D2RL::PluginContext* context) -> bool {
	std::array<bool, poi::Towns.size()> missing {};
	for (size_t i = 0; i < State.size(); ++i) {
		if (poi::Pois[i].kind == poi::Kind::Npc && Settings[i].custom && State[i].unit == D2RL::InvalidUnitHandle && State[i].loads < MaxLoads) missing[static_cast<size_t>(poi::Pois[i].act - 1)] = true;
	}
	if (std::ranges::find(missing, true) == missing.end()) return false;
	const auto players = UnitsInTowns(context, D2RL::Units::KindPlayer);
	for (size_t i = 0; i < missing.size(); ++i) {
		if (missing[i] && !players[i].empty()) return true;
	}
	return false;
}

// Where the player stands, if the settings can have that position.
auto PlayerOffset(const Units& units, int act) -> std::optional<poi::Offset> {
	const auto  player = FindPlayer(units);
	const auto  stash  = FindStash(units, act);
	const auto& town   = poi::Towns[static_cast<size_t>(act - 1)];
	if (!player || !stash) return std::nullopt;
	const poi::Offset offset { player->at.x - stash->x, player->at.y - stash->y };
	return town.x.Has(offset.x) && town.y.Has(offset.y) ? std::optional(offset) : std::nullopt;
}

// Says once for each town if the map gave a wrong place for the stash.
void CheckStash(const D2RL::PluginContext* context, const Units& units, int act) {
	auto&      checked = Checked[static_cast<size_t>(act - 1)];
	const auto known   = arrival::StashOf(act);
	const auto stash   = FindUnit(units, D2RL::Lifecycle::UnitType::Object, StashClass);
	if (checked || !known || !stash) return;
	checked = true;
	if (stash->at != Point { known->x, known->y }) context->LogWarn(("The stash of Act " + std::to_string(act) + " is at " + std::to_string(stash->at.x) + ", " + std::to_string(stash->at.y) + ", but the map said " + std::to_string(known->x) + ", " + std::to_string(known->y) + ".").c_str());
}

void __cdecl OnFrame(const D2RL::PluginContext* context, const D2RL::Threads::HostFrameEvent* event, void*) noexcept {
	Update(context, event->generation);
	// Until everything is there, look in every frame. The game updates the clients after this, so an NPC does not show at
	// its old place first. One that is still missing after that, like Cain before his rescue, does not need this.
	if (event->frame % EveryFrames != 0 && !IsMissing(context)) return;
	std::array<std::string, poi::Pois.size()>                 status;
	std::array<std::optional<poi::Offset>, poi::Towns.size()>  player;
	auto                                                       towns = UnitsInTowns(context, AllKinds);
	for (size_t i = 0; i < towns.size(); ++i) {
		const int act = static_cast<int>(i) + 1;
		player[i]     = PlayerOffset(towns[i], act);
		CheckStash(context, towns[i], act);
	}
	for (size_t i = 0; i < poi::Pois.size(); ++i) {
		const auto& what  = poi::Pois[i];
		const auto  act   = static_cast<size_t>(what.act - 1);
		if (what.kind == poi::Kind::Npc) status[i] = Follow(context, what, Settings[i], State[i], towns[act]);
		else status[i] = ArrivalStatus(what, Settings[i], player[act]);
	}
	const std::scoped_lock guard(Lock);
	if (Shared.status == status && Shared.player == player) return;
	Shared.status = std::move(status);
	Shared.player = player;
	app::Dirty    = true;
}

// A short walk around the place, or a pause. The game's own walk would lead back to the old place.
auto Stroll(const D2RL::PluginContext* context, const D2RL::GameFunctions::MonsterAiCall* call, const Tracked& state) -> bool {
	constexpr auto Done = D2RL::GameFunctions::Result::Success;
	const auto     roll = [&](uint32_t range) {
		uint32_t value = 0;
		(void)app::Units->rollUnitRandom(context, call->monster, range, &value);
		return static_cast<int>(value);
	};
	if (state.playerNear || roll(3) != 0) return app::Functions->aiIdle(context, call->call, IdleFrames + static_cast<uint32_t>(roll(IdleFrames))) == Done;
	const int x = state.placed->x + roll(2 * StrollRadius + 1) - StrollRadius;
	const int y = state.placed->y + roll(2 * StrollRadius + 1) - StrollRadius;
	return app::Functions->aiMoveTo(context, call->call, D2RL::InvalidUnitHandle, x, y, D2RL::GameFunctions::AiMoveMode::Approach) == Done;
}

// True if the monster that thinks is this unit. It compares the native ID, because nothing promises that two handles of
// one unit are equal.
// `known` is the identity of that monster. The first call that needs it reads it.
auto IsUnit(const D2RL::PluginContext* context, D2RL::UnitHandle monster, const Tracked& state, std::optional<D2RL::Lifecycle::UnitIdentity>& known) -> bool {
	if (state.unit == D2RL::InvalidUnitHandle) return false;
	if (monster == state.unit) return true;
	if (!known) {
		D2RL::Units::UnitInfo info { .structSize = D2RL::Units::UnitInfoSize };
		if (app::Units->getUnitInfo(context, monster, &info) != Found) return false;
		known = info.identity;
	}
	return known->type == state.identity.type && known->id == state.identity.id;
}

// Runs for every monster of the game. After the first think of the unit, only monsters with the same AI need a lookup.
void __cdecl OnThink(const D2RL::PluginContext* context, uint32_t record, const D2RL::GameFunctions::MonsterAiCall* call, void*) noexcept {
	std::optional<D2RL::Lifecycle::UnitIdentity> known;
	for (size_t i = 0; i < State.size(); ++i) {
		if (State[i].aiRecord && *State[i].aiRecord != record) continue;
		if (!IsUnit(context, call->monster, State[i], known)) continue;
		State[i].aiRecord = record;
		if (State[i].thinks++ == 0) context->LogInfo((std::string("The AI of ") + poi::Pois[i].name + " runs, record " + std::to_string(record) + (call->monster == State[i].unit ? "." : ", with a different handle.")).c_str());
		if (!poi::Pois[i].walks) break;
		if (!Settings[i].wander) {
			const auto result = app::Functions->aiIdle(context, call->call, IdleFrames);
			if (result == D2RL::GameFunctions::Result::Success) return;
			if (State[i].refusals++ == 0) context->LogWarn((std::string("The game did not stop ") + poi::Pois[i].name + ", result " + std::to_string(static_cast<uint32_t>(result)) + ".").c_str());
		} else if (Settings[i].custom && State[i].placed) {
			if (Stroll(context, call, State[i])) return;
		}
		break;
	}
	(void)app::Functions->callPreviousFunction(context, call->call, nullptr);
}

void Load(const D2RL::PluginContext* context) {
	if (!context->EnsureConfig(poi::Format(poi::Defaults()).c_str())) context->LogWarn("Could not create the config file.");
	uint32_t size = 0;
	(void)context->ReadConfig(nullptr, 0, &size);
	if (size == 0) return;
	std::string text(size, '\0');
	if (!context->ReadConfig(text.data(), size)) return;
	const std::scoped_lock guard(Lock);
	Shared.settings = poi::Parse(text.c_str());
}

}

auto Register(const D2RL::PluginContext* context) -> bool {
	Load(context);
	CanMove = relocate::Matches(context);
	CanLoad = relocate::CanLoad(context);
	if (!CanLoad) context->LogWarn("The code that loads a part of a town is different in this version of the game. NPCs come to their new place when a player is close to the old one.");
	if (!CanMove) context->LogError("The code that moves units is different in this version of the game. Reposition POI does not move anything.");

	const D2RL::Threads::HostFrameCallbackRegistration frame {
		.structSize  = D2RL::Threads::HostFrameCallbackRegistrationSize,
		.everyFrames = 1,
		.callback    = OnFrame,
	};
	D2RL::Threads::CallbackHandle frameHandle {};
	if (app::Threads->registerHostFrameCallback(context, &frame, &frameHandle) != D2RL::Threads::Result::Success) return false;

	const D2RL::Encounters::MonsterSpawnedListenerRegistration spawned {
		.structSize = D2RL::Encounters::MonsterSpawnedListenerRegistrationSize,
		.callback   = OnSpawned,
	};
	D2RL::Encounters::ListenerHandle spawnedHandle {};
	if (app::Encounters != nullptr && app::Encounters->registerMonsterSpawnedListener(context, &spawned, &spawnedHandle) != D2RL::Encounters::Result::Success) {
		context->LogWarn("Could not listen for new monsters, so NPCs can show at their old place for a moment.");
	}

	const D2RL::GameFunctions::MonsterAiWrapRegistration think {
		.structSize = D2RL::GameFunctions::MonsterAiWrapRegistrationSize,
		.callback   = OnThink,
	};
	D2RL::GameFunctions::MonsterAiWrapHandle thinkHandle {};
	return app::Functions->wrapMonsterAi(context, &think, &thinkHandle) == D2RL::GameFunctions::Result::Success;
}

auto Read() -> Snapshot {
	const std::scoped_lock guard(Lock);
	return Shared;
}

void Change(size_t index, const poi::Settings& settings) {
	const std::scoped_lock guard(Lock);
	Shared.settings[index] = settings;
	app::Dirty             = true;
}

void Save(const D2RL::PluginContext* context) {
	if (!context->WriteConfig(poi::Format(Read().settings).c_str())) context->LogWarn("Could not save the settings.");
}

}
