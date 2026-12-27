// What FrameArt (frame.hpp) has to know about one framed picture of the game. To add a kind of frame, measure its
// picture and add a FrameStyle here. All measurements are for the pictures of D2R 3.4.
#pragma once

#include <array>
#include <cstddef>
#include <span>

namespace d2rl_ui {

// A gouge or crack that is too good to leave to the search: from and to along the whole side, and from and to in depth
// from the outside.
struct FrameMark {
	int first, last, top, bottom;
};

struct FrameRect {
	int left, top, right, bottom;
};

// Painted over before the picture is taken apart: this rectangle, right and bottom excluded, is copied from `down` rows
// further down in the picture.
struct FramePatch {
	FrameRect to;
	int       down;
};

// Painted over before the picture is taken apart, ahead of the patches: this rectangle is the same one of the other
// side of the picture, mirrored, and made as bright as this side. It is part of a rail that runs across, or `down`, and
// ends where the rail of this side goes on.
struct FrameMirror {
	FrameRect to; // right and bottom excluded
	bool      down;
};

// A place in a top corner that is made to hold a button, by its middle: from the left or right side of a window, and
// from its top.
struct FrameSlot {
	bool right;
	int  x, y;
};

// A button slot that can go anywhere along the top edge. It is made of the slot in the top right corner of the picture:
// the pixels left of its middle, then the same mirrored. The slot ends the knotwork of the rail on both sides, so it
// needs no pattern in step. How close the middles of two buttons are says what is between them, also when one of them
// is in a corner slot:
//   2 * half or more   the rail goes on between them, with an end on both sides
//   thin to that       one divider, half way
//   beside to thin     nothing, the buttons sit side by side
struct FrameMount {
	int x, y;       // the middle of the button: x from the right side of the picture, y from the top of a window
	int half, rows; // half the width of the piece, and its height from the top; no slots if `half` is zero
	int cap;        // from the middle of the button to the middle of the end of the rail
	int thin, beside;
};

// For a frame whose picture has no slot: the moulding along the inner edge of its rail bends down around the button, as
// it does around the corner ornaments. It is drawn from the cross-sections of the top and side rails. The button, its y
// and the distances between buttons are those of FrameMount; `rows` there is as far down as this draws.
struct FrameCup {
	int inner;        // the inner edge of the rail, from the outside; no cup if zero
	int flat;         // the moulding starts here; above it is the flat of the rail
	int half, bottom; // half the width of the cup around one button, and its lower edge
	int radius;       // of its lower corners
	int fillet;       // of the turns where it leaves the rail
	int clear;        // from a side of the window to where the corner ornament ends
};

// The shadow that the frame casts on the inside: the brightness of the picture at these distances from each side. The
// thirteenth value and those after it are out of the shadow.
inline constexpr std::array<float, 15> ShadowKnots { 0, 1, 2, 3, 4, 6, 8, 10, 13, 16, 20, 25, 30, 40, 50 };
struct FrameShadow {
	std::array<float, 15> top, bottom, left, right;
};

struct FrameStyle {
	const char* name; // in the names of its sprites, so each style has its own
	const char* art;  // the game file
	int         width, height;

	// The corners are pasted as they are, so they are also the least size of a window.
	int cornerWidth, topCorner, bottomCorner;
	// How far each edge reaches inward, with its shadow.
	int topDepth, sideDepth, bottomDepth;
	int topFrame; // rows of the top edge that carry chips; 0 for all of the frame

	FrameRect   inside; // the dark middle, right and bottom included
	FrameRect   box;    // a dark box that is painted into the picture, right and bottom excluded; empty if none
	FrameShadow shadow;

	std::span<const FrameMark> topMarks, bottomMarks, leftMarks, rightMarks;

