// Temporary diagnostic: finds the game code that makes an item without a treasure class roll (armor stands, weapon racks).
// Writes to drop-log.tsv only, so it does nothing unless the log is on.
#pragma once

#include <D2RLPlugin/api.h>

#include <cstdint>

namespace trace {

// Writes the game functions that are on the stack now. Writes the bytes of each function once. Game thread.
void Callers(const D2RL::PluginContext* context) noexcept;

// Writes the address of the game's operate function with this number, and its bytes once. Game thread.
void OperateFunction(const D2RL::PluginContext* context, uint32_t number) noexcept;

}
