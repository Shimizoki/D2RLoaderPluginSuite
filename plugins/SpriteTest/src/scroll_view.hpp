// The sixth view of Sprite Test: the scroll list and the scroll area of d2rl_ui (design/scroll-list), to settle what
// only the game can show. Left, a list of 200 rows with controls, under a dropdown. Middle, card rows and a list that
// can fit or be empty. Right, a form in the scroll view of the game.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace scroll_view {

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char* pluginId);
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);
void Frame(const d2rl_ui::Ui& ui);
void Closed(const d2rl_ui::Ui& ui);

// Handles the controls of this view. Returns false if the command is not from one.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
