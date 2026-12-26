#include "act_tabs.hpp"

#include <vector>

namespace d2rl_ui {

auto ActTabs::Json() const -> std::string {
	constexpr const char*    Numerals[] { "", "I", "II", "III", "IV", "V" };
	std::vector<std::string> buttons;
	for (int act = 1; act <= Count; ++act) {
		// Two buttons share the place of a tab, and Set() shows one of them.
		const auto tab = [&](const char* name, int frame, const char* color) {
			buttons.push_back(Element("ButtonWidget", name + std::to_string(act),
			    Fields(Position { at_.x + (act - 1) * 173, at_.y })
			        .Text("filename", R"(PANEL\Waypoints\Waypoints_Tab)")
			        .Int("normalFrame", frame)
			        .Int("pressedFrame", 0)
			        .Int("hoveredFrame", frame)
			        .Text("textString", Numerals[act])
			        .Text("textColor", color)
			        .Text("pointSize", "$MediumLargeFontSize")
			        .Text("sound", "cursor_menu_select_hd")));
		};
		tab("ActiveTab", 0, "$TabsActiveTextColor");
		tab("Tab", 1, "$TabsInactiveTextColor");
	}
	return Join(buttons);
}

void ActTabs::Bind(const Ui& ui, WidgetHandle panel) {
	for (size_t act = 1; act <= Count; ++act) {
		tabs_[act]   = ui.Connect(panel, "Tab" + std::to_string(act));
		active_[act] = ui.Find(panel, "ActiveTab" + std::to_string(act));
	}
}

void ActTabs::Set(const Ui& ui, int act) const {
	for (int i = 1; i <= Count; ++i) {
		(void)ui.widgets->setWidgetVisible(ui.context, tabs_[static_cast<size_t>(i)], i != act);
		(void)ui.widgets->setWidgetVisible(ui.context, active_[static_cast<size_t>(i)], i == act);
	}
}

auto ActTabs::OnCommand(std::string_view command, int& act) -> bool {
	if (command.size() != 4 || !command.starts_with("Tab") || command[3] < '1' || command[3] > '0' + Count) return false;
	act = command[3] - '0';
	return true;
}

}
