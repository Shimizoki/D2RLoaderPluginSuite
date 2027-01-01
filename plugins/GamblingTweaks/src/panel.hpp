// The in-game settings panel.
#pragma once

#include <D2RLPlugin/api.h>

namespace gamble_panel {

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool;

auto Toggle() -> bool;
auto Reveal() -> bool; // opens, and leaves an open panel as it is

}
