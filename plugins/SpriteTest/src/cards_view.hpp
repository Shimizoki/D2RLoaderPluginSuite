// The row art of the game, built at several sizes (design/list-card, common/d2rl_ui/card_build.hpp). The dropdowns pick the
// art, its frame and the width of the black box of those that have one. "New wear" builds them from another seed.
// Reached from the first view.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <string_view>

namespace cards_view {

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);
auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);
void Frame(const d2rl_ui::Ui& ui);
void Closed(const d2rl_ui::Ui& ui);

// Handles the controls of the view. Returns false if the command is not from one.
auto OnCommand(const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
