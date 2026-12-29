#pragma once

#include "layout.hpp"
#include "ui.hpp"

#include <optional>
#include <string>
#include <vector>

namespace d2rl_ui {

// Shows or hides the controls in it. A hidden button still takes the mouse from the widgets at its place, so this moves
// the container off the screen. The positions of the children are relative to the box.
class Placeable {
public:
	Placeable(std::string name, const Box& box);

	// `shown` is the state until the first Show().
	auto Json(const std::vector<std::string>& children, bool shown = true) const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);
	void Show(const Ui& ui, bool on);
	void MoveTo(const Box& box); // takes effect at the next Show() and Json()

private:
	auto BoxFor(bool on) const -> Box;

	std::string         name_;
	Box                 box_;
	WidgetHandle        widget_ = NoItem;
	std::optional<bool> shown_;
};

}
