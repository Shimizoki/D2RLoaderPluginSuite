// The second view of Sprite Test: rows of TabList with several widths and heights, next to the tabs of the game.
// Its buttons hide, disable and rename tabs while the panel is open.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace tabs_view {

auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool;
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);

// Moves the first row one tab to the left (-1) or right (+1).
void Step(const d2rl_ui::Ui& ui, int direction);

// Handles a click on a tab or on a button of this view. Returns false if the command is not from one.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
