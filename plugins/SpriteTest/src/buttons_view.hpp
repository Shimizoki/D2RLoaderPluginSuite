// Buttons of any width in the two candidate arts (design/list-card), and the two candidate remove buttons. A live button
// disables itself on a click, and "Reset" enables all again. Reached from the cards view.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace buttons_view {

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);

// Handles the controls of the view. Returns false if the command is not from one.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
