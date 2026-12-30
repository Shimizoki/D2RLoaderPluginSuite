// The frames of the text boxes (design/text-box), from the game's input art. No game or SDK dependencies.
#pragma once

#include <d2rl_ui/card_build.hpp>
#include <d2rl_ui/sprite.hpp>

#include <algorithm>

namespace d2rl_ui::input_art {

// The single-line box: a slot of the Loot Filter, whose visible frame is 102 high in a picture of 113.
inline constexpr const char* SlotFile = "data/hd/global/ui/panel/loot_filter/lootfilter_rulenameinput.sprite";
inline constexpr int         Height   = 102; // of the box in the art

// The picture around the box, for the shadow and the ornaments.
inline constexpr int MarginX = 10, MarginY = 11;

// The gold ornament at each end of the slot, with its shadow: its columns from the end of the picture, and its rows.
// Over `OrnamentFade` rows at its top and bottom it goes over into what is under it.
inline constexpr int OrnamentWidth = 24, OrnamentTop = 28, OrnamentRows = 54, OrnamentFade = 8;

// The multi-line box: the frame of the code field of the Loot Filter, which card::Build makes at any size.
inline constexpr card::Art CodeField { "codefield", "Code field", "data/hd/global/ui/panel/loot_filter/lootfilter_codeinput.sprite", 20, { 24, 20, 1040, 276 } };

// The slot as a picture for a box of this size, without scaling. A narrower box keeps the two ends. A lower one keeps the
// top and the bottom, and the ornaments are put back in the middle of its height. Empty if the art is too small for it.
inline auto Slot(const Bitmap& art, int width, int height) -> Bitmap {
	const int sheetWidth = width + MarginX, sheetHeight = height + MarginY;
	if (width <= 0 || art.height != Height + MarginY || sheetWidth > art.width || sheetWidth < 2 * OrnamentWidth || sheetHeight > art.height || sheetHeight < OrnamentRows) return {};
	const Bitmap cut = CutEnds(art, art.width, sheetWidth);
	if (sheetHeight == art.height) return cut;

	Bitmap       out(sheetWidth, sheetHeight);
	const int    top = sheetHeight / 2;
	const size_t row = static_cast<size_t>(sheetWidth) * 4;
	for (int y = 0; y < sheetHeight; ++y) std::copy_n(cut.At(0, y < top ? y : art.height - (sheetHeight - y)), row, out.At(0, y));
	const int at = (sheetHeight - OrnamentRows) / 2;
	for (int j = 0; j < OrnamentRows; ++j) {
		const int share = std::min({ j + 1, OrnamentRows - j, OrnamentFade });
		for (int i = 0; i < 2 * OrnamentWidth; ++i) {
			const int      x    = i < OrnamentWidth ? i : sheetWidth - 2 * OrnamentWidth + i;
			const uint8_t* from = cut.At(x, OrnamentTop + j);
			uint8_t*       to   = out.At(x, at + j);
			for (int c = 0; c < 4; ++c) to[c] = static_cast<uint8_t>((from[c] * share + to[c] * (OrnamentFade - share) + OrnamentFade / 2) / OrnamentFade);
		}
	}
	return out;
}

}
