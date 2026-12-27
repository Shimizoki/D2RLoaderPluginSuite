// The panel: a view with the monsters and their kills, and a view with the rewards.
#pragma once

#include "app.hpp"

namespace panel {

// Call once at load.
auto Register(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) -> bool;

// Builds the layouts again after the game data changed. UI thread.
auto UpdateLayouts() -> bool;

auto Toggle() -> bool;
auto Reveal() -> bool; // opens the panel, and leaves an open one as it is

auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction;

// The mouse wheel, for an input listener of the stage First.
auto __cdecl OnWheel(const D2RL::PluginContext* context, D2RL::Input::InputEvent* event, void*) noexcept -> D2RL::Input::InputEventResult;

}
