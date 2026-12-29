// Builds tabs of any size from the game's picture of the waypoint tab. No game or SDK dependencies.
//
// The picture has two frames: the active tab with its blue marker, and an inactive one. A tab of another size keeps the
// corners, and makes the gold border and the stone between them new: the soft light of the picture stretched once over
// the tab, and its grain in random pieces, never mirrored. The marker is cut out, so that it keeps its shape. The game has no art for a hovered, pressed or disabled tab, so those are made
// from the inactive one.
#pragma once

#include <d2rl_ui/sprite.hpp>

#include <vector>

namespace d2rl_ui {

// `total` divided into `count` widths that differ by one at most, so that tabs fill a width with no gap.
inline auto SplitWidths(int total, int count) -> std::vector<int> {
	std::vector<int> widths;
	for (int i = 0; i < count; ++i) widths.push_back(total / count + (i < total % count ? 1 : 0));
	return widths;
}

class TabArt {
public:
	static constexpr const char* File = "data/hd/global/ui/panel/waypoints/waypoints_tab.sprite";

	static constexpr int Version   = 2; // changes when the same size gives another picture, to name sprites by content
	static constexpr int Height    = 66; // of the tab in the game
	static constexpr int Shadow    = 3;  // rows below a tab, so a picture is this much higher than its tab
	static constexpr int MinWidth  = 16;
	static constexpr int MinHeight = 16;
	static constexpr int MaxSide   = 4096;

	// The frames of Buttons(), in the order of a button of the game.
	static constexpr int Normal = 0, Pressed = 1, Disabled = 2, Hovered = 3, States = 4;

	static constexpr int MarkerWidth  = 30;
	static constexpr int MarkerHeight = 31;

	// Where the marker goes, from the left and top of a tab.
	static constexpr auto MarkerX(int width) -> int { return (width - MarkerWidth) / 2; }
	static constexpr auto MarkerY(int height) -> int { return height - 17; }

	// False, and not usable, if it is not the picture that was measured.
	auto Load(const Bitmap& picture) -> bool;
	auto Loaded() const -> bool { return !picture_.pixels.empty(); }

	// The inactive tab in its four states, side by side. Each frame is width x (height + Shadow). Empty if not loaded or
	// the size is out of range.
	auto Buttons(int width, int height) const -> Bitmap;

	// The active tab without its marker, width x (height + Shadow).
	auto Active(int width, int height) const -> Bitmap;

	auto Marker() const -> Bitmap;

private:
	auto Body(int frame, int width, int height) const -> Bitmap;

	Bitmap picture_; // without the marker
	Bitmap marker_;  // as it is
};

}
