// The fourth view of Sprite Test: the setting rows of d2rl_ui (form.hpp), one of each variant, 815 and 1280 wide.
// It is there to compare with the Options menu.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace rows_view {

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);
void Frame(const d2rl_ui::Ui& ui);
void Closed(const d2rl_ui::Ui& ui);

// Handles the arrows and buttons of this view. Returns false if the command is not from one.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
