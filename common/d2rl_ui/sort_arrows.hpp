// Two small arrows next to a column header, to sort by that column. The plugin keeps the order; this only shows it.
#pragma once

#include "layout.hpp"
#include "ui.hpp"

#include <string>
#include <string_view>

namespace d2rl_ui {

class SortArrows {
public:
	enum class State { Off, Up, Down };

	static constexpr int Width  = 31;
	static constexpr int Height = 58;

	// `scale` sets the size. Width and Height are those at the default one.
	static constexpr float Default = 1.2F;
	static constexpr auto WidthAt(float scale) -> int { return Scaled(26, scale); }
	static constexpr auto HeightAt(float scale) -> int { return 2 * Scaled(24, scale); }

	SortArrows(std::string name, const Position& at, float scale = Default);

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel); // call this after every open
	void Set(const Ui& ui, State state) const;

	auto Clicked(std::string_view command) const -> State; // the arrow of a click, or Off for a different command

private:
	std::string  name_;
	Position     at_;
	float        scale_;
	WidgetHandle up_   = NoItem;
	WidgetHandle down_ = NoItem;
};

}
