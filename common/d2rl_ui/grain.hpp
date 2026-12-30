// Fresh material from plain material of the game's art, for the builders of art (frame.cpp, tab_art.cpp): the grain in
// random pieces that fade into each other. Nothing is mirrored or repeated. No game or SDK dependencies.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace d2rl_ui::grain {

// Rows, columns and channels of floats.
struct Plane {
	int                width = 0, height = 0, channels = 0;
	std::vector<float> values;

	Plane() = default;
	Plane(int w, int h, int c) : width(w), height(h), channels(c), values(static_cast<size_t>(w) * static_cast<size_t>(h) * static_cast<size_t>(c)) {}

	auto At(int x, int y) -> float* { return values.data() + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * static_cast<size_t>(channels); }
	auto At(int x, int y) const -> const float* { return values.data() + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * static_cast<size_t>(channels); }
};

inline auto Crop(const Plane& source, int x, int y, int width, int height) -> Plane {
	Plane out(width, height, source.channels);
	for (int row = 0; row < height; ++row) std::copy_n(source.At(x, y + row), width * source.channels, out.At(0, row));
	return out;
}

// The same numbers on every compiler, which the standard distributions do not promise.
class Random {
public:
	explicit Random(uint64_t seed) : state_(seed) {}

	auto Unit() -> float { return static_cast<float>(Next() >> 40) * 0x1p-24f; } // [0, 1)
	auto Range(float low, float high) -> float { return low + (high - low) * Unit(); }
	auto Below(int count) -> int { return count <= 1 ? 0 : static_cast<int>(Next() % static_cast<uint64_t>(count)); } // draws nothing if there is no choice
	auto Next() -> uint64_t { // splitmix64
		uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
		z          = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
		z          = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
		return z ^ (z >> 31);
	}

private:
	uint64_t state_;
};

// The weights of a cross-fade between two strips of grain. Dividing by their length keeps the contrast of the grain.
inline auto Fade(float from, float to, int i, int overlap) -> float {
	const float part = static_cast<float>(i + 1) / static_cast<float>(overlap + 1);
	return (from * (1 - part) + to * part) / std::sqrt((1 - part) * (1 - part) + part * part);
}

// A strip of the given length and the height of the source, from random pieces of the source that fade into each other.
// The source holds differences around zero.
inline auto Quilt(const Plane& source, int length, int piece, Random& random) -> Plane {
	piece             = std::min(piece, source.width);
	const int overlap = piece / 4;
	Plane     out(length + piece, source.height, source.channels);
	for (int x = 0; x < length; x += piece - overlap) {
		const int start = static_cast<int>(random.Next() % static_cast<uint64_t>(source.width - piece + 1));
		for (int y = 0; y < source.height; ++y) {
			for (int i = 0; i < piece; ++i) {
				const float* from = source.At(start + i, y);
				float*       to   = out.At(x + i, y);
				for (int c = 0; c < source.channels; ++c) to[c] = x > 0 && i < overlap ? Fade(to[c], from[c], i, overlap) : from[c];
			}
		}
	}
	return Crop(out, 0, 0, length, source.height);
}

// An area of any size: rows of strips, each from random rows of the source, faded onto each other.
inline auto Cover(const Plane& source, int width, int height, int pieceWidth, int pieceHeight, Random& random) -> Plane {
	pieceHeight       = std::min(pieceHeight, source.height);
	const int overlap = pieceHeight / 4;
	Plane     out(width, height + pieceHeight, source.channels);
	for (int y = 0; y < height; y += pieceHeight - overlap) {
		const int   start = static_cast<int>(random.Next() % static_cast<uint64_t>(source.height - pieceHeight + 1));
		const Plane part  = Quilt(Crop(source, 0, start, source.width, pieceHeight), width, pieceWidth, random);
		for (int row = 0; row < pieceHeight; ++row) {
			for (int x = 0; x < width; ++x) {
				for (int c = 0; c < source.channels; ++c) out.At(x, y + row)[c] = y > 0 && row < overlap ? Fade(out.At(x, y + row)[c], part.At(x, row)[c], row, overlap) : part.At(x, row)[c];
			}
		}
	}
	return Crop(out, 0, 0, width, height);
}

}
