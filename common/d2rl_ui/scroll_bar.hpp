// The scrollbar of a list that a plugin draws itself. The list has a fixed number of rows on the screen, and the bar says
// which entry is in the first one. The plugin brings the mouse wheel, from an input listener.
#pragma once

#include "layout.hpp"
#include "mouse.hpp"
#include "ui.hpp"

#include <algorithm>
#include <string>
#include <string_view>

namespace d2rl_ui {

// Positions of a list, in entries, and of the handle on its track, in units.
namespace scroll {
inline constexpr int Width       = 26;
inline constexpr int ArrowHeight = 24;
inline constexpr int ThumbHeight = 33;

inline auto Max(int total, int visible) -> int { return std::max(0, total - visible); }
inline auto ThumbY(int first, int max, int travel) -> int { return max > 0 ? std::clamp(first, 0, max) * travel / max : 0; }
// The first entry for a handle that is `offset` down the track.
inline auto FirstAt(float offset, int max, int travel) -> int {
	if (travel <= 0) return 0;
	return std::clamp(static_cast<int>(offset * static_cast<float>(max) / static_cast<float>(travel) + 0.5F), 0, max);
}
}

class ScrollBar {
public:
	ScrollBar(std::string name, int x, int y, int height);

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel); // call this after every open

	// Says how long the list is now. It moves the position back if the list got shorter.
	void SetContent(const Ui& ui, int total, int visible);

	auto First() const -> int { return first_; }
	void Reset() { first_ = 0; }

	// These return true if the position changed. OnCommand handles the clicks on the arrows.
	auto Scroll(int entries) -> bool;
	auto OnCommand(std::string_view command) -> bool;
	auto Drag(const Ui& ui, const Mouse& mouse) -> bool; // in every UI update

private:
	auto TrackHeight() const -> int { return height_ - 2 * scroll::ArrowHeight; }
	void MoveThumb(const Ui& ui);

	std::string  name_;
	int          x_, y_, height_;
	int          first_    = 0;
	int          max_      = 0;
	bool         dragging_ = false;
	WidgetHandle track_    = NoItem;
	WidgetHandle thumb_    = NoItem;
};

}
