// The tabs of the waypoint panel with a text of your own, for a panel with more than one view. Each view has its own
// layout, so the active tab is part of the layout. A click sends the name of the tab as the command.
#pragma once

#include "layout.hpp"
#include "ui.hpp"

#include <string>
#include <vector>

namespace d2rl_ui {

struct Tab {
	std::string name; // of the widget and the command
	std::string text;
};

class TabStrip {
public:
	static constexpr int Width  = 173; // of one tab, without a scale
	static constexpr int Height = 65;  // down to its lower edge. The marker of the active tab is below that

	TabStrip(std::vector<Tab> tabs, const Position& at); // `at` is the left end

	auto Json(size_t active) const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel) const;

private:
	std::vector<Tab> tabs_;
	Position         at_;
};

}
