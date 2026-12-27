#include "tabs.hpp"

#include <utility>

namespace d2rl_ui {

TabStrip::TabStrip(std::vector<Tab> tabs, const Position& at) : tabs_(std::move(tabs)), at_(at) {}

auto TabStrip::Json(size_t active) const -> std::string {
	std::vector<std::string> buttons;
	for (size_t i = 0; i < tabs_.size(); ++i) {
		const bool on    = i == active;
		const int  frame = on ? 0 : 1;
		buttons.push_back(Element("ButtonWidget", tabs_[i].name,
		    Fields(Position { at_.x + static_cast<int>(i) * Scaled(Width, at_.scale), at_.y, at_.scale })
		        .Text("filename", R"(PANEL\Waypoints\Waypoints_Tab)")
		        .Int("normalFrame", frame)
		        .Int("pressedFrame", 0)
		        .Int("hoveredFrame", frame)
		        .Text("textString", tabs_[i].text)
		        .Text("textColor", on ? "$TabsActiveTextColor" : "$TabsInactiveTextColor")
		        .Text("pointSize", "$SmallFontSize")
		        .Text("sound", "cursor_menu_select_hd")));
	}
	return Join(buttons);
}

void TabStrip::Bind(const Ui& ui, WidgetHandle panel) const {
	for (const auto& tab : tabs_) (void)ui.Connect(panel, tab.name);
}

}
