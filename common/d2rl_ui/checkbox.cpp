#include "checkbox.hpp"

#include <utility>

namespace d2rl_ui {

Checkbox::Checkbox(std::string name, int x, int y, std::string tooltip) : name_(std::move(name)), box_ { x, y, Size, Size }, tooltip_(std::move(tooltip)) {}

auto Checkbox::Json() const -> std::string {
	const std::string box = Element("ToggleButtonWidget", name_,
	    Fields(box_)
	        .Text("filename", R"(Lobby\CreateGame\CreateGame_AdvancedCheckbox)")
	        .Int("untoggledFrame", 0)
	        .Int("untoggledPressedFrame", 1)
	        .Int("untoggledDisabledFrame", 2)
	        .Int("untoggledHoveredFrame", 3)
	        .Int("toggledFrame", 4)
	        .Int("toggledPressedFrame", 5)
	        .Int("toggledHoveredFrame", 6)
	        .Text("focusIndicatorFilename", "Controller/HoverImages/CheckBox_Hover")
	        .Raw("focusIndicatorPadding", R"({"left":5,"right":5})")
	        .Raw("focusIndicatorOffset", R"({"x":0,"y":-4})")
	        .Text("sound", "cursor_menu_select_hd")
	        .Tooltip(tooltip_));
	return box + "," + Shade(name_ + "Shade", box_);
}

void Checkbox::Bind(const Ui& ui, WidgetHandle panel) {
	widget_ = ui.Connect(panel, name_);
	shade_  = ui.Find(panel, name_ + "Shade");
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, false);
}

void Checkbox::SetEnabled(const Ui& ui, bool enabled) const {
	(void)ui.widgets->setWidgetEnabled(ui.context, widget_, enabled);
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, !enabled);
}

auto Checkbox::Checked(const Ui& ui, bool fallback) const -> bool {
	bool shown = false;
	return ui.widgets->getToggleState(ui.context, widget_, &shown) == Ok ? shown : fallback;
}

void Checkbox::Set(const Ui& ui, bool value) const {
	bool shown = false;
	if (ui.widgets->getToggleState(ui.context, widget_, &shown) == Ok && shown != value) (void)ui.widgets->setToggleState(ui.context, widget_, value);
}

}
