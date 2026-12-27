#include "scroll_bar.hpp"

#include <utility>

namespace d2rl_ui {

ScrollBar::ScrollBar(std::string name, int x, int y, int height) : name_(std::move(name)), x_(x), y_(y), height_(height) {}

auto ScrollBar::Json() const -> std::string {
	const auto arrow = [&](const char* suffix, const char* filename, int y) {
		return Element("ButtonWidget", name_ + suffix, Fields(Position { x_, y }).Text("filename", filename).Int("pressedFrame", 1).Int("disabledFrame", 2).Int("hoveredFrame", 3).Text("sound", "cursor_scroll_hd"));
	};
	const int top = y_ + scroll::ArrowHeight;
	return Join({
	    Element("RectangleWidget", name_ + "Track", Fields(Box { x_, top, scroll::Width, TrackHeight() }).Raw("color", "[0.02,0.02,0.02,0.85]")),
	    Container(name_ + "Thumb", { x_, top, scroll::Width, scroll::ThumbHeight }, { Image(name_ + "ThumbImage", { 0, 0 }, R"(FrontEnd\HD\Final\FrontEnd_ScrollIndicator)") }),
	    arrow("Up", R"(FrontEnd\HD\Final\FrontEnd_ScrollUpBtn)", y_),
	    arrow("Down", R"(FrontEnd\HD\Final\FrontEnd_ScrollDownBtn)", y_ + height_ - scroll::ArrowHeight),
	});
}

void ScrollBar::Bind(const Ui& ui, WidgetHandle panel) {
	track_    = ui.Find(panel, name_ + "Track");
	thumb_    = ui.Find(panel, name_ + "Thumb");
	dragging_ = false;
	(void)ui.Connect(panel, name_ + "Up");
	(void)ui.Connect(panel, name_ + "Down");
	MoveThumb(ui);
}

void ScrollBar::SetContent(const Ui& ui, int total, int visible) {
	max_   = scroll::Max(total, visible);
	first_ = std::min(first_, max_);
	MoveThumb(ui);
}

auto ScrollBar::Scroll(int entries) -> bool {
	const int before = std::exchange(first_, std::clamp(first_ + entries, 0, max_));
	return first_ != before;
}

auto ScrollBar::OnCommand(std::string_view command) -> bool {
	if (command == name_ + "Up") (void)Scroll(-1);
	else if (command == name_ + "Down") (void)Scroll(1);
	else return false;
	return true;
}

auto ScrollBar::Drag(const Ui& ui, const Mouse& mouse) -> bool {
	if (!mouse.Down()) dragging_ = false;
	if (!mouse.Pressed() && !dragging_) return false;
	const auto                point = mouse.Position(ui);
	D2RL::Widgets::ScreenRect track {};
	if (!point || ui.widgets->getWidgetScreenRect(ui.context, track_, &track) != Ok || track.height <= 0) return false;
	if (mouse.Pressed() && max_ > 0 && point->x >= track.x && point->x < track.x + track.width && point->y >= track.y && point->y < track.y + track.height) dragging_ = true;
	if (!dragging_) return false;
	// The middle of the handle follows the mouse.
	const float offset = (point->y - track.y) * static_cast<float>(TrackHeight()) / track.height - scroll::ThumbHeight / 2.0F;
	const int   before = std::exchange(first_, scroll::FirstAt(offset, max_, TrackHeight() - scroll::ThumbHeight));
	if (first_ == before) return false;
	MoveThumb(ui);
	return true;
}

// A list that fits has no handle.
void ScrollBar::MoveThumb(const Ui& ui) {
	const D2RL::Widgets::Rect rect { x_ + (max_ > 0 ? 0 : 10'000), y_ + scroll::ArrowHeight + scroll::ThumbY(first_, max_, TrackHeight() - scroll::ThumbHeight), scroll::Width, scroll::ThumbHeight };
	(void)ui.widgets->setWidgetRect(ui.context, thumb_, &rect);
}

}
