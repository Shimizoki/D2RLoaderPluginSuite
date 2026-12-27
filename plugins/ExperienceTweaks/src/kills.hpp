// Sets the XP of a monster when it is killed, before the game gives it to the players.
#pragma once

#include <D2RLPlugin/api.h>

#include <optional>

namespace kills {

// Call once at load.
auto Register(const D2RL::PluginContext* context) -> bool;

// The share of XP that the game's table gives a character of this level. Game or UI thread.
auto VanillaRatio(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank, int level) -> std::optional<double>;

// The highest character level of the game, from the same table. A mod can change it. Game or UI thread.
auto MaxLevel(const D2RL::PluginContext* context, D2RL::DataTables::Bank bank) -> int;

}
