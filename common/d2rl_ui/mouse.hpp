#pragma once

#include "ui.hpp"

#include <optional>

namespace d2rl_ui {

// The mouse in the coordinates of getWidgetScreenRect. D2R has no drag event, so a slider needs this in every UI update.
class Mouse {
public:
	void Update();

	// Call this when a panel opens, so a button that is already down is not a new press.
	void Reset();

	// Call this after Update() when a press is not for the controls, for example outside of a scroll area.
	void Swallow() { pressed_ = false; }

	auto Down() const -> bool { return down_; }
	auto Pressed() const -> bool { return pressed_; }
	auto Position(const Ui& ui) const -> std::optional<D2RL::Widgets::Point>;

private:
	bool down_    = true;
	bool pressed_ = false;
};

}
