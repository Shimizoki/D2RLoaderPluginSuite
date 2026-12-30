// The panel: a view with the monsters and their kills, and a view with the rewards.
#pragma once

#include "app.hpp"

namespace panel {

// Call once at load.
auto Register(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::SharedEventService* events) -> bool;

// Builds the layouts again after the game data changed. UI thread.
auto UpdateLayouts() -> bool;

auto Toggle() -> bool;
auto Reveal() -> bool; // opens the panel, and leaves an open one as it is


}
