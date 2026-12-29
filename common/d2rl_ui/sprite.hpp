// Reads and makes D2R .sprite files in memory, to take game art apart and to register new art. No game or SDK
// dependencies.
//
// A sprite is a 40-byte header and then the pixels, RGBA with straight alpha, top row first:
//   0  "SpA1"
//   4  uint16  version, 31
//   6  uint16  width of one frame
//   8  uint32  width of all frames
//   12 uint32  height
//   20 uint32  number of frames
//   32 uint32  bytes of pixels
//   36 uint32  bytes per pixel, 4
// A game sprite has a second file, name.lowend.sprite, at half the size.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace d2rl_ui {

inline constexpr size_t SpriteHeaderSize = 40;

struct Bitmap {
	int                  width  = 0;
	int                  height = 0;
	std::vector<uint8_t> pixels; // RGBA, width * height * 4

	Bitmap() = default;
	Bitmap(int w, int h) : width(w), height(h), pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 4) {}

	auto At(int x, int y) -> uint8_t* { return pixels.data() + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4; }
	auto At(int x, int y) const -> const uint8_t* { return pixels.data() + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4; }
};

// Half the size, for the lowend file. An odd last row or column is dropped, as the game's own sprites do. Each of the
// `frames` that are side by side is halved on its own.
inline auto HalfSize(const Bitmap& source, int frames = 1) -> Bitmap {
	const int frame = source.width / frames;
	Bitmap    half(frame / 2 * frames, source.height / 2);
	for (int y = 0; y < half.height; ++y) {
		for (int x = 0; x < half.width; ++x) {
			const int      from = x / (frame / 2) * frame + x % (frame / 2) * 2;
			const uint8_t* four[] { source.At(from, y * 2), source.At(from + 1, y * 2), source.At(from, y * 2 + 1), source.At(from + 1, y * 2 + 1) };
			int color[3] {};
			int alpha = 0;
			for (const auto* pixel : four) {
				alpha += pixel[3];
				for (int c = 0; c < 3; ++c) color[c] += pixel[c] * pixel[3]; // a transparent pixel gives no color
			}
			uint8_t* out = half.At(x, y);
			for (int c = 0; c < 3; ++c) out[c] = static_cast<uint8_t>(alpha == 0 ? 0 : (color[c] + alpha / 2) / alpha);
			out[3] = static_cast<uint8_t>((alpha + 2) / 4);
		}
	}
	return half;
}

// The pixels of a sprite with one frame. Empty for anything else. With `sheet`, a sprite with several frames gives its
// whole picture.
inline auto DecodeSprite(const std::vector<uint8_t>& file, bool sheet = false) -> Bitmap {
	if (file.size() < SpriteHeaderSize || file[0] != 'S' || file[1] != 'p' || file[2] != 'A' || file[3] != '1') return {};
	const auto get = [&](size_t at, int bytes) {
		uint32_t value = 0;
		for (int i = 0; i < bytes; ++i) value |= static_cast<uint32_t>(file[at + static_cast<size_t>(i)]) << (8 * i);
		return value;
	};
	const uint32_t width = get(8, 4), height = get(12, 4);
	if (get(4, 2) != 31 || (!sheet && get(20, 4) != 1) || get(36, 4) != 4 || width == 0 || height == 0 || width > 0xFFFF || height > 0xFFFF) return {};
	const uint64_t pixels = static_cast<uint64_t>(width) * height * 4;
	if (get(32, 4) != pixels || file.size() - SpriteHeaderSize != pixels) return {};
	Bitmap bitmap(static_cast<int>(width), static_cast<int>(height));
	bitmap.pixels.assign(file.begin() + static_cast<std::ptrdiff_t>(SpriteHeaderSize), file.end());
	return bitmap;
}

// The picture at a smaller width without scaling: the left and the right end of its first `frame` columns. Empty if it
// is not wide enough.
inline auto CutEnds(const Bitmap& source, int frame, int width) -> Bitmap {
	if (width <= 0 || width > frame || frame > source.width) return {};
	Bitmap    cut(width, source.height);
	const int left = width / 2, right = width - left;
	for (int y = 0; y < cut.height; ++y) {
		std::copy_n(source.At(0, y), static_cast<size_t>(left) * 4, cut.At(0, y));
		std::copy_n(source.At(frame - right, y), static_cast<size_t>(right) * 4, cut.At(left, y));
	}
	return cut;
}

// The picture at a smaller size without scaling: its edges, `side` wide, around the middle of the rest. For an icon
// button with room around its icon. Empty if a size is not between the two edges and that of the source.
inline auto CutAround(const Bitmap& source, int side, int width, int height) -> Bitmap {
	if (side < 0 || width < 2 * side || height < 2 * side || width > source.width || height > source.height) return {};
	const auto from = [side](int at, int size, int full) { return at < side ? at : at >= size - side ? full - (size - at) : (full - size) / 2 + at; };
	Bitmap     cut(width, height);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) std::copy_n(source.At(from(x, width, source.width), from(y, height, source.height)), 4, cut.At(x, y));
	}
	return cut;
}

// A sprite of `frames` of one width that are side by side. Empty for a bitmap with no pixels, one too wide for the
// header, or one that does not divide into the frames.
inline auto EncodeSprite(const Bitmap& bitmap, int frames = 1) -> std::vector<uint8_t> {
	if (bitmap.width <= 0 || bitmap.height <= 0 || frames <= 0 || bitmap.width % frames != 0 || bitmap.width / frames > 0xFFFF) return {};
	std::vector<uint8_t> file(SpriteHeaderSize);
	const auto put = [&](size_t at, uint32_t value, int bytes) {
		for (int i = 0; i < bytes; ++i) file[at + static_cast<size_t>(i)] = static_cast<uint8_t>(value >> (8 * i));
	};
	file[0] = 'S';
	file[1] = 'p';
	file[2] = 'A';
	file[3] = '1';
	put(4, 31, 2);
	put(6, static_cast<uint32_t>(bitmap.width / frames), 2);
	put(8, static_cast<uint32_t>(bitmap.width), 4);
	put(12, static_cast<uint32_t>(bitmap.height), 4);
	put(20, static_cast<uint32_t>(frames), 4);
	put(32, static_cast<uint32_t>(bitmap.pixels.size()), 4);
	put(36, 4, 4);
	file.insert(file.end(), bitmap.pixels.begin(), bitmap.pixels.end());
	return file;
}

}
