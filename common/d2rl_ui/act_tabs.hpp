#pragma once

#include "layout.hpp"
#include "ui.hpp"

#include <array>
#include <string>
#include <string_view>

namespace d2rl_ui {

// The tabs I to V of the waypoint panel. They fit the frame PANEL\Waypoints\Waypoints_Base.
class ActTabs {
public:
	static constexpr int Count = 5;

	explicit ActTabs(const Position& at) : at_(at) {}

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);
	void Set(const Ui& ui, int act) const; // from 1

	// Handles a click on a tab. Returns false if the command is not from a tab.
	static auto OnCommand(std::string_view command, int& act) -> bool;

private:
	Position                            at_;
	std::array<WidgetHandle, Count + 1> tabs_ {}; // by act number, 0 is not used
	std::array<WidgetHandle, Count + 1> active_ {};
};

}
