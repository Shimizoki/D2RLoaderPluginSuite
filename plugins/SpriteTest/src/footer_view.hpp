// Footers of one to three buttons (design/text-box), each in an outline as wide as the body of a panel: short and long
// labels, the two arts, rows that are too narrow, and disabled buttons.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace footer_view {

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);

// The clicks of the sample buttons do nothing. Returns false if the command is not from one.
auto OnCommand(std::string_view command) -> bool;

}
