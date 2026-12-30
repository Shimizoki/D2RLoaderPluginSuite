#pragma once

#include "layout.hpp"
#include "ui.hpp"

#include <string>
#include <utility>

namespace d2rl_ui {

class Checkbox {
public:
	static constexpr int Size = 70;

	Checkbox(std::string name, int x, int y, std::string tooltip = {});

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);

	auto Checked(const Ui& ui, bool fallback) const -> bool; // the state on the screen

	// D2R changes the box on a click, so this compares it with the value every time.
	void Set(const Ui& ui, bool value) const;

	void SetEnabled(const Ui& ui, bool enabled) const; // a disabled box is gray and takes no clicks

private:
	std::string  name_;
	Box          box_;
	std::string  tooltip_;
	WidgetHandle widget_ = NoItem;
	WidgetHandle shade_  = NoItem; // over a disabled box
};

}
