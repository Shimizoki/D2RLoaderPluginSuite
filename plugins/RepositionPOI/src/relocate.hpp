// Moves a unit at once, with the function that the game uses for Teleport. Loads a part of a map, as the game does for the
// other end of a portal.
//
// The SDK has no functions for this, so it calls the game by address. Matches() and CanLoad() compare the code at the addresses with the
// code that this was written for. If a new version of the game changes it, the plugin moves nothing.
#pragma once

#include <D2RLPlugin/api.h>

#include <cstdint>
#include <string>

namespace relocate {

auto Matches(const D2RL::PluginContext* context) -> bool;
auto CanLoad(const D2RL::PluginContext* context) -> bool;

struct Target {
	int      act;
	uint32_t level; // the place must be in it
	int      x;     // in subtiles of the world
	int      y;
	bool     canLoad; // the result of CanLoad()
};

// Asks the game to move `unit` to the free place nearest to the target, and loads the room there if necessary. `anchor` is
// a unit close to that place. Without canLoad, the game looks for the room from there. Returns the reason if the call did not work, or an empty text. Read the
// position of the unit after this, because the game takes the nearest free place.
// Host game thread only, and never while the game visits units.
auto Move(const D2RL::PluginContext* context, const D2RL::UnitService* units, D2RL::UnitHandle unit, D2RL::UnitHandle anchor, const Target& target) -> std::string;

// The game makes the NPCs of a room when a player comes close. This makes them now, for the room at x and y in the act of
// `unit`. A room that has its NPCs already does not change. Returns the reason if it did not work, or an empty text.
// The same rules as for Move().
auto Load(const D2RL::PluginContext* context, const D2RL::UnitService* units, D2RL::UnitHandle unit, int act, int x, int y) -> std::string;

// The room at x and y in an act of the game. Loads it if necessary, but without its NPCs. Null if there is none.
// Call this only if CanLoad() is true, and only on the host game thread.
auto RoomAt(const D2RL::PluginContext* context, uint8_t gameKind, void* act, int x, int y) -> D2RL::Native::ActiveRoom*;

// The same, for an act by its number. Null also if the act is not loaded.
auto RoomAt(const D2RL::PluginContext* context, const D2RL::Native::Game* game, int act, int x, int y) -> D2RL::Native::ActiveRoom*;

// The level of a room, or 0 for null. The same rules as for RoomAt().
auto LevelOf(const D2RL::PluginContext* context, D2RL::Native::ActiveRoom* room) -> int;

}
