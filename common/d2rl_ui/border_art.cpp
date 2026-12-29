#include "border_art.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace d2rl_ui {

namespace {

// A part of a picture, right and bottom excluded.
struct Part {
	int left, top, right, bottom;
	auto Wide() const -> int { return right - left; }
	auto High() const -> int { return bottom - top; }
};

// Gold: the outer edges of the line.
constexpr Part Line { 150, 266, 1012, 1378 };
constexpr int  LineThick = 2;

// Stone: the lattice columns at the sides, and the rows between them above and below. The rim is inside of those.
constexpr int Lattice = 64, LatticeLeft = 71, LatticeRight = 1028, LatticeTop = 146, LatticeBottom = 1395;
constexpr int TopRows = 41, BottomRows = 48;
constexpr int Repeat = 52;                  // of the lattice, both ways
constexpr float Step10 = 519;               // and how far apart its repeats are in the picture, in tenths
constexpr int FromX = 300, FromY = 400;     // where its pattern begins
constexpr int Blend = 6;                    // over which one repeat fades into the next
constexpr Part Rim { 135, 187, 1027, 1395 }; // outer edges
constexpr BorderInsets RimSides { 15, 13, 15, 17 };
constexpr int EndShade = 6; // rows at the ends of a lattice column that fade into the frame around it

// Inlay: the recess of the left weapon slot.
constexpr Part Recess { 99, 223, 314, 633 };
constexpr int  Bevel = 9;
constexpr int  ShadeDepth = 40;
// Stone without shadow, in the weapon slots and the body armor slot.
constexpr Part Rough[] { { 132, 272, 284, 612 }, { 884, 272, 1036, 612 }, { 500, 452, 660, 692 } };
constexpr int  Patch = 96, Step = 64;

auto Copy(const Bitmap& from, int fromX, int fromY, Bitmap& to, int x, int y) -> void { std::memcpy(to.At(x, y), from.At(fromX, fromY), 4); }

// The place in [first, end) for `at` of `length`: the ends as they are, and the middle stretched.
auto Stretch(int at, int length, int first, int end) -> int {
	const int source = end - first, ends = std::min({ 32, length / 2, source / 2 });
	if (at < ends) return first + at;
	if (at >= length - ends) return end - (length - at);
	return first + ends + static_cast<int>((static_cast<int64_t>(at - ends) * (source - 2 * ends)) / std::max(1, length - 2 * ends));
}

auto Brightness(const uint8_t* p) -> float { return static_cast<float>(p[0] + p[1] + p[2]) / 3.0F; }

auto Median(std::vector<float>& values) -> float {
	std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2), values.end());
	return values[values.size() / 2];
}

// A number from 0 to range - 1 that is always the same for the same three.
auto Chance(uint32_t a, uint32_t b, uint32_t c, int range) -> int {
	uint32_t h = a * 0x9E3779B1U ^ b * 0x85EBCA77U ^ c * 0xC2B2AE3DU;
	h ^= h >> 15;
	h *= 0x2C1B3C6DU;
	h ^= h >> 13;
	return static_cast<int>(h % static_cast<uint32_t>(std::max(1, range)));
}

// The lattice along one of its runs. The carving repeats, but each repeat is taken from another place of the picture,
// with its own wear, and made as bright as the first. These are the repeats of one run, none twice in a row.
auto Repeats(int length, int lowest, int highest, uint32_t run) -> std::vector<int> {
	std::vector<int> chosen;
	const int        count = highest - lowest + 1;
	for (int n = 0; n * Repeat < length; ++n) {
		int k = lowest + Chance(static_cast<uint32_t>(n), run, 7, count);
		if (!chosen.empty() && k == chosen.back()) k = k == highest ? lowest : k + 1;
		chosen.push_back(k);
	}
	return chosen;
}

// How far repeat `k` is from the first.
auto Offset(int k) -> int { return static_cast<int>(std::lround(static_cast<float>(k) * Step10 / 10)); }

