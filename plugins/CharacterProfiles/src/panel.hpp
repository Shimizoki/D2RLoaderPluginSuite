// The window of the plugin.
#pragma once

#include <D2RLPlugin/api.h>

namespace panel {

// Call once at load, after profiles::Register.
auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool;

// Makes the rows again, after the list of plugins changed.
void Rebuild();

auto Toggle() -> bool;
auto Reveal() -> bool;

}
