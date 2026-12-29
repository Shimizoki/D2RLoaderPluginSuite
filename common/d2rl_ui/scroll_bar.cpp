#include "scroll_bar.hpp"

#include <chrono>
#include <utility>

namespace d2rl_ui {

auto ScrollGroove(const std::string& name, const Box& box) -> std::string {
	const int  middle = box.height / 2;
	constexpr int Overlap = 4; // halves that only touch can show a line between them
	const auto half = [&](const std::string& part, int y, int height, int artY) {
		return Element("ClipViewWidget", name + part, Fields(Box { box.x, box.y + y, scroll::Width, height }),
		    { Image(name + part + "Image", { 0, artY }, R"(PauseMenu\VerticalScroll)") });
	};
	const int from = middle - Overlap; // of the lower half
	return half("Top", 0, middle + Overlap, 0) + "," + half("Bottom", from, box.height - from, box.height - from - scroll::ArtHeight);
}

ScrollBar::ScrollBar(std::string name, int x, int y, int height) : name_(std::move(name)), height_(height), box_(name_ + "Box", { x, y, scroll::Width, height }) {}

auto ScrollBar::Json() const -> std::string {
	const auto arrow = [&](const char* suffix, const char* filename, int y) {
		return Element("ButtonWidget", name_ + suffix, Fields(Position { scroll::PartX, y }).Text("filename", filename).Int("pressedFrame", 1).Int("hoveredFrame", 3).Text("sound", "cursor_scroll_hd"));
	};
	return box_.Json({
	    ScrollGroove(name_ + "Groove", { 0, 0, scroll::Width, height_ }),
	    // Not seen: it says where a press takes the handle.
	    Element("RectangleWidget", name_ + "Track", Fields(Box { scroll::PartX, scroll::TopInset, scroll::PartWidth, TrackHeight() }).Raw("color", "[0,0,0,0]")),
	    Container(name_ + "Thumb", { scroll::PartX, scroll::TopInset, scroll::PartWidth, scroll::ThumbHeight }, { Image(name_ + "ThumbImage", { 0, 0 }, R"(PauseMenu\VerticalIndicator)") }),
	    arrow("Up", R"(FrontEnd\HD\Final\FrontEnd_ScrollUpBtn)", scroll::TopInset - scroll::ArrowHeight),
	    arrow("Down", R"(FrontEnd\HD\Final\FrontEnd_ScrollDownBtn)", height_ - scroll::BottomInset),
	},
	    false);
}

void ScrollBar::Bind(const Ui& ui, WidgetHandle panel) {
	track_    = ui.Find(panel, name_ + "Track");
	thumb_    = ui.Find(panel, name_ + "Thumb");
	dragging_ = false;
	arrows_[0] = ui.Connect(panel, name_ + "Up");
	arrows_[1] = ui.Connect(panel, name_ + "Down");
	repeat_.Stop();
	held_ = 0;
	used_ = false;
	box_.Bind(ui, panel);
	MoveThumb(ui);
}

void ScrollBar::SetContent(const Ui& ui, int total, int visible) {
	max_   = scroll::Max(total, visible);
	first_ = std::min(first_, max_);
	MoveThumb(ui);
	box_.Show(ui, max_ > 0);
}

auto ScrollBar::Scroll(int entries) -> bool {
	const int before = std::exchange(first_, std::clamp(first_ + entries, 0, max_));
	return first_ != before;
}

auto ScrollBar::OnCommand(std::string_view command) -> bool {
	const int step = command == name_ + "Up" ? -1 : command == name_ + "Down" ? 1 : 0;
	if (step == 0) return false;
	if (!std::exchange(used_, false)) (void)Scroll(step);
	return true;
}

auto ScrollBar::HeldArrow(const Ui& ui, const Mouse& mouse) -> bool {
	const auto now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
	const auto over = [&](WidgetHandle arrow) {
		const auto                point = mouse.Position(ui);
		D2RL::Widgets::ScreenRect box {};
		return point && ui.widgets->getWidgetScreenRect(ui.context, arrow, &box) == Ok && point->x >= box.x && point->x < box.x + box.width && point->y >= box.y && point->y < box.y + box.height;
	};
	if (mouse.Pressed()) {
		used_ = false;
		held_ = over(arrows_[0]) ? -1 : over(arrows_[1]) ? 1 : 0;
		if (held_ != 0) repeat_.Start(now);
		return false;
	}
	if (!mouse.Down()) {
		held_ = 0;
		repeat_.Stop();
		return false;
	}
	if (held_ == 0 || !over(arrows_[held_ < 0 ? 0 : 1]) || !repeat_.Tick(now)) return false;
	used_ = true;
	if (!Scroll(held_)) return false;
	MoveThumb(ui);
	return true;
}

auto ScrollBar::Drag(const Ui& ui, const Mouse& mouse) -> bool {
	if (HeldArrow(ui, mouse)) return true;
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

void ScrollBar::MoveThumb(const Ui& ui) {
	const D2RL::Widgets::Rect rect { scroll::PartX, scroll::TopInset + scroll::ThumbY(first_, max_, TrackHeight() - scroll::ThumbHeight), scroll::PartWidth, scroll::ThumbHeight };
	(void)ui.widgets->setWidgetRect(ui.context, thumb_, &rect);
}

}
