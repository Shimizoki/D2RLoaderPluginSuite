// The spike of the text boxes (design/text-box): the frame candidates and the heights of the single-line box, and the box
// of several lines that d2rl_ui draws (text_area.hpp). A readout names the box that has the keyboard.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace inputs_view {

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char* pluginId);

auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);
void Frame(const d2rl_ui::Ui& ui);
void Closed(); // gives the keyboard back

// The changes of the inputs and the clicks of the scrollbars. Returns false if the command is not from this view.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
