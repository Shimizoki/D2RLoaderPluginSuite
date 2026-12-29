// The fifth view of Sprite Test: ways to cut long text off with an ellipsis and to show the whole of it on hover, to see
// which of them D2R honors. Reached from the rows view.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <string>
#include <string_view>

namespace text_view {

auto Layout(const char* panelName) -> std::string;
void Bind(const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);

}
