#pragma once

#include "label.hpp"
#include "layout.hpp"
#include "mouse.hpp"
#include "ui.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace d2rl_ui {

// The values of a slider: every whole number from min to max. `last` is the value of one more stop after max, for
// example 0 for "unlimited", like the framerate cap in the Options menu.
struct Range {
	int                min  = 0;
	int                max  = 100;
	std::optional<int> last = std::nullopt;

	auto Stops() const -> int { return max - min + (last ? 1 : 0); } // the distance from the first to the last stop

	auto StopOf(int value) const -> int { return last && value == *last ? max - min + 1 : std::clamp(value, min, max) - min; }

	auto ValueAt(int stop) const -> int {
		const int clamped = std::clamp(stop, 0, Stops());
		return clamped > max - min ? *last : min + clamped;
	}

	auto Step(int value, int steps) const -> int { return ValueAt(StopOf(value) + steps); }
};

// Positions in the 619 x 61 track image of the Options sliders, without a scale.
namespace slider {
inline constexpr int Width        = 619;
inline constexpr int Height       = 61;
inline constexpr int Inset        = 70;  // the left arrow is before this
inline constexpr int Travel       = 417; // how far the handle can move
inline constexpr int HandleWidth  = 63;
inline constexpr int HandleHeight = 44;
inline constexpr int HandleHalf   = 31;
inline constexpr int PartsY       = 8; // the top edge of the handle and the arrows
inline constexpr int DownX        = 10;
inline constexpr int UpX          = 552;

inline auto HandleX(const Range& range, int value) -> int { return Inset + (range.Stops() > 0 ? range.StopOf(value) * Travel / range.Stops() : 0); }

// True where a press takes the handle.
inline auto Contains(float x) -> bool { return x >= Inset && x < Inset + Travel + 2 * HandleHalf + 1; }

inline auto ValueAt(const Range& range, float x) -> int {
	const float position = std::clamp((x - Inset - HandleHalf) / Travel, 0.0F, 1.0F);
	return range.ValueAt(static_cast<int>(position * static_cast<float>(range.Stops()) + 0.5F));
}
}

// The slider of the Options menu. The native SliderWidget gets its range from the game's own code, and the SDK can only
// read that range. So this one uses the same artwork and moves the handle itself.
class Slider {
public:
	using Format = std::function<std::string(int)>;

	// The tooltip explains the setting, as in the Options menu. It can have several lines or be an "@d2r:Key".
	// `valueWidth` is the room for the value on the left of the artwork.
	Slider(std::string name, const Position& at, const Range& range, Format format, std::string tooltip = {}, int valueWidth = 310);

	// The artwork and the value on its left.
	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);
	void Set(const Ui& ui, int value);
	void SetRange(const Range& range); // the next Set() moves the handle

	void SetEnabled(const Ui& ui, bool enabled); // a disabled slider takes no clicks and cannot be dragged

	// Handles a click on an arrow. Returns false if the command is not from this slider.
	auto OnCommand(std::string_view command, int& value) const -> bool;

	// Call this in every UI update while the panel is open. Returns true if the mouse changed the value.
	auto Drag(const Ui& ui, const Mouse& mouse, int& value) -> bool;

	// The part of Drag without the game.
	auto DragTo(float x, float y, const D2RL::Widgets::ScreenRect& track, bool pressed, int& value) -> bool;

private:
	auto HandleBox(int value) const -> Box;

	std::string        name_;
	Position           at_;
	Range              range_;
	Format             format_;
	std::string        tooltip_;
	int                valueWidth_;
	Label              label_;
	WidgetHandle       track_  = NoItem;
	WidgetHandle       handle_ = NoItem;
	WidgetHandle       down_   = NoItem;
	WidgetHandle       up_     = NoItem;
	WidgetHandle       shade_  = NoItem; // over a disabled slider and its value
	bool               enabled_ = true;
	std::optional<int> shown_;
	bool               dragging_ = false;
};

}
