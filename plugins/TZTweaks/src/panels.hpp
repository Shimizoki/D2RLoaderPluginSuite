// Connects the two panels of this plugin to d2rl_ui::PanelGroup, which opens, closes, and runs them.
#pragma once

#include "app.hpp"

namespace panels {

// Registers the layouts and the panels. `strings` can be null.
auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input) -> bool;

auto UpdateLayouts() -> bool; // after a change of tz::Data()
auto Toggle() -> bool;
auto Reveal() -> bool; // opens the panel, and leaves an open one as it is

auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction;

}
