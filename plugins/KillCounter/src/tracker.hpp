// Counts kills and deaths, keeps the file of the character, and shares both with the players of a TCP/IP game.
#pragma once

#include "app.hpp"

namespace tracker {

// Registers the listeners and starts the update timer. Call once at load.
auto Start(const D2RL::PluginContext* context, const D2RL::LifecycleService* lifecycle) -> bool;

// Writes the file of the character if something changed.
void Save(const D2RL::PluginContext* context);

// The progress changed outside of the tracker, for example by a claim.
void Changed();

// In a TCP/IP game the host gives the items. True if this game is a client, after it sent the request.
auto ClaimFromHost(const D2RL::PluginContext* context, uint64_t reward) -> bool;

}
