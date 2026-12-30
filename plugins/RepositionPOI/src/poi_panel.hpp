// The panel with a tab for each act, and the settings of everything that can move in its town. Changes work at once.
#pragma once

#include "app.hpp"

#include <D2RLPlugin/api.h>

namespace poi_panel {

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool;
auto Toggle() -> bool;
auto Reveal() -> bool; // opens the panel, and leaves an open one as it is

}
