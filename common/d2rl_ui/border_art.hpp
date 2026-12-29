// Borders of any size for tab panels and tabbed frames, cut from two pictures of the game. No game or SDK dependencies.
//
//   Gold   the line around the list of the waypoint panel, two units thick. Each side is that side of the line, stretched.
//   Stone  what the waypoint panel has around that line: a lattice and a moulded rim. The lattice is a carving that
//          repeats, so it is laid in step, each repeat from another place of the picture, with its own wear. The sides of
//          the rim are stretched.
//   Inlay  the recess of the weapon swap in the inventory: a bevel around rough dark stone, in shadow below the top and
//          beside the sides. The stone is quilted from random pieces, so that a large one does not repeat,
//          and none of them is mirrored.
//
// The inside of Gold and Stone is transparent, and an Inlay is opaque.
#pragma once

#include <d2rl_ui/layout.hpp>
#include <d2rl_ui/sprite.hpp>

#include <array>

namespace d2rl_ui {

enum class BorderStyle { Gold, Stone, Inlay };

// How far a border reaches into its box from each side.
struct BorderInsets {
	int left, top, right, bottom;
};

constexpr auto InsetsOf(BorderStyle style) -> BorderInsets {
	switch (style) {
	case BorderStyle::Gold: return { 3, 3, 3, 3 }; // the line and a gap of one, as around the weapon swap
	case BorderStyle::Stone: return { 79, 54, 79, 65 };
	default: return { 9, 9, 9, 9 };
	}
}

// What is left of `box` inside of the border, for its content or a second border.
constexpr auto Inside(BorderStyle style, const Box& box) -> Box {
	const BorderInsets in = InsetsOf(style);
	return { box.x + in.left, box.y + in.top, box.width - in.left - in.right, box.height - in.top - in.bottom };
}

class BorderArt {
public:
	// The waypoint panel, for Gold and Stone, and the inventory, for Inlay. Both pictures are Width x Height.
	static constexpr const char* WaypointFile  = "data/hd/global/ui/panel/waypoints/waypoints_base.sprite";
	static constexpr const char* InventoryFile = "data/hd/global/ui/panel/inventory/background.sprite";
	static constexpr int         Width = 1162, Height = 1507;

	static constexpr int Version = 3; // changes when the same size gives another picture, to name sprites by content
	static constexpr int MaxSide = 4096;

	static constexpr auto FileOf(BorderStyle style) -> const char* { return style == BorderStyle::Inlay ? InventoryFile : WaypointFile; }

	// A border must have this much more than its insets in each direction.
	static constexpr int MinInside = 8;

	// Takes FileOf(style). False, and not usable, if it is not the size that was measured.
	auto Load(BorderStyle style, const Bitmap& picture) -> bool;
	auto Loaded() const -> bool { return !picture_.pixels.empty(); }

	// Empty if not loaded for this style or the size is out of range.
	auto Build(BorderStyle style, int width, int height) const -> Bitmap;

private:
	auto Gold(int width, int height) const -> Bitmap;
	auto Stone(int width, int height) const -> Bitmap;
	auto Inlay(int width, int height) const -> Bitmap;

	Bitmap      picture_;
	const char* file_ = nullptr; // the one that was loaded
};

}
