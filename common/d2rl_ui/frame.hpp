// Builds windows of any size that look like a framed picture of the game, from that picture alone. frame_style.hpp
// says which pictures and how they are laid out. No game or SDK dependencies; window.hpp reads the picture from the game
// and shows the result.
//
// The picture is first split into the stone behind the window and the frame with its shadow. A window is then made
// from parts: the four corners as they are, and each edge from
//   profile  one cross-section, the median of every row along the edge (the bevels and the shadow, without damage)
//   grain    what is left of the stone after the damage is taken out, quilted from random pieces so that it never repeats
//   chips    the damage of the frame, cut out as signed differences and scattered again at the same depth
// The edges share their chips, and every use of a chip is mirrored, stretched and faded by chance. The stone is never mirrored. A big mark or a
// bold chip comes up every 230 pixels or so, so that no long stretch stays clean.
#pragma once

#include <d2rl_ui/frame_style.hpp>
#include <d2rl_ui/sprite.hpp>

#include <cstdint>
#include <memory>
#include <span>

namespace d2rl_ui {

class FrameArt {
public:
	static constexpr int MaxSide = 4096;

	// Changes when the same size and seed give another picture, to name sprites by their content.
	static constexpr int Version = 3;

	explicit FrameArt(const FrameStyle& style = frames::ModalXl);
	~FrameArt();
	FrameArt(const FrameArt&)                    = delete;
	auto operator=(const FrameArt&) -> FrameArt& = delete;

	// Takes the picture apart. False, and not usable, if it is not the picture that was measured.
	auto Load(const Bitmap& picture) -> bool;
	auto Loaded() const -> bool { return parts_ != nullptr; }

	auto Style() const -> const FrameStyle& { return style_; }
	auto MinWidth() const -> int { return 2 * style_.cornerWidth; }
	auto MinHeight() const -> int { return style_.topCorner + style_.bottomCorner; }

	// A window, opaque, with a button slot along the top around each x in `slots` (see FrameMount; the y of a button is
	// Style().mount.y). The same size, seed and slots give the same picture. Empty if not loaded, the size is out of range
	// or the slots do not fit.
	auto Build(int width, int height, uint32_t seed, std::span<const int> slots = {}) const -> Bitmap;

	// The least and the most that the middle of a slot can be, and two slots are at least Style().mount.beside apart.
	// How close two buttons are says what is between them (see FrameMount). Styles without a mount take no slots.
	auto FirstSlot() const -> int;
	auto LastSlot(int width) const -> int;
	auto SlotsFit(int width, std::span<const int> slots) const -> bool;

	// The two layers of the picture: the stone behind the window, and the frame over it.
	auto Stone() const -> Bitmap;
	auto Border() const -> Bitmap;

private:
	struct Parts;
	FrameStyle                   style_;
	std::unique_ptr<const Parts> parts_;
};

}
