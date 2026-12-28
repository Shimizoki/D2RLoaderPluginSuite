// In-game settings panel for Experience Tweaks.
#pragma once

#include <D2RLPlugin/api.h>

namespace xp_panel {

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input) -> bool;
auto Toggle() -> bool;
auto Reveal() -> bool; // opens the panel, and leaves an open one as it is
auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void* userData) noexcept -> D2RL::SharedEvents::UiMessageAction;

}
