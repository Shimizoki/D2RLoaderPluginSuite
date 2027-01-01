// Everything that changes gambling in the game.
#pragma once

#include <D2RLPlugin/api.h>

namespace gamble {

// Registers the listeners and the pool hook. Call once at load. False if a listener is missing.
auto Register(const D2RL::PluginContext* context) -> bool;

// Puts the game's own gamble pool back.
void Unload();

}
