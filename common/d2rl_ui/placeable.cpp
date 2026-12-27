#include "placeable.hpp"

#include <utility>

namespace d2rl_ui {

Placeable::Placeable(std::string name, const Box& box) : name_(std::move(name)), box_(box) {}

auto Placeable::Json(const std::vector<std::string>& children, bool shown) const -> std::string { return Container(name_, BoxFor(shown), children); }

void Placeable::Bind(const Ui& ui, WidgetHandle panel) {
	widget_ = ui.Find(panel, name_);
	shown_.reset();
}

void Placeable::Show(const Ui& ui, bool on) {
	if (shown_ == on) return;
	const Box                 box = BoxFor(on);
	const D2RL::Widgets::Rect rect { box.x, box.y, box.width, box.height };
	if (ui.widgets->setWidgetRect(ui.context, widget_, &rect) == Ok) shown_ = on;
}

void Placeable::MoveTo(const Box& box) {
	if (box.x == box_.x && box.y == box_.y && box.width == box_.width && box.height == box_.height) return;
	box_ = box;
	shown_.reset();
}

auto Placeable::BoxFor(bool on) const -> Box { return { box_.x + (on ? 0 : 10'000), box_.y, box_.width, box_.height }; }

}