// Lays `length` pixels of the lattice, `width` across. `read(at, across)` is the picture along the lattice, from the start
// of the first repeat; `write(at, across)` is the border. The repeats from `lowest` to `highest` are inside the picture.
template <class Read, class Write>
void LayLattice(int length, int width, int lowest, int highest, uint32_t run, Read read, Write write) {
	const std::vector<int> chosen = Repeats(length, lowest, highest, run);
	const auto             light  = [&](int k) {
		float sum = 0;
		for (int at = 0; at < Repeat; ++at) {
			for (int across = 0; across < width; ++across) sum += Brightness(read(Offset(k) + at, across));
		}
		return sum / static_cast<float>(Repeat * width);
	};
	const float        first = light(0);
	std::vector<float> add;
	for (const int k : chosen) add.push_back(first - light(k));

	for (int at = 0; at < length; ++at) {
		const int    n = at / Repeat, phase = at % Repeat;
		const float  share = n > 0 && phase < Blend ? static_cast<float>(phase + 1) / (Blend + 1) : 1.0F;
		for (int across = 0; across < width; ++across) {
			const uint8_t* here = read(Offset(chosen[static_cast<size_t>(n)]) + phase, across);
			const uint8_t* last = share < 1 ? read(Offset(chosen[static_cast<size_t>(n - 1)]) + Repeat + phase, across) : here;
			uint8_t*       out  = write(at, across);
			for (int c = 0; c < 3; ++c) {
				const float now    = static_cast<float>(here[c]) + add[static_cast<size_t>(n)];
				const float before = share < 1 ? static_cast<float>(last[c]) + add[static_cast<size_t>(n - 1)] : now;
				out[c]             = static_cast<uint8_t>(std::clamp(before + (now - before) * share + 0.5F, 0.0F, 255.0F));
			}
			out[3] = here[3];
		}
	}
}

}

auto BorderArt::Load(BorderStyle style, const Bitmap& picture) -> bool {
	if (picture.width != Width || picture.height != Height) return false;
	picture_ = picture;
	file_    = FileOf(style);
	return true;
}

auto BorderArt::Build(BorderStyle style, int width, int height) const -> Bitmap {
	const BorderInsets in = InsetsOf(style);
	if (!Loaded() || std::strcmp(file_, FileOf(style)) != 0 || width > MaxSide || height > MaxSide || width < in.left + in.right + MinInside || height < in.top + in.bottom + MinInside) return {};
	switch (style) {
	case BorderStyle::Gold: return Gold(width, height);
	case BorderStyle::Stone: return Stone(width, height);
	default: return Inlay(width, height);
	}
}

auto BorderArt::Gold(int width, int height) const -> Bitmap {
	Bitmap     border(width, height);
	const auto along = [](int at, int length, int first, int end) { return first + at * (end - first - 1) / (length - 1); };
	for (int y = 0; y < height; ++y) {
		const int from = along(y, height, Line.top, Line.bottom);
		for (int i = 0; i < LineThick; ++i) {
			Copy(picture_, Line.left + i, from, border, i, y);
			Copy(picture_, Line.right - LineThick + i, from, border, width - LineThick + i, y);
		}
	}
	// After the sides, so that the corners belong to the top and bottom.
	for (int x = 0; x < width; ++x) {
		const int from = along(x, width, Line.left, Line.right);
		for (int i = 0; i < LineThick; ++i) {
			Copy(picture_, from, Line.top + i, border, x, i);
			Copy(picture_, from, Line.bottom - LineThick + i, border, x, height - LineThick + i);
		}
	}
	return border;
}

auto BorderArt::Stone(int width, int height) const -> Bitmap {
	Bitmap border(width, height);
	// The repeats that are inside the picture, with room for the next one to fade from.
	const auto lowest  = [](int from, int first) { return -((from - first) * 10 / static_cast<int>(Step10)); };
	const auto highest = [](int from, int end) { return ((end - from - Repeat - Blend - 2) * 10) / static_cast<int>(Step10); };

	// The two columns, down the whole height.
	for (const bool right : { false, true }) {
		const int fromX = right ? LatticeRight : LatticeLeft, toX = right ? width - Lattice : 0;
		LayLattice(height, Lattice, lowest(FromY, LatticeTop), highest(FromY, LatticeBottom), right ? 2U : 1U,
		         [&](int at, int across) { return picture_.At(fromX + across, FromY + at); },
		         [&](int at, int across) { return border.At(toX + across, at); });
	}
	for (int y = 0; y < height; ++y) {
		const int end = std::min(y, height - 1 - y);
		if (end >= EndShade) continue;
		for (int x = 0; x < Lattice; ++x) {
			for (uint8_t* p : { border.At(x, y), border.At(width - Lattice + x, y) }) {
				for (int c = 0; c < 3; ++c) p[c] = static_cast<uint8_t>(p[c] * (end + 1) / (EndShade + 1));
			}
		}
	}
	// The rows between them.
	for (const bool low : { false, true }) {
		const int fromY = low ? LatticeBottom : LatticeTop, toY = low ? height - BottomRows : 0;
		LayLattice(width - 2 * Lattice, low ? BottomRows : TopRows, lowest(FromX, LatticeLeft + Lattice), highest(FromX, LatticeRight), low ? 4U : 3U,
		         [&](int at, int across) { return picture_.At(FromX + at, fromY + across); },
		         [&](int at, int across) { return border.At(Lattice + at, toY + across); });
	}
	// The rim, between the lattice and the inside.
	const int left = Lattice, top = TopRows, wide = width - 2 * Lattice, high = height - TopRows - BottomRows;
	for (int y = 0; y < high; ++y) {
		const bool across = y < RimSides.top || y >= high - RimSides.bottom;
		for (int x = 0; x < wide; ++x) {
			if (!across && x >= RimSides.left && x < wide - RimSides.right) continue;
			Copy(picture_, Stretch(x, wide, Rim.left, Rim.right), Stretch(y, high, Rim.top, Rim.bottom), border, left + x, top + y);
		}
	}
	return border;
}

