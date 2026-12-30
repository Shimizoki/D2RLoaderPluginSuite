// The scroll view of the Options menu, for content with fixed places that is higher than its panel, for example a
// form (design/scroll-list). D2R scrolls it, clips it and draws the scrollbar. All of the content is widgets, so use
// List for a long list.
//
// Give the content positions relative to the area: a form at { 0, 0, area.ContentWidth(), ... }.
//
//   layout.Add(area.Json({ page.Json() }, page.Height()));
//
// Widgets of D2R outside of the view take no clicks. The sliders of this library do not know the view: after
// Mouse::Update(), call Mouse::Swallow() for a press that is not in Contains().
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

	// Without a scrollbar if the content fits.
	auto Json(const std::vector<std::string>& content, int contentHeight) const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);

	// True if the mouse is in the view.
	auto Contains(const Ui& ui, const Mouse& mouse) const -> bool;
	// The same for a point of the UI, while the panel is open. For the wheel (ScrollInput::Add).
	auto Contains(const D2RL::Widgets::Point& point) const -> bool;
	void Closed() { ui_.reset(); }

private:
	std::string  name_;
	Box          box_;
	WidgetHandle view_ = NoItem;
	std::optional<Ui> ui_; // while the panel is open
};

}
