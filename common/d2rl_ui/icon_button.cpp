#include "icon_button.hpp"

#include <utility>

namespace d2rl_ui {

CloseButton::CloseButton(std::string name, const Position& at, bool escape) : name_(std::move(name)), at_(at), escape_(escape) {}

auto CloseButton::Json() const -> std::string {
	Fields fields(at_);
	fields.Text("filename", R"(PANEL\closebtn_4x)").Int("hoveredFrame", 3).Text("tooltipString", "@d2r:strClose").Text("sound", "cursor_close_window_hd");
	if (escape_) fields.Bool("acceptsEscKeyEverywhere", true);
	return Element("ButtonWidget", name_, fields);
}

void CloseButton::Bind(const Ui& ui, WidgetHandle panel) const { (void)ui.Connect(panel, name_); }

RemoveButton::RemoveButton(std::string name, const Position& at, std::string tooltip, const RemoveArt& art) : name_(std::move(name)), at_(at), tooltip_(std::move(tooltip)), art_(art) {}

auto RemoveButton::Json() const -> std::string {
	Fields fields(Position { at_.x, at_.y, art_.scale * at_.scale });
	fields.Text("filename", art_.filename).Int("hoveredFrame", art_.hoveredFrame).Int("pressedFrame", art_.pressedFrame).Text("tooltipString", tooltip_).Text("sound", "cursor_menu_select_hd");
	return Element("ButtonWidget", name_, fields);
}

void RemoveButton::Bind(const Ui& ui, WidgetHandle panel) const { (void)ui.Connect(panel, name_); }

SquareButton::SquareButton(std::string name, const Position& at, const Icon& icon, std::string tooltip) : name_(std::move(name)), at_(at), icon_(icon), tooltip_(std::move(tooltip)) {}

auto SquareButton::Json() const -> std::string {
	const auto scaled = [&](int value) { return Scaled(value, at_.scale); };
	Fields     fields(Position { at_.x + scaled(icon_.at.x), at_.y + scaled(icon_.at.y), icon_.at.scale * at_.scale });
	fields.Text("filename", icon_.filename).Int("normalFrame", icon_.normalFrame).Int("hoveredFrame", icon_.hoveredFrame).Int("pressedFrame", icon_.pressedFrame).Text("sound", "cursor_menu_select_hd");
	if (!tooltip_.empty()) fields.Text("tooltipString", tooltip_);
	return Join({
	    Image(name_ + "Frame", at_, R"(PANEL\closebtn_4x)"),
	    Element("RectangleWidget", name_ + "Plate", Fields(Box { at_.x + scaled(19), at_.y + scaled(11), scaled(45), scaled(45) }).Raw("color", "[0.06,0.065,0.07,1.0]")),
	    Element("ButtonWidget", name_, fields),
	});
}

void SquareButton::Bind(const Ui& ui, WidgetHandle panel) const { (void)ui.Connect(panel, name_); }

}
