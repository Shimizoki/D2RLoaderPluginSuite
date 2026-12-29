// The seventh and eighth views of Sprite Test: the table of d2rl_ui (design/table), to settle what only the game can
// show. The first has the header of the TZ Tweaks zones, with its checkbox, beside the sortable columns of the Kill
// Counter monsters. The second has small tables: title styles, and long, narrow and non-Latin titles. Reached from the first view.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace table_view {

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char* pluginId);
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);
void Frame(const d2rl_ui::Ui& ui);
void Closed(const d2rl_ui::Ui& ui);

auto StylesLayout(const char* panelName) -> std::string;
void BindStyles(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);

// Handles the controls of the two views. Returns false if the command is not from one.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
