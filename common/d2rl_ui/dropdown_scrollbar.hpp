#pragma once

#include "ui.hpp"

#include <array>

namespace d2rl_ui {

// Corrects the scrollbar of an open dropdown list. D2R puts it in the wrong place: the track is too far from the right
// edge, and the arrows and the handle are too low in it. The profile list of the loot filter shows the same error.
//
// All dropdowns of the game share one list. So this moves the scrollbar only while the list of our dropdown is open, and
// puts it back after that.
class DropdownScrollbar {
public:
	// `box` is the closed dropdown on the screen, and `scale` is the screen size of one panel unit.
	void Correct(const Ui& ui, WidgetHandle list, const D2RL::Widgets::ScreenRect& box, float scale);

	// Call this when the list is not open any more. It does nothing if nothing was moved.
	void Restore(const Ui& ui);

private:
	struct Part {
		WidgetHandle        widget = NoItem;
		D2RL::Widgets::Rect original {};
	};

	void Move(const Ui& ui, const Part& part, float x, float y, float scale) const;

	std::array<Part, 2> parts_ {}; // the track, then the arrows with the handle
	bool                found_   = false;
	bool                ignore_  = false; // the parts do not exist
	int                 updates_ = 0;     // since the list opened
};

}
