#include "slider.hpp"

#include <utility>

namespace d2rl_ui {

Slider::Slider(std::string name, const Position& at, const Range& range, Format format, std::string tooltip, int valueWidth)
    : name_(std::move(name)), at_(at), range_(range), format_(std::move(format)), tooltip_(std::move(tooltip)), valueWidth_(valueWidth), label_(name_ + "Text") {}

auto Slider::Json() const -> std::string {
	const auto scaled = [&](int value) { return Scaled(value, at_.scale); };
	// Only a button can have a tooltip. So the track is one too, with the same art in every state and no click message.
	const auto button = [&](const std::string& name, const Position& at, const char* filename, int hoveredFrame, int pressedFrame) {
		Fields fields(at);
		fields.Text("filename", filename).Int("hoveredFrame", hoveredFrame).Int("pressedFrame", pressedFrame);
		if (hoveredFrame != 0) fields.Int("disabledFrame", 2); // the arrows; the track looks the same
		fields.Tooltip(tooltip_);
		return Element("ButtonWidget", name, fields);
	};
	return Join({
	    TextBox(name_ + "Text", { at_.x - valueWidth_, at_.y, valueWidth_ - 20, scaled(slider::Height) }, "", { "$FontColorWhite", "$MediumFontSize", "right" }),
	    Container(name_ + "Track", { at_.x, at_.y, scaled(slider::Width), scaled(slider::Height) }, { button(name_ + "TrackArt", { 0, 0, at_.scale }, R"(PauseMenu\HorizontalScroll)", 0, 0) }),
	    Container(name_ + "Handle", HandleBox(range_.min), { Image(name_ + "HandleImage", { 0, 0, at_.scale }, R"(PauseMenu\HorizontalIndicator)") }),
	    button(name_ + "Down", { at_.x + scaled(slider::DownX), at_.y + scaled(slider::PartsY), at_.scale }, R"(PauseMenu\LeftArrow)", 3, 1),
	    button(name_ + "Up", { at_.x + scaled(slider::UpX), at_.y + scaled(slider::PartsY), at_.scale }, R"(PauseMenu\RightArrow)", 3, 1),
	    Shade(name_ + "Shade", { at_.x - valueWidth_, at_.y, valueWidth_ + scaled(slider::Width), scaled(slider::Height) }),
	});
}

void Slider::Bind(const Ui& ui, WidgetHandle panel) {
	label_.Bind(ui, panel);
	track_  = ui.Find(panel, name_ + "Track");
	handle_ = ui.Find(panel, name_ + "Handle");
	down_ = ui.Connect(panel, name_ + "Down");
	up_   = ui.Connect(panel, name_ + "Up");
	shade_ = ui.Find(panel, name_ + "Shade");
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, false);
	enabled_ = true;
	shown_.reset();
	dragging_ = false;
}

void Slider::Set(const Ui& ui, int value) {
	if (shown_ == value) return;
	const Box                 box = HandleBox(value);
	const D2RL::Widgets::Rect rect { box.x, box.y, box.width, box.height };
	label_.Set(ui, format_(value));
	if (ui.widgets->setWidgetRect(ui.context, handle_, &rect) == Ok) shown_ = value;
}

void Slider::SetRange(const Range& range) {
	range_ = range;
	shown_.reset();
}

void Slider::SetEnabled(const Ui& ui, bool enabled) {
	if (enabled_ == enabled) return;
	enabled_  = enabled;
	dragging_ = false;
	(void)ui.widgets->setWidgetEnabled(ui.context, down_, enabled);
	(void)ui.widgets->setWidgetEnabled(ui.context, up_, enabled);
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, !enabled);
}

auto Slider::OnCommand(std::string_view command, int& value) const -> bool {
	if (command == name_ + "Down") value = range_.Step(value, -1);
	else if (command == name_ + "Up") value = range_.Step(value, 1);
	else return false;
	return true;
}

auto Slider::Drag(const Ui& ui, const Mouse& mouse, int& value) -> bool {
	if (!mouse.Down()) dragging_ = false;
	if (!enabled_) return false;
	if (!mouse.Pressed() && !dragging_) return false;
	const auto                point = mouse.Position(ui);
	D2RL::Widgets::ScreenRect track {};
	if (!point || ui.widgets->getWidgetScreenRect(ui.context, track_, &track) != Ok || track.width <= 0) return false;
	return DragTo(point->x, point->y, track, mouse.Pressed(), value);
}

auto Slider::DragTo(float x, float y, const D2RL::Widgets::ScreenRect& track, bool pressed, int& value) -> bool {
	const float inTrack = (x - track.x) * slider::Width / track.width;
	if (pressed && y >= track.y && y < track.y + track.height && slider::Contains(inTrack)) dragging_ = true;
	if (!dragging_) return false;
	const int before = std::exchange(value, slider::ValueAt(range_, inTrack));
	return value != before;
}

auto Slider::HandleBox(int value) const -> Box {
	return { at_.x + Scaled(slider::HandleX(range_, value), at_.scale), at_.y + Scaled(slider::PartsY, at_.scale), Scaled(slider::HandleWidth, at_.scale), Scaled(slider::HandleHeight, at_.scale) };
}

}
