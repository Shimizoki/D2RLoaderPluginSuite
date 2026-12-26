// Changes where the game puts players and town portals in a town.
//
// The maps have markers for these places. One function of the game finds the marker of a kind, and this wraps it. So the
// player or the portal is at the new place from the start. Waypoints have their own marker, which does not change.
#pragma once

#include <D2RLPlugin/api.h>

namespace arrival {

// Call this once at load, after mover::Register(). `mutations` can be null. Returns false if this version of the game or
// D2RLoader does not fit. Then all places stay as they are.
auto Register(const D2RL::PluginContext* context, const D2RL::MutationService* mutations) -> bool;

// False if Register() did not work.
auto Works() -> bool;

}