	// Pixels after which a carved pattern of the edges repeats, 0 for plain edges. The pattern is taken from the edge and
	// tiled, a little stretched so that it meets both corners.
	float period = 0;
	// Below zero the inside is found by its darkness. Else it is the rectangle of `inside`, with its top corners rounded by
	// this radius, for an inside that is not much darker than the frame.
	int   topRadius = -1;
	// The picture is lit more from above, so the edges go over from the light at one corner to the light at the other, and
	// a window of any height goes from the light at the top of the picture to that at its bottom.
	bool  matchLight = false;
	// Clean stone of the inside to make the background from, right and bottom excluded, at least 192 rows. Empty for the
	// rows just below the top of the inside.
	FrameRect sample {};
	// Makes a kind of frame that the game has no picture of.
	std::span<const FramePatch> patches {};
	std::span<const FrameMirror> mirrors {};
	std::span<const FrameSlot>   slots {}; // the corner slots
	FrameMount                   mount {}; // for slots that can go anywhere along the top
	FrameCup                     cup {};   // how those are drawn if the picture has no slot
};

namespace frames {

// The two modals share their frame: the same top, sides and marks.
inline constexpr FrameMark ModalTopMarks[] { { 55, 77, 3, 11 }, { 530, 568, 12, 21 } };
inline constexpr FrameMark ModalBottomMarks[] { { 73, 100, 4, 25 } };
inline constexpr FrameMark ModalLeftMarks[] { { 28, 60, 4, 25 }, { 122, 142, 13, 27 } };
inline constexpr FrameMark ModalRightMarks[] { { 133, 165, 0, 13 } };

inline constexpr FrameShadow ModalShadow {
	.top    = { 5.4f, 5.5f, 5.6f, 5.9f, 6.3f, 7.0f, 7.9f, 8.7f, 10.7f, 11.9f, 12.6f, 13.0f, 13.8f, 15.0f, 15.0f },
	.bottom = { 8.0f, 8.0f, 8.2f, 8.2f, 8.3f, 9.0f, 9.3f, 9.5f, 9.6f, 9.7f, 9.8f, 9.8f, 9.9f, 10.0f, 10.0f },
	.left   = { 4.4f, 4.5f, 4.7f, 5.0f, 5.4f, 5.9f, 6.2f, 7.0f, 8.1f, 9.2f, 9.8f, 10.7f, 10.9f, 11.1f, 11.1f },
	.right  = { 4.2f, 4.2f, 4.3f, 4.5f, 4.7f, 4.9f, 5.3f, 5.5f, 6.1f, 6.6f, 7.4f, 9.1f, 10.6f, 11.6f, 11.6f },
};

// Neither modal has a slot, so the rail bends around the buttons.
inline constexpr FrameMount ModalMount { .x = 41, .y = 43, .half = 56, .rows = 112, .cap = 0, .thin = 72, .beside = 68 };
inline constexpr FrameCup   ModalCup { .inner = 38, .flat = 14, .half = 46, .bottom = 88, .radius = 16, .fillet = 14, .clear = 66 };

// The window with a title band.
inline constexpr FrameStyle ModalXl {
	.name         = "titled",
	.art          = "data/hd/global/ui/panel/modals/modal_bg_xl.sprite",
	.width        = 1245,
	.height       = 515,
	.cornerWidth  = 96,
	.topCorner    = 134, // holds the title band
	.bottomCorner = 96,
	.topDepth     = 134,
	.sideDepth    = 75,
	.bottomDepth  = 75,
	.topFrame     = 34, // below is the title band
	.inside       = { 32, 93, 1210, 482 },
	.box          = { 938, 454, 1014, 483 },
	.shadow       = ModalShadow,
	.topMarks     = ModalTopMarks,
	.bottomMarks  = ModalBottomMarks,
	.leftMarks    = ModalLeftMarks,
	.rightMarks   = ModalRightMarks,
	.mount        = ModalMount,
	.cup          = ModalCup,
};

// The same window without the title band.
inline constexpr FrameStyle ModalNoTitle {
	.name         = "plain",
	.art          = "data/hd/global/ui/panel/modals/modal_no_title_bg.sprite",
	.width        = 1245,
	.height       = 453,
	.cornerWidth  = 96,
	.topCorner    = 96,
	.bottomCorner = 96,
	.topDepth     = 75,
	.sideDepth    = 75,
	.bottomDepth  = 75,
	.topFrame     = 0,
	.inside       = { 32, 32, 1210, 420 },
	.box          = {},
	.shadow       = ModalShadow,
	.topMarks     = ModalTopMarks,
	.bottomMarks  = ModalBottomMarks,
	.leftMarks    = ModalLeftMarks,
	.rightMarks   = ModalRightMarks,
	.mount        = ModalMount,
	.cup          = ModalCup,
};

// The rail of the options steps around its top right corner, to hold the close button.
inline constexpr FrameSlot OptionsSlots[] { { true, 41, 43 }, { false, 41, 43 } };

// The window of the options in the main menu: carved knotwork around a title band and a mottled inside.
inline constexpr FrameStyle Options {
	.name         = "options",
	.art          = "data/hd/global/ui/panel/options/frontendoptionsbg.sprite",
	.width        = 1950,
	.height       = 1635,
	.cornerWidth  = 140, // holds the ornaments of the title band and the step of the rail at the top right
	.topCorner    = 190, // holds the title band
	.bottomCorner = 120,
	.topDepth     = 190,
	.sideDepth    = 90,
	.bottomDepth  = 90,
	.topFrame     = 56, // below is the title band
	.inside       = { 69, 143, 1880, 1562 },
	.box          = {},
	.shadow       = {
		.top    = { 5, 4, 4, 5, 5, 8, 11, 14, 17, 20, 23, 26, 27, 29, 30 },
		.bottom = { 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13 },
		.left   = { 6, 7, 9, 11, 12, 13, 13, 14, 14, 14, 14, 14, 14, 14, 14 },
		.right  = { 6, 9, 10, 11, 13, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14 },
	},
	.topMarks     = {},
	.bottomMarks  = {},
	.leftMarks    = {},
	.rightMarks   = {},
	.period       = 116.5f,
	.topRadius    = 14,
	.matchLight   = true,
	.sample       = { 300, 400, 1650, 880 }, // the middle: toward its sides the inside gets much darker
	.slots        = std::span { OptionsSlots }.first(1),
	.mount        = { .x = 41, .y = 43, .half = 56, .rows = 62, .cap = 36, .thin = 72, .beside = 68 },
};

// The same window without its title band. The game has no picture of it, so the band is painted over: the inside and the
// rim above it from further down, and the edges of the band beside them from one knot further down.
inline constexpr FramePatch OptionsNoTitlePatches[] {
	{ { 69, 60, 1881, 157 }, 74 },
	{ { 55, 57, 69, 157 }, 117 },
	{ { 1881, 57, 1896, 157 }, 117 },
};
inline constexpr FrameStyle OptionsNoTitle = [] {
	FrameStyle style  = Options;
	style.name        = "options-plain";
	style.topCorner   = 120; // still holds the step of the rail
	style.topDepth    = 120;
	style.inside.top  = 69; // as far in as the sides
	style.patches     = OptionsNoTitlePatches;
	return style;
}();

// The same two with a second slot in the top left corner, mirrored from the top right. The knotwork of the two sides is
// not in step, so the copy ends just past the step of the rail, which breaks the pattern anyway. The outermost bevel
// stays as it is.
inline constexpr FrameMirror OptionsLeftSlot[] {
	{ { 7, 7, 86, 57 }, false },
	{ { 7, 57, 56, 90 }, true },
};
constexpr auto WithLeftSlot(FrameStyle style, const char* name) -> FrameStyle {
	style.name    = name;
	style.mirrors = OptionsLeftSlot;
	style.slots   = OptionsSlots;
	return style;
}
inline constexpr FrameStyle OptionsTwoSlots        = WithLeftSlot(Options, "options-both");
inline constexpr FrameStyle OptionsNoTitleTwoSlots = WithLeftSlot(OptionsNoTitle, "options-plain-both");

// The modals with a button in the top right corner, where the close button goes, or in both top corners.
constexpr auto WithCorners(FrameStyle style, const char* name, size_t slots) -> FrameStyle {
	style.name  = name;
	style.slots = std::span { OptionsSlots }.first(slots); // the same places as those of the options
	return style;
}
inline constexpr FrameStyle ModalXlOneSlot       = WithCorners(ModalXl, "titled-one", 1);
inline constexpr FrameStyle ModalXlTwoSlots      = WithCorners(ModalXl, "titled-both", 2);
inline constexpr FrameStyle ModalNoTitleOneSlot  = WithCorners(ModalNoTitle, "plain-one", 1);
inline constexpr FrameStyle ModalNoTitleTwoSlots = WithCorners(ModalNoTitle, "plain-both", 2);

}

}
