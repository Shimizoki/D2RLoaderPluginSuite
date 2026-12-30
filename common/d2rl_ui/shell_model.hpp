// Where the parts of a PanelShell go (design/panel-shell/2-layout.md). No game or SDK dependencies, so tests can use it.
#pragma once

#include "layout.hpp"
#include "tab_art.hpp"

#include <algorithm>
#include <optional>
#include <vector>

namespace d2rl_ui::shell {

enum class Kind {
	Side,   // the waypoint panel
	Dialog, // the titled modal
};

// Around the body below tabs.
enum class Border {
	Default, // gold for a side panel with tabs, a box for a dialog with tabs
	None,
	Gold,
	Box, // a dark box with a thin edge
};

// From the edges of the window to the body.
struct Padding {
	int left, top, right, bottom;
};

struct Spec {
	Kind kind;
	int  width, height;
	int  centerY; // of the window, from the center of the screen
};

inline constexpr int SideWidth     = 1162;
inline constexpr int PictureHeight = 1507; // of the waypoint picture. A side panel of another height is built
inline constexpr int DialogBottom  = 75;   // how far the built frame reaches in
inline constexpr int DialogSide    = 75;
inline constexpr int DialogTop     = 134;  // with the title band
inline constexpr int BorderPadding = 20;   // from a border to the body, on all four sides
// A dialog without tabs has only the border of its window, which ends further out than the frame reaches with its
// shadow. At the sides the body is measured from the corner ornaments, so that what is in a bottom corner is as far from
// the ornament as from the rail below it.
inline constexpr int DialogEdge   = 33; // the rail at the bottom
inline constexpr int DialogBand   = 93; // the title band
inline constexpr int DialogCorner = 66; // from a side to where the corner ornaments end (ModalCup.clear)

// The pane of a built side panel, which is strips of the waypoint picture below the title.
// The row of buttons at the bottom of a panel (design/text-box).
inline constexpr int FooterGap   = 28; // between buttons, as in the Options menu
inline constexpr int FooterAbove = 24; // between the body and the buttons

inline constexpr int PaneX      = 136;
inline constexpr int PaneY      = 135;
inline constexpr int PaneWidth  = 890;
inline constexpr int PaneEnd    = 70; // from the bottom of the window to the end of the pane
inline constexpr int PaneStone  = 14; // the stone edge at its top
inline constexpr int PaneFoot   = 100; // the height of the lower strip, unless a panel says where it starts
inline constexpr int PaneLine   = 88; // from the bottom of the window to the painted gold line in the lower strip

constexpr auto Side(int height = PictureHeight, int centerY = -120) -> Spec { return { Kind::Side, SideWidth, height, centerY }; }
constexpr auto Dialog(int width, int height, int centerY = 0) -> Spec { return { Kind::Dialog, width, height, centerY }; }

constexpr auto IsPicture(const Spec& spec) -> bool { return spec.kind == Kind::Side && spec.height == PictureHeight; }

struct Places {
	Box frame, title;
	Box tabRow, border; // empty without tabs
	Box body;
	Box footer; // empty without one; the body ends above it
};

// All boxes are from the center of the screen. `padding` replaces the one of the game.
constexpr auto PlacesOf(const Spec& spec, bool tabs, const std::optional<Padding>& padding = std::nullopt, int footerHeight = 0) -> Places {
	const bool side = spec.kind == Kind::Side;
	const Box  frame { -((spec.width + 1) / 2), spec.centerY - (side ? (spec.height + 1) / 2 : spec.height / 2), spec.width, spec.height };
	const auto at = [&](int x, int y, int width, int height) { return Box { frame.x + x, frame.y + y, width, height }; };

	Places places {};
	places.frame = frame;
	places.title = !side ? at(150, 33, spec.width - 300, 64) : at(91, IsPicture(spec) ? 64 : 30, 972, 71);

	Padding standard { DialogCorner + BorderPadding, DialogBand + BorderPadding, DialogCorner + BorderPadding, DialogEdge + BorderPadding };
	if (side) {
		const int row    = IsPicture(spec) ? 201 : 150;
		const int top    = row + TabArt::Height - 1;
		const int height = std::min(1112, spec.height - top - (IsPicture(spec) ? DialogBottom : PaneLine));
		if (tabs) {
			places.tabRow = at(148, row, 865, TabArt::Height);
			places.border = at(150, top, 862, height);
		}
		// Without tabs there is no gold line at the top, and the body starts below the stone edge of the pane.
		const int from = tabs || IsPicture(spec) ? top : PaneY + PaneStone;
		standard       = { 150 + BorderPadding, from + BorderPadding, 150 + BorderPadding, spec.height - top - height + BorderPadding };
	} else if (tabs) {
		const int width = spec.width - 2 * DialogSide;
		const int top   = DialogTop + 90;
		places.tabRow   = at(DialogSide, DialogTop, width, TabArt::Height);
		places.border   = at(DialogSide, top, width, spec.height - top - DialogBottom);
		standard        = { DialogSide + BorderPadding, top + BorderPadding, DialogSide + BorderPadding, DialogBottom + BorderPadding };
	}

	const Padding pad = padding.value_or(standard);
	places.body       = at(pad.left, pad.top, spec.width - pad.left - pad.right, spec.height - pad.top - pad.bottom);
	if (footerHeight > 0) {
		places.body.height -= footerHeight + FooterAbove;
		places.footer = { places.body.x, places.body.y + places.body.height + FooterAbove, places.body.width, footerHeight };
	}
	return places;
}

// Where `count` buttons of one width go in the room of a footer: a centered row, the first button on the left. `art` is
// the width of the game's button, and `label` the width that the widest words need, or 0 if that is not known. Buttons
// are as wide as the art, or wider for the words. A row that is too wide makes them as narrow as the words allow, and
// if that is still too wide, more rows follow. The last row is in the room, and the ones before it go above it.
inline auto FooterPlaces(const Box& room, int count, int art, int label) -> std::vector<Box> {
	std::vector<Box> places;
	if (count <= 0) return places;
	int width = std::max(art, label);
	if (label > 0 && count * width + (count - 1) * FooterGap > room.width) width = label;
	const int row  = std::clamp((room.width + FooterGap) / (width + FooterGap), 1, count);
	const int rows = (count + row - 1) / row;
	for (int i = 0; i < count; ++i) {
		const int inRow = std::min(row, count - i / row * row);
		const int left  = room.x + (room.width - inRow * width - (inRow - 1) * FooterGap) / 2;
		places.push_back({ left + i % row * (width + FooterGap), room.y - (rows - 1 - i / row) * (room.height + FooterGap), width, room.height });
	}
	return places;
}

}
