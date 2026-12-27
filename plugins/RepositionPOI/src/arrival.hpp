// Changes where the game puts players, town portals and the red portal of Anya in a town.
//
// The maps have markers for these places. One function of the game finds the marker of a kind, and this wraps it. So the
// player or the portal is at the new place from the start. Waypoints have their own marker, which does not change.
// The red portal has no marker. The game opens it next to Anya, so this wraps the function that makes portals.
#pragma once

#include "poi.hpp"

#include <D2RLPlugin/api.h>

#include <optional>

namespace arrival {

// Call this once at load, after mover::Register(). `mutations` can be null. Returns false if this version of the game or
// D2RLoader does not fit. Then all places stay as they are.
auto Register(const D2RL::PluginContext* context, const D2RL::MutationService* mutations) -> bool;

// False if the plugin cannot move things of this kind.
auto Works(poi::Kind kind) -> bool;

// Where the stash of a town is on the map, even before the game makes it. Known after a player came into the town.
auto StashOf(int act) -> std::optional<poi::Offset>;

}
