// The small square buttons in the corners of a panel.
#pragma once

#include "layout.hpp"
#include "ui.hpp"

#include <string>

namespace d2rl_ui {

// The red X. With `escape`, the Escape key also clicks it, as in the Options menu.
class CloseButton {
public:
	CloseButton(std::string name, const Position& at, bool escape = true);

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel) const;

private:
	std::string name_;
	Position    at_;
	bool        escape_;
};

// The picture on a SquareButton. The position is relative to the button.
struct Icon {
	const char* filename;
	Position    at;
	int         normalFrame  = 0;
	int         hoveredFrame = 3;
	int         pressedFrame = 1;
};

inline constexpr Icon BackIcon { R"(PauseMenu\LeftArrow)", { 17, 14, 0.9F } };

// A small button that matches the close button. The game has no empty one, so this is the frame of the close button with
// a plate over its X.
class SquareButton {
public:
	SquareButton(std::string name, const Position& at, const Icon& icon, std::string tooltip = {});

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel) const;

private:
	std::string name_;
	Position    at_;
	Icon        icon_;
	std::string tooltip_;
};

}
