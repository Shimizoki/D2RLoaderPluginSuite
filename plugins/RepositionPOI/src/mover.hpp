// Keeps the settings, and keeps the things in the town where the settings want them.
#pragma once

#include "app.hpp"
#include "poi.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace mover {

struct Snapshot {
	poi::AllSettings                          settings;
	std::array<std::string, poi::Pois.size()> status; // for the player
};

// Call this once at load. Returns false if D2RLoader refused a callback.
auto Register(const D2RL::PluginContext* context) -> bool;

// Any thread.
auto Read() -> Snapshot;
void Change(size_t index, const poi::Settings& settings); // the game follows within a few frames
void Save(const D2RL::PluginContext* context);

}