auto BorderArt::Inlay(int width, int height) const -> Bitmap {
	// How bright the stone is without shadow.
	std::vector<float> values;
	for (int y = Rough[0].top; y < Rough[0].bottom; ++y) {
		for (int x = Rough[0].left; x < Rough[0].right; ++x) values.push_back(Brightness(picture_.At(x, y)));
	}
	const float level = std::max(1.0F, Median(values));

	// The shadow of the recess at each distance from the inside of the top, left and right of the bevel.
	std::array<float, ShadeDepth> fromTop {}, fromLeft {}, fromRight {};
	const Part                    hole { Recess.left + Bevel, Recess.top + Bevel, Recess.right - Bevel, Recess.bottom - Bevel };
	for (int d = 0; d < ShadeDepth; ++d) {
		values.clear();
		for (int x = hole.left + 24; x < hole.right - 24; ++x) values.push_back(Brightness(picture_.At(x, hole.top + d)));
		fromTop[static_cast<size_t>(d)] = std::min(1.0F, Median(values) / level);
		for (auto* side : { &fromLeft, &fromRight }) {
			values.clear();
			const int x = side == &fromLeft ? hole.left + d : hole.right - 1 - d;
			for (int y = hole.top + 60; y < hole.bottom - 60; ++y) values.push_back(Brightness(picture_.At(x, y)));
			(*side)[static_cast<size_t>(d)] = std::min(1.0F, Median(values) / level);
		}
	}

	// The stone: pieces from random places that fade into each other. The differences from the mean are added so that
	// the contrast stays the same where pieces overlap.
	float mean[3] {};
	float count = 0;
	for (const Part& part : Rough) {
		for (int y = part.top; y < part.bottom; ++y) {
			for (int x = part.left; x < part.right; ++x) {
				for (int c = 0; c < 3; ++c) mean[c] += picture_.At(x, y)[c];
				count += 1.0F;
			}
		}
	}
	for (float& m : mean) m /= count;

	std::vector<float> sum(static_cast<size_t>(width) * static_cast<size_t>(height) * 3), weight(static_cast<size_t>(width) * static_cast<size_t>(height));
	for (int row = -1; row * Step < height; ++row) {
		for (int column = -1; column * Step < width; ++column) {
			const auto  seed  = [&](uint32_t what, int range) { return Chance(static_cast<uint32_t>(column + 1), static_cast<uint32_t>(row + 1), what, range); };
			const Part& part  = Rough[seed(1, static_cast<int>(std::size(Rough)))];
			const int   fromX = part.left + seed(2, part.Wide() - Patch), fromY = part.top + seed(3, part.High() - Patch);
			for (int j = 0; j < Patch; ++j) {
				const int y = row * Step + j;
				if (y < 0 || y >= height) continue;
				for (int i = 0; i < Patch; ++i) {
					const int x = column * Step + i;
					if (x < 0 || x >= width) continue;
					const float a = std::sin(3.14159265F * (static_cast<float>(i) + 0.5F) / Patch), b = std::sin(3.14159265F * (static_cast<float>(j) + 0.5F) / Patch);
					const float w = a * a * b * b + 1e-4F;
					const size_t   at = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
					const uint8_t* p  = picture_.At(fromX + i, fromY + j);
					for (int c = 0; c < 3; ++c) sum[at * 3 + static_cast<size_t>(c)] += w * (static_cast<float>(p[c]) - mean[c]);
					weight[at] += w * w;
				}
			}
		}
	}

	Bitmap     border(width, height);
	const auto shade = [](const std::array<float, ShadeDepth>& shadow, int d) { return d < 0 || d >= ShadeDepth ? 1.0F : shadow[static_cast<size_t>(d)]; };
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			uint8_t* out = border.At(x, y);
			if (x < Bevel || y < Bevel || x >= width - Bevel || y >= height - Bevel) {
				Copy(picture_, Stretch(x, width, Recess.left, Recess.right), Stretch(y, height, Recess.top, Recess.bottom), border, x, y);
				continue;
			}
			const size_t at     = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
			const float  shadow = shade(fromTop, y - Bevel) * shade(fromLeft, x - Bevel) * shade(fromRight, width - 1 - Bevel - x);
			const float  norm   = std::sqrt(std::max(weight[at], 1e-8F));
			for (int c = 0; c < 3; ++c) out[c] = static_cast<uint8_t>(std::clamp((mean[c] + sum[at * 3 + static_cast<size_t>(c)] / norm) * shadow + 0.5F, 0.0F, 255.0F));
			out[3] = 255;
		}
	}
	return border;
}

}
