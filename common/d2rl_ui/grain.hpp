// Fresh material from plain material of the game's art, for the builders of art (frame.cpp, tab_art.cpp,
// card_build.hpp, button_build.hpp): the grain in random pieces that fade into each other. Nothing is mirrored or
// repeated. No game or SDK dependencies.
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

private:
	auto Next() -> uint64_t { // splitmix64
		uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
		z          = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
		z          = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
		return z ^ (z >> 31);
	}
	uint64_t state_;
};

// An area of any size from random pieces of `source`, which holds differences around zero. The pieces fade into each
// other, and dividing by the length of their weights keeps the contrast of the grain. Pieces smaller than the source
// give more places to take them from. With `oneRow`, `height` is at most that of the pieces, and no second row of pieces
// is laid over the lower part of the first.
inline auto Quilt(const Plane& source, int width, int height, Random& random, int largestX = 96, int largestY = 64, bool oneRow = false) -> Plane {
	Plane out(width, height, source.channels);
	if (source.width <= 0 || source.height <= 0 || width <= 0 || height <= 0) return out;
	const int pieceX = std::min(source.width, largestX), pieceY = std::min(source.height, largestY);
	const int overX = pieceX / 4, overY = pieceY / 4;
	const int stepX = std::max(pieceX - overX, 1), stepY = std::max(pieceY - overY, 1);
	std::vector<float> squares(static_cast<size_t>(width) * static_cast<size_t>(height));
	const auto ramp = [](int i, int size, int over) { return std::min({ 1.0f, static_cast<float>(i + 1) / static_cast<float>(over + 1), static_cast<float>(size - i) / static_cast<float>(over + 1) }); };
	const int  rows = oneRow ? 1 : height; // a row of pieces starts above this
	for (int top = 0; top < rows; top += stepY) {
		for (int left = 0; left < width; left += stepX) {
			const int fromX = random.Below(source.width - pieceX + 1), fromY = random.Below(source.height - pieceY + 1);
			for (int j = 0; j < pieceY && top + j < height; ++j) {
				for (int i = 0; i < pieceX && left + i < width; ++i) {
					const float  weight = ramp(i, pieceX, overX) * ramp(j, pieceY, overY);
					const float* from   = source.At(fromX + i, fromY + j);
					for (int c = 0; c < source.channels; ++c) out.At(left + i, top + j)[c] += from[c] * weight;
					squares[static_cast<size_t>(top + j) * static_cast<size_t>(width) + static_cast<size_t>(left + i)] += weight * weight;
				}
			}
		}
	}
	for (size_t i = 0; i < squares.size(); ++i) {
		const float length = squares[i] > 0 ? std::sqrt(squares[i]) : 1.0f;
		for (int c = 0; c < source.channels; ++c) out.values[i * static_cast<size_t>(source.channels) + static_cast<size_t>(c)] /= length;
	}
	return out;
}

// A strip of the given length and the height of the source, in one row of pieces, so that each row of the strip has the
// grain of the same row of the source. For edges, whose rows differ.
inline auto Strip(const Plane& source, int length, int piece, Random& random) -> Plane {
	return Quilt(source, length, source.height, random, piece, source.height, true);
}

}
