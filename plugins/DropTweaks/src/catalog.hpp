// The row of each base item of the game, read from its tables after each load.
#pragma once

#include "types.hpp"

#include <D2RLPlugin/api.h>

#include <optional>
#include <string>

namespace catalog {

// Call while the plugin loads.
auto Register(const D2RL::PluginContext* context, const D2RL::DataTableService* tables, const D2RL::LifecycleService* lifecycle) -> bool;

// The row of an item code. No value if the item has no row. Any thread.
auto KindOf(const std::string& code) -> std::optional<types::Kind>;

// False until the tables are read, or if they could not be read.
auto Ready() -> bool;

}
