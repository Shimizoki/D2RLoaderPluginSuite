// The third view of Sprite Test: tabbed panels with borders and a page for each tab, after the waypoint panel (stone
// around everything, gold around the pages) and the weapon swap (gold around everything, the pages in an inlay).
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace frames_view {

auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool;
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);

// Moves the upper tabs one to the left (-1) or right (+1).
void Step(const d2rl_ui::Ui& ui, int direction);

// Handles a click on a tab. Returns false if the command is not from one.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
