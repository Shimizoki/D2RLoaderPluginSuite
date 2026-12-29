// The widths of the letters of a TrueType or OpenType font, to know how wide a text is on the screen: the SDK cannot
// measure one. No game or SDK dependencies. A plugin reads the font from the files of the game.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <unordered_map>

namespace d2rl_ui {

class FontMetrics {
public:
	FontMetrics() = default;

	// Empty, so not Loaded(), for a file that is not such a font.
	explicit FontMetrics(std::span<const uint8_t> file) { Read(file); }

	auto Loaded() const -> bool { return !advances_.empty(); }

	// The width of a UTF-8 text on one line, in em. A letter that the font does not have counts as a square if it is of a
	// wide script (Chinese, Japanese, Korean), which another font of the game draws.
	auto Width(std::string_view text) const -> float {
		float width = 0;
		for (size_t i = 0; i < text.size();) {
			const auto lead   = static_cast<uint8_t>(text[i]);
			const int  length = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
			uint32_t   code   = length == 1 ? lead : lead & (0x7FU >> length);
			for (int k = 1; k < length && i + k < text.size(); ++k) code = (code << 6) | (static_cast<uint8_t>(text[i + k]) & 0x3FU);
			i += static_cast<size_t>(length);
			const auto found = advances_.find(code);
			width += found != advances_.end() ? found->second : code >= 0x2E80 ? 1.0F : 0.6F;
		}
		return width;
	}

private:
	// Only the tables that are needed: head (units per em), hhea and hmtx (advances), and cmap (format 4).
	void Read(std::span<const uint8_t> file) {
		const auto u16 = [&](size_t at) -> uint32_t { return at + 2 <= file.size() ? (file[at] << 8U) | file[at + 1] : 0U; };
		const auto u32 = [&](size_t at) -> uint32_t { return (u16(at) << 16U) | u16(at + 2); };
		const auto table = [&](std::string_view tag) -> size_t {
			for (uint32_t i = 0; i < u16(4); ++i) {
				const size_t record = 12 + 16 * static_cast<size_t>(i);
				if (record + 16 <= file.size() && std::string_view(reinterpret_cast<const char*>(file.data() + record), 4) == tag) return u32(record + 8);
			}
			return 0;
		};
		const size_t   head = table("head"), hhea = table("hhea"), hmtx = table("hmtx"), cmap = table("cmap");
		const uint32_t unitsPerEm = head != 0 ? u16(head + 18) : 0;
		const uint32_t metrics    = hhea != 0 ? u16(hhea + 34) : 0;
		if (unitsPerEm == 0 || metrics == 0 || hmtx == 0 || cmap == 0) return;
		const auto advance = [&](uint32_t glyph) {
			return static_cast<float>(u16(hmtx + 4 * static_cast<size_t>(glyph < metrics ? glyph : metrics - 1))) / static_cast<float>(unitsPerEm);
		};

		for (uint32_t i = 0; i < u16(cmap + 2); ++i) {
			const size_t map = cmap + u32(cmap + 4 + 8 * static_cast<size_t>(i) + 4);
			if (u16(map) != 4) continue;
			const size_t twice = u16(map + 6); // two bytes for each segment
			const size_t ends = map + 14, starts = ends + twice + 2, deltas = starts + twice, offsets = deltas + twice;
			for (size_t k = 0; k < twice; k += 2) {
				const uint32_t last = u16(ends + k), delta = u16(deltas + k), offset = u16(offsets + k);
				for (uint32_t code = u16(starts + k); code <= last && code < 0xFFFF; ++code) {
					uint32_t glyph = code;
					if (offset != 0) glyph = u16(offsets + k + offset + 2 * static_cast<size_t>(code - u16(starts + k)));
					if (offset == 0 || glyph != 0) glyph = (glyph + delta) & 0xFFFF;
					if (glyph != 0) advances_.emplace(code, advance(glyph));
				}
			}
			return;
		}
	}

	std::unordered_map<uint32_t, float> advances_;
};

}
