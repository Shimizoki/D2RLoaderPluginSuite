// The body of a panel, which scrolls if its content is higher, with the scroll view of the Options menu
// (design/scroll-list, design/scroll-body). D2R scrolls it, clips it and draws the scrollbar. Content that fits has no
// scroll widgets at all, and is where it would be without this. All of the content is widgets, so use List for a long
// list.
//
// Give the content positions relative to the area. A form is at { 0, 0, width, ... }, with the width of the area:
//
//   layout.Add(area.Json(page));                  // after Localize. Narrows the form only if it scrolls
//   area.Bind(Gui, panel);                        // after every open
//   page.Frame(Gui, area.Clip(Gui, mouse));       // in every update
//   area.Closed();                                // after every close
//
// And once: ScrollInput::Add(area), for the wheel.
//
// Widgets of D2R outside of the view take no clicks. The sliders of this library do not know the view, so give them
// the mouse of Clip().
#pragma once

#include "layout.hpp"
#include "mouse.hpp"
#include "scroll_bar.hpp"
#include "ui.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace d2rl_ui {

class ScrollArea {
public:
	static constexpr int Gutter = 8; // between the content and the scrollbar

	ScrollArea(std::string name, const Box& box) : name_(std::move(name)), box_(box) {}

	auto ContentWidth() const -> int { return box_.width - Gutter - scroll::Width; }

	// Without a scrollbar if the content fits. The content is then not clipped either.
	auto Json(const std::vector<std::string>& content, int contentHeight) -> std::string;

	// A form that is as wide as the area, or narrower by the scrollbar if it is higher than the area.
	template <class Form> auto Json(Form& form) -> std::string {
		form.SetWidth(box_.width);
		if (form.Height() > box_.height) form.SetWidth(ContentWidth(), true);
		return Json({ form.Json() }, form.Height());
	}

	// Of the layout that was built last.
	auto Scrolls() const -> bool { return scrolls_; }
	void Bind(const Ui& ui, WidgetHandle panel);

	// True if the content can take a press at the mouse: it does not scroll, or the mouse is in the view.
	auto Contains(const Ui& ui, const Mouse& mouse) const -> bool;
	// The mouse for the content: without its press if the content that is there is scrolled out of the view.
	auto Clip(const Ui& ui, Mouse mouse) const -> Mouse;
	// True if the view scrolls and the point of the UI is in it, while the panel is open. For the wheel
	// (ScrollInput::Add).
	auto Contains(const D2RL::Widgets::Point& point) const -> bool;
	void Closed() { ui_.reset(); }

private:
	std::string  name_;
	Box          box_;
	WidgetHandle view_ = NoItem;
	bool         scrolls_ = false;
	std::optional<Ui> ui_; // while the panel is open
};

}
