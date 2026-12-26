// Moves a unit at once, with the function that the game uses for Teleport.
//
// The SDK has no function for this, so it calls the game by address. Matches() compares the code at the addresses with the
// code that this was written for. If a new version of the game changes it, the plugin moves nothing.
#pragma once

#include <D2RLPlugin/api.h>

#include <string>

namespace relocate {

auto Matches(const D2RL::PluginContext* context) -> bool;

// Asks the game to move `unit` to the free place nearest to x and y, in subtiles of the world. `anchor` is a unit close to
// that place: the game looks for the room there. Returns the reason if the call did not work, or an empty text. Read the
// position of the unit after this, because the game takes the nearest free place.
// Host game thread only, and never while the game visits units.
auto Move(const D2RL::PluginContext* context, const D2RL::UnitService* units, D2RL::UnitHandle unit, D2RL::UnitHandle anchor, int x, int y) -> std::string;

}
