// In-game settings panel for Experience Tweaks.
#pragma once

#include <D2RLPlugin/api.h>

namespace xp_panel {

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool;
auto Toggle() -> bool;
auto Reveal() -> bool; // opens the panel, and leaves an open one as it is

}
