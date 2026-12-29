// The panel with a tab for each act, and the settings of everything that can move in its town. Changes work at once.
#pragma once

#include "app.hpp"

#include <D2RLPlugin/api.h>

namespace poi_panel {

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input) -> bool;
auto Toggle() -> bool;
auto Reveal() -> bool; // opens the panel, and leaves an open one as it is

auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void* userData) noexcept -> D2RL::SharedEvents::UiMessageAction;

}
