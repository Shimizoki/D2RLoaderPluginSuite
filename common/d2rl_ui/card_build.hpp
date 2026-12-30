// Builds the game's row art at any size, in layers (design/list-card). No game or SDK dependencies.
//
//   surface  the stone and its edge, made new from the art: the light of each row, stretched to the height, and on it
//            the grain of the art in random pieces, so that it never repeats, with dents and grime from a seed
//   parts    laid over the surface: the gold bar with its gem, the ledge, the black box, the divider line, the icon
//
// Nothing is scaled, and nothing is mirrored or repeated: whatever a part needs beyond its kept ends is made new from
// the light of the art and its grain in random pieces.
#pragma once

#include <d2rl_ui/sprite.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace d2rl_ui::card {

struct Area {
	int x = 0, y = 0, width = 0, height = 0; // no width for none
};

// A gold bar down the left side, with a gem in the middle of its height.
struct Bar {
	int width = 0;              // 0 for none
	int cap   = 0;              // rows at the two ends that are kept
	int gemTop = 0, gemRows = 0;
};

struct Art {
	const char* key; // part of the name of a built sprite
	const char* name;
	const char* file;
	int         border; // the edge around the stone
	Area        stone;  // plain stone in the art, to make any amount of it
	Bar         bar {};
	Area        ledge {};                // a line across the stone: its rows, and where its middle is in the height
	Area        well {};                 // a black box on the left
	const char* lineFile = nullptr;      // the same art with a divider: what differs is the line
	Area        line {};                 // where it is in that art
	int         lineEnd  = 0;            // columns at each end of the line that are kept
	Area        icon {};
	int         edgeX = 0, edgeWidth = 0; // columns that the top and bottom edges are made from, if not those of the stone
};

struct Options {
	uint32_t seed      = 1;
	int      wellWidth = 0; // of the black box: 0 for a square one, below 0 for none
	int      title     = 0; // from the top to the middle of the ledge: 0 as in the art, below 0 for none
};

namespace arts {

#define D2RL_UI_ART "data/hd/global/ui/"
inline constexpr Bar  LootBar { 30, 18, 52, 22 };
inline constexpr Bar  WaypointBar { 30, 18, 53, 23 };
inline constexpr Area Well { 17, 18, 146, 150 };
inline constexpr Area WaypointStone { 200, 16, 640, 97 };
inline constexpr Area WaypointIcon { 36, 18, 108, 93 }; // part of the art of a waypoint row
inline constexpr Area LitIcon { 30, 10, 124, 109 };     // lit, it has a glow
// The lit waypoint row has a gold bottom line only in its left part. Its edges are made from there.
inline constexpr int  WaypointEdgeX = 80, WaypointEdgeWidth = 340;
inline constexpr Area ChronicleStone { 200, 14, 840, 160 };

inline constexpr Art LootFilter { "loot", "Loot Filter rule", D2RL_UI_ART "panel/loot_filter/slot_large_list.sprite", 12, { 200, 12, 1300, 102 }, LootBar };
inline constexpr Art ChronicleItem { "chronicle", "Chronicle item", D2RL_UI_ART "panel/chronicle/slot_list_item.sprite", 12, ChronicleStone, {}, {}, Well };
inline constexpr Art ChronicleDivider { "divider", "Chronicle item with divider", D2RL_UI_ART "panel/chronicle/slot_list_item.sprite", 12, ChronicleStone, {}, {}, Well,
	D2RL_UI_ART "panel/chronicle/slot_list_item_divider.sprite", { 170, 58, 882, 22 }, 32 };
inline constexpr Art Friends { "friends", "Friends list", D2RL_UI_ART "lobby/friendslist/friendlist_slots.sprite", 8, { 20, 8, 727, 88 } };
inline constexpr Art JoinGame { "slats", "Join Game", D2RL_UI_ART "lobby/joingame/joingame_slats.sprite", 8, { 14, 8, 569, 38 } };
inline constexpr Art Waypoint { "waypoint", "Waypoint", D2RL_UI_ART "panel/waypoints/waypoints_button.sprite", 14, WaypointStone, WaypointBar, {}, {}, nullptr, {}, 0, {}, WaypointEdgeX, WaypointEdgeWidth };
inline constexpr Art WaypointWithIcon { "waypointicon", "Waypoint with icon", D2RL_UI_ART "panel/waypoints/waypoints_button.sprite", 14, WaypointStone, WaypointBar, {}, {}, nullptr, {}, 0, WaypointIcon, WaypointEdgeX, WaypointEdgeWidth };
inline constexpr Art WaypointCurrent { "current", "Waypoint, current", D2RL_UI_ART "panel/waypoints/waypoints_button_active.sprite", 14, WaypointStone, WaypointBar, {}, {}, nullptr, {}, 0, LitIcon, WaypointEdgeX, WaypointEdgeWidth };
inline constexpr Art WaypointDisabled { "disabled", "Waypoint, disabled", D2RL_UI_ART "panel/waypoints/waypoints_button_disabled.sprite", 14, WaypointStone, WaypointBar, {}, {}, nullptr, {}, 0, {}, WaypointEdgeX, WaypointEdgeWidth };
inline constexpr Art CharacterTile { "character", "Character tile", D2RL_UI_ART "frontend/hd/final/frontend_charactertile.sprite", 12, { 16, 12, 580, 160 }, {}, { 0, 49, 1, 17 } };
#undef D2RL_UI_ART

inline constexpr const Art* All[] { &LootFilter, &ChronicleItem, &ChronicleDivider, &Friends, &JoinGame, &Waypoint, &WaypointWithIcon, &WaypointCurrent, &WaypointDisabled, &CharacterTile };

}

// Where frame `index` of a sheet starts. The game leaves a column or two between frames.
inline auto FrameAt(int sheet, int width, int frames, int index) -> int {
	return frames <= 1 ? 0 : (index * (sheet - width) + (frames - 1) / 2) / (frames - 1);
}

// The width of each frame, from the one that the sheet names. The sheet of the large front end button names 470, but its
// frames are 472 apart and fill it: cut at 470, the hovered one would sit two columns off.
inline auto FrameWidth(int sheet, int named, int frames) -> int { return frames > 1 && sheet % frames == 0 ? sheet / frames : named; }

inline auto Frame(const Bitmap& sheet, int width, int frames, int index) -> Bitmap {
	if (width <= 0 || width > sheet.width || index < 0 || index >= std::max(frames, 1)) return {};
	Bitmap    frame(width, sheet.height);
	const int from = FrameAt(sheet.width, width, frames, index);
	for (int y = 0; y < frame.height; ++y) std::copy_n(sheet.At(from, y), static_cast<size_t>(width) * 4, frame.At(0, y));
	return frame;
}

namespace detail {

using Color = std::array<float, 4>;

struct Plane {
	int                width = 0, height = 0;
	std::vector<Color> values;

	Plane() = default;
	Plane(int w, int h) : width(w), height(h), values(static_cast<size_t>(w) * static_cast<size_t>(h), Color {}) {}
	auto At(int x, int y) -> Color& { return values[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]; }
	auto At(int x, int y) const -> const Color& { return values[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]; }
};

// The same numbers on every compiler (splitmix64).
class Random {
public:
	explicit Random(uint64_t seed) : state_(seed) {}
	auto Next() -> uint64_t {
		uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
		z          = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
		z          = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
		return z ^ (z >> 31);
	}
	auto Unit() -> float { return static_cast<float>(Next() >> 40) * 0x1p-24f; } // [0, 1)
	auto Below(int count) -> int { return count <= 1 ? 0 : static_cast<int>(Next() % static_cast<uint64_t>(count)); }

private:
	uint64_t state_;
};

inline auto Pixel(const Bitmap& picture, int x, int y) -> Color {
	const uint8_t* p = picture.At(x, y);
	return { static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2]), static_cast<float>(p[3]) };
}

inline void Put(Bitmap& picture, int x, int y, const Color& color) {
	uint8_t* p = picture.At(x, y);
	for (int c = 0; c < 4; ++c) p[c] = static_cast<uint8_t>(std::clamp(color[static_cast<size_t>(c)] + 0.5f, 0.0f, 255.0f));
}

// Lays `color` over a pixel with this share.
inline void Mix(Bitmap& picture, int x, int y, const Color& color, float share) {
	if (x < 0 || y < 0 || x >= picture.width || y >= picture.height) return;
	Color under = Pixel(picture, x, y);
	for (size_t c = 0; c < 4; ++c) under[c] += (color[c] - under[c]) * share;
	Put(picture, x, y, under);
}

inline void Add(Bitmap& picture, int x, int y, const Color& difference, float share) {
	if (x < 0 || y < 0 || x >= picture.width || y >= picture.height) return;
	Color under = Pixel(picture, x, y);
	for (size_t c = 0; c < 3; ++c) under[c] += difference[c] * share;
	Put(picture, x, y, under);
}

inline auto MedianOf(std::vector<float>& values) -> float {
	if (values.empty()) return 0;
	const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
	std::nth_element(values.begin(), middle, values.end());
	return *middle;
}

// A plane of any size from random pieces of `source`, which holds differences around zero. The pieces fade into each
// other, and dividing by the length of their weights keeps the contrast of the grain. Pieces smaller than the source
// give more places to take them from.
inline auto Quilt(const Plane& source, int width, int height, Random& random, int largestX = 96, int largestY = 64) -> Plane {
	Plane out(width, height);
	if (source.width <= 0 || source.height <= 0 || width <= 0 || height <= 0) return out;
	const int pieceX = std::min(source.width, largestX), pieceY = std::min(source.height, largestY);
	const int overX = pieceX / 4, overY = pieceY / 4;
	const int stepX = std::max(pieceX - overX, 1), stepY = std::max(pieceY - overY, 1);
	std::vector<float> squares(static_cast<size_t>(width) * static_cast<size_t>(height));
	const auto ramp = [](int i, int size, int over) { return std::min({ 1.0f, static_cast<float>(i + 1) / static_cast<float>(over + 1), static_cast<float>(size - i) / static_cast<float>(over + 1) }); };
	for (int top = 0; top < height; top += stepY) {
		for (int left = 0; left < width; left += stepX) {
			const int  fromX = random.Below(source.width - pieceX + 1), fromY = random.Below(source.height - pieceY + 1);
			for (int j = 0; j < pieceY && top + j < height; ++j) {
				for (int i = 0; i < pieceX && left + i < width; ++i) {
					const float  weight = ramp(i, pieceX, overX) * ramp(j, pieceY, overY);
					const Color& grain  = source.At(fromX + i, fromY + j);
					for (size_t c = 0; c < 4; ++c) out.At(left + i, top + j)[c] += grain[c] * weight;
					squares[static_cast<size_t>(top + j) * static_cast<size_t>(width) + static_cast<size_t>(left + i)] += weight * weight;
				}
			}
		}
	}
	for (size_t i = 0; i < out.values.size(); ++i) {
		const float length = squares[i] > 0 ? std::sqrt(squares[i]) : 1.0f;
		for (float& value : out.values[i]) value /= length;
	}
	return out;
}

// The light of the stone by row: the median of each row, without the rows of the ledge.
inline auto Shade(const Bitmap& frame, const Art& art) -> std::vector<Color> {
	std::vector<Color> shade(static_cast<size_t>(frame.height));
	std::vector<int>   known;
	std::vector<float> row;
	for (int y = art.stone.y; y < art.stone.y + art.stone.height; ++y) {
		if (art.ledge.width > 0 && y >= art.ledge.y && y < art.ledge.y + art.ledge.height) continue;
		for (size_t c = 0; c < 4; ++c) {
			row.clear();
			for (int x = art.stone.x; x < art.stone.x + art.stone.width; ++x) row.push_back(Pixel(frame, x, y)[c]);
			shade[static_cast<size_t>(y)][c] = MedianOf(row);
		}
		known.push_back(y);
	}
	for (int y = 0; y < frame.height; ++y) {
		const auto after = std::lower_bound(known.begin(), known.end(), y);
		if (after != known.end() && *after == y) continue;
		const int   high = after == known.end() ? known.back() : *after;
		const int   low  = after == known.begin() ? high : *(after - 1);
		const float part = high == low ? 0.0f : static_cast<float>(y - low) / static_cast<float>(high - low);
		for (size_t c = 0; c < 4; ++c) shade[static_cast<size_t>(y)][c] = shade[static_cast<size_t>(low)][c] * (1 - part) + shade[static_cast<size_t>(high)][c] * part;
	}
	return shade;
}

// Where the middle of the ledge goes: the same distance from the top at every height, so that what is above it keeps
// its size. 0 for none, also in a row that is too low for it.
inline auto LedgeAt(const Art& art, int height, int title) -> int {
	if (art.ledge.width <= 0 || title < 0) return 0;
	const int half = art.ledge.height / 2;
	const int at   = std::max(title > 0 ? title : art.ledge.y + half, art.border + half);
	return at + half + art.border + 4 <= height ? at : 0;
}

// The light of each row of the built picture: that of the art, stretched between its edges and the ledge. Without the
// ledge it is that of the part below it.
inline auto ShadeFor(const std::vector<Color>& shade, const Art& art, int height, int title) -> std::vector<Color> {
	const int source = static_cast<int>(shade.size());
	std::vector<std::pair<int, int>> anchors { { 0, 0 } };
	if (height > 2 * art.border + 8) {
		anchors.push_back({ art.border, art.border });
		if (const int at = LedgeAt(art, height, title); at > 0) {
			anchors.push_back({ at, art.ledge.y + art.ledge.height / 2 });
		} else if (art.ledge.width > 0) {
			anchors.push_back({ art.border + 1, art.ledge.y + art.ledge.height });
		}
		anchors.push_back({ height - art.border, source - art.border });
	}
	anchors.push_back({ height, source });
	std::vector<Color> out(static_cast<size_t>(height));
	size_t             next = 1;
	for (int y = 0; y < height; ++y) {
		while (next + 1 < anchors.size() && y >= anchors[next].first) ++next;
		const auto [fromOut, fromIn] = anchors[next - 1];
		const auto [toOut, toIn]     = anchors[next];
		const float at   = static_cast<float>(fromIn) + static_cast<float>(y - fromOut) * static_cast<float>(toIn - fromIn) / static_cast<float>(std::max(toOut - fromOut, 1));
		const int   low  = std::clamp(static_cast<int>(at), 0, source - 1);
		const int   high = std::min(low + 1, source - 1);
		const float part = at - static_cast<float>(low);
		for (size_t c = 0; c < 4; ++c) out[static_cast<size_t>(y)][c] = shade[static_cast<size_t>(low)][c] * (1 - part) + shade[static_cast<size_t>(high)][c] * part;
	}
	return out;
}

// The grain of the stone: what is left of it without the light of its row and without slow changes along the row.
inline auto Grain(const Bitmap& frame, const Art& art, const std::vector<Color>& shade) -> Plane {
	std::vector<int> rows;
	for (int y = art.stone.y; y < art.stone.y + art.stone.height; ++y) {
		if (art.ledge.width <= 0 || y < art.ledge.y || y >= art.ledge.y + art.ledge.height) rows.push_back(y);
	}
	Plane grain(art.stone.width, static_cast<int>(rows.size()));
	for (int j = 0; j < grain.height; ++j) {
		const int y = rows[static_cast<size_t>(j)];
		std::vector<Color> sums(static_cast<size_t>(grain.width) + 1, Color {});
		for (int i = 0; i < grain.width; ++i) {
			const Color pixel = Pixel(frame, art.stone.x + i, y);
			for (size_t c = 0; c < 3; ++c) {
				grain.At(i, j)[c]                    = pixel[c] - shade[static_cast<size_t>(y)][c];
				sums[static_cast<size_t>(i) + 1][c] = sums[static_cast<size_t>(i)][c] + grain.At(i, j)[c];
			}
		}
		for (int i = 0; i < grain.width; ++i) {
			const int low = std::max(i - 60, 0), high = std::min(i + 61, grain.width);
			for (size_t c = 0; c < 3; ++c) grain.At(i, j)[c] -= (sums[static_cast<size_t>(high)][c] - sums[static_cast<size_t>(low)][c]) / static_cast<float>(high - low);
		}
	}
	return grain;
}

struct Dent {
	int                                      width = 0, height = 0;
	std::vector<std::pair<std::pair<int, int>, Color>> pixels;
};

// The marks of the stone: small connected places that differ much from their row.
inline auto Dents(const Plane& grain) -> std::vector<Dent> {
	const auto light  = [&](int x, int y) { const Color& c = grain.At(x, y); return (c[0] + c[1] + c[2]) / 3; };
	double     square = 0;
	for (int y = 0; y < grain.height; ++y) {
		for (int x = 0; x < grain.width; ++x) square += light(x, y) * light(x, y);
	}
	const float limit = 2.5f * static_cast<float>(std::sqrt(square / std::max<size_t>(grain.values.size(), 1))) + 1;
	std::vector<uint8_t> seen(grain.values.size());
	std::vector<Dent>    dents;
	std::vector<std::pair<int, int>> todo, region;
	for (int sy = 0; sy < grain.height; ++sy) {
		for (int sx = 0; sx < grain.width; ++sx) {
			const auto index = [&](int x, int y) { return static_cast<size_t>(y) * static_cast<size_t>(grain.width) + static_cast<size_t>(x); };
			if (seen[index(sx, sy)] || std::abs(light(sx, sy)) < limit) continue;
			seen[index(sx, sy)] = 1;
			todo.assign(1, { sx, sy });
			region.clear();
			while (!todo.empty()) {
				const auto [x, y] = todo.back();
				todo.pop_back();
				region.push_back({ x, y });
				for (const auto& [nx, ny] : { std::pair { x - 1, y }, std::pair { x + 1, y }, std::pair { x, y - 1 }, std::pair { x, y + 1 } }) {
					if (nx < 0 || ny < 0 || nx >= grain.width || ny >= grain.height || seen[index(nx, ny)] || std::abs(light(nx, ny)) < limit) continue;
					seen[index(nx, ny)] = 1;
					todo.push_back({ nx, ny });
				}
			}
			int left = grain.width, top = grain.height, right = 0, bottom = 0;
			for (const auto& [x, y] : region) {
				left = std::min(left, x), top = std::min(top, y), right = std::max(right, x), bottom = std::max(bottom, y);
			}
			if (region.size() < 6 || right - left >= 40 || bottom - top >= 24) continue;
			Dent dent { right - left + 1, bottom - top + 1, {} };
			for (const auto& [x, y] : region) dent.pixels.push_back({ { x - left, y - top }, grain.At(x, y) });
			dents.push_back(std::move(dent));
		}
	}
	return dents;
}

// Smooth random values from -1 to 1, one step every `cell` pixels.
inline auto Noise(int width, int height, int cell, Random& random) -> std::vector<float> {
	const int columns = width / cell + 2, rows = height / cell + 2;
	std::vector<float> grid(static_cast<size_t>(columns) * static_cast<size_t>(rows));
	for (float& value : grid) value = random.Unit() * 2 - 1;
	const auto at = [&](int x, int y) { return grid[static_cast<size_t>(y) * static_cast<size_t>(columns) + static_cast<size_t>(x)]; };
	std::vector<float> noise;
	noise.reserve(static_cast<size_t>(width) * static_cast<size_t>(height));
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			const int   left = x / cell, top = y / cell;
			float       u = static_cast<float>(x % cell) / static_cast<float>(cell), v = static_cast<float>(y % cell) / static_cast<float>(cell);
			u = u * u * (3 - 2 * u), v = v * v * (3 - 2 * v);
			noise.push_back((at(left, top) * (1 - u) + at(left + 1, top) * u) * (1 - v) + (at(left, top + 1) * (1 - u) + at(left + 1, top + 1) * u) * v);
		}
	}
	return noise;
}

// The stone with dents and grime, over the whole picture.
inline void Stone(Bitmap& out, const Plane& grain, const std::vector<Color>& light, Random& random) {
	const Plane              made  = Quilt(grain, out.width, out.height, random);
	const std::vector<float> large = Noise(out.width, out.height, 110, random), small = Noise(out.width, out.height, 37, random);
	for (int y = 0; y < out.height; ++y) {
		for (int x = 0; x < out.width; ++x) {
			const size_t i     = static_cast<size_t>(y) * static_cast<size_t>(out.width) + static_cast<size_t>(x);
			const float  grime = 1 + 0.07f * large[i] + 0.04f * small[i];
			Color        color = light[static_cast<size_t>(y)];
			for (size_t c = 0; c < 3; ++c) color[c] = color[c] * grime + made.At(x, y)[c];
			color[3] = 255;
			Put(out, x, y, color);
		}
	}
	const std::vector<Dent> dents = Dents(grain);
	if (dents.empty()) return;
	const int count = out.width * out.height / 5000;
	for (int n = 0; n < count; ++n) {
		const Dent& dent     = dents[static_cast<size_t>(random.Below(static_cast<int>(dents.size())))];
		const float strength = 0.4f + 0.7f * random.Unit();
		const int   left = random.Below(out.width), top = random.Below(out.height);
		for (const auto& [at, difference] : dent.pixels) Add(out, left + at.first, top + at.second, difference, strength);
	}
}

// The edge at the top or the bottom: its cross-section, the median along the art, and on it its own grain.
inline void EdgeAlong(Bitmap& out, const Bitmap& frame, const Art& art, bool bottom, Random& random) {
	const int rows = std::min(art.border, out.height / 2);
	const int from = art.edgeWidth > 0 ? art.edgeX : art.stone.x;
	Plane     grain(art.edgeWidth > 0 ? art.edgeWidth : art.stone.width, rows);
	std::vector<Color> profile(static_cast<size_t>(rows));
	std::vector<float> values;
	for (int j = 0; j < rows; ++j) {
		const int y = bottom ? frame.height - rows + j : j;
		for (size_t c = 0; c < 4; ++c) {
			values.clear();
			for (int i = 0; i < grain.width; ++i) values.push_back(Pixel(frame, from + i, y)[c]);
			profile[static_cast<size_t>(j)][c] = MedianOf(values);
			for (int i = 0; i < grain.width; ++i) grain.At(i, j)[c] = Pixel(frame, from + i, y)[c] - profile[static_cast<size_t>(j)][c];
		}
	}
	const Plane made = Quilt(grain, out.width, rows, random);
	for (int j = 0; j < rows; ++j) {
		for (int x = 0; x < out.width; ++x) {
			Color color = profile[static_cast<size_t>(j)];
			for (size_t c = 0; c < 4; ++c) color[c] += made.At(x, j)[c];
			Put(out, x, bottom ? out.height - rows + j : j, color);
		}
	}
}

// The edge at a side. Its light goes with that of the stone beside it.
inline void EdgeDown(Bitmap& out, const Bitmap& frame, const Art& art, const std::vector<Color>& shade, const std::vector<Color>& light, bool right, Random& random) {
	const int columns = std::min(art.border, out.width / 2);
	const int first   = art.stone.y, count = art.stone.height;
	Plane     grain(columns, count);
	std::vector<Color> profile(static_cast<size_t>(columns));
	std::vector<float> values;
	for (int i = 0; i < columns; ++i) {
		const int x = right ? frame.width - columns + i : i;
		for (size_t c = 0; c < 4; ++c) {
			const auto difference = [&](int j) { return Pixel(frame, x, first + j)[c] - (c < 3 ? shade[static_cast<size_t>(first + j)][c] : 0.0f); };
			values.clear();
			for (int j = 0; j < count; ++j) values.push_back(difference(j));
			profile[static_cast<size_t>(i)][c] = MedianOf(values);
			for (int j = 0; j < count; ++j) grain.At(i, j)[c] = difference(j) - profile[static_cast<size_t>(i)][c];
		}
	}
	const Plane made = Quilt(grain, columns, out.height, random, 96, 24);
	const int   keep = std::min(art.border, out.height / 2);
	for (int y = keep; y < out.height - keep; ++y) {
		for (int i = 0; i < columns; ++i) {
			Color color = profile[static_cast<size_t>(i)];
			for (size_t c = 0; c < 4; ++c) color[c] += made.At(i, y)[c] + (c < 3 ? light[static_cast<size_t>(y)][c] : 0.0f);
			Put(out, right ? out.width - columns + i : i, y, color);
		}
	}
}

// The four corners of the art, fading into the made edges.
inline void Corners(Bitmap& out, const Bitmap& frame, const Art& art) {
	const int size = std::min({ art.border * 2, out.width / 2, out.height / 2 });
	const auto fade = [&](int i) { return std::min(static_cast<float>(size - i) / static_cast<float>(size / 2 + 1), 1.0f); };
	for (int j = 0; j < size; ++j) {
		for (int i = 0; i < size; ++i) {
			// Only the corner of the edge: further in is stone, which is already made.
			if (i >= art.border && j >= art.border) continue;
			const float share = fade(i) * fade(j);
			Mix(out, i, j, Pixel(frame, i, j), share);
			Mix(out, out.width - 1 - i, j, Pixel(frame, frame.width - 1 - i, j), share);
			Mix(out, i, out.height - 1 - j, Pixel(frame, i, frame.height - 1 - j), share);
			Mix(out, out.width - 1 - i, out.height - 1 - j, Pixel(frame, frame.width - 1 - i, frame.height - 1 - j), share);
		}
	}
}

}

// ---- the parts, each laid over a surface that is already there

// The bar at any height: its two ends from the art, new bar between them, and the gem on top in the middle.
inline void AddBar(Bitmap& out, const Bitmap& frame, const Bar& bar, uint32_t seed) {
	if (bar.width <= 0 || bar.width > out.width) return;
	constexpr int Fade = 8, Join = 4; // columns at its right side over which it goes into the stone, rows from an end into the new bar
	const auto share = [&](int x) { return std::min(static_cast<float>(bar.width - x) / static_cast<float>(Fade + 1), 1.0f); };
	std::vector<int> plain; // rows of the art that have neither an end nor the gem
	for (int y = bar.cap; y < frame.height - bar.cap; ++y) {
		if (y < bar.gemTop || y >= bar.gemTop + bar.gemRows) plain.push_back(y);
	}
	if (plain.empty()) return;
	std::vector<detail::Color> profile(static_cast<size_t>(bar.width));
	std::vector<float>         values;
	const auto                 medians = [&] {
		for (int x = 0; x < bar.width; ++x) {
			for (size_t c = 0; c < 4; ++c) {
				values.clear();
				for (const int y : plain) values.push_back(detail::Pixel(frame, x, y)[c]);
				profile[static_cast<size_t>(x)][c] = detail::MedianOf(values);
			}
		}
	};
	medians();
	// Rows with a bend or a line of the ornament would come back as bands: only those like the median are used.
	std::vector<float> differences;
	for (const int y : plain) {
		float sum = 0;
		for (int x = 0; x < bar.width; ++x) {
			for (size_t c = 0; c < 3; ++c) sum += std::abs(detail::Pixel(frame, x, y)[c] - profile[static_cast<size_t>(x)][c]);
		}
		differences.push_back(sum);
	}
	std::vector<float> sorted = differences;
	const float        limit  = 1.5f * detail::MedianOf(sorted);
	std::vector<int>   even;
	for (size_t i = 0; i < plain.size(); ++i) {
		if (differences[i] <= limit) even.push_back(plain[i]);
	}
	if (!even.empty()) plain = std::move(even);
	medians();
	// The grain without slow changes of light along the bar, which the pieces would turn into bands.
	detail::Plane grain(bar.width, static_cast<int>(plain.size()));
	for (int x = 0; x < bar.width; ++x) {
		for (int j = 0; j < grain.height; ++j) {
			const int low = std::max(j - 4, 0), high = std::min(j + 5, grain.height);
			for (size_t c = 0; c < 4; ++c) {
				float around = 0;
				for (int k = low; k < high; ++k) around += detail::Pixel(frame, x, plain[static_cast<size_t>(k)])[c];
				grain.At(x, j)[c] = detail::Pixel(frame, x, plain[static_cast<size_t>(j)])[c] - around / static_cast<float>(high - low);
			}
		}
	}
	detail::Random      random(seed ^ 0xBA2ULL);
	const detail::Plane made = detail::Quilt(grain, bar.width, out.height, random, bar.width, 24);
	const int           top = std::min(bar.cap, out.height / 2), bottom = std::min(bar.cap, (out.height + 1) / 2);
	for (int y = 0; y < out.height; ++y) {
		const bool  upper = y < top, lower = out.height - y <= bottom;
		const int   into = std::min(y - top, out.height - bottom - 1 - y); // rows past the nearer end
		const float join = std::min(static_cast<float>(into + 1) / static_cast<float>(Join + 1), 1.0f);
		for (int x = 0; x < bar.width; ++x) {
			if (upper || lower) {
				detail::Mix(out, x, y, detail::Pixel(frame, x, upper ? y : frame.height - (out.height - y)), share(x));
				continue;
			}
			detail::Color color = profile[static_cast<size_t>(x)];
			for (size_t c = 0; c < 4; ++c) color[c] += made.At(x, y)[c];
			if (join < 1) { // next to an end: from the row of the art that follows it
				const int           next = y - top <= out.height - bottom - 1 - y ? bar.cap + into : frame.height - bar.cap - 1 - into;
				const detail::Color kept = detail::Pixel(frame, x, next);
				for (size_t c = 0; c < 4; ++c) color[c] = kept[c] + (color[c] - kept[c]) * join;
			}
			detail::Mix(out, x, y, color, share(x));
		}
	}
	if (bar.gemRows > out.height) return;
	const int gem = (out.height - bar.gemRows) / 2;
	for (int j = 0; j < bar.gemRows; ++j) {
		const float ends = std::min({ 1.0f, static_cast<float>(j + 1) / 4, static_cast<float>(bar.gemRows - j) / 4 });
		for (int x = 0; x < bar.width; ++x) detail::Mix(out, x, gem + j, detail::Pixel(frame, x, bar.gemTop + j), share(x) * ends);
	}
}

// Where the black box goes in a picture of this height.
inline auto WellBox(const Art& art, int height, int wellWidth) -> Area {
	if (art.well.width <= 0 || wellWidth < 0) return {};
	const int margin = std::min(art.well.y, height / 10);
	const int side   = height - 2 * margin;
	return { art.well.x, margin, wellWidth > 0 ? wellWidth : side, side };
}

// The black box at any size. Its light goes by the distance from its nearest side, as the art has it there (the rim and
// the shadow inside it), and on that is its own grain.
inline void AddWell(Bitmap& out, const Bitmap& frame, const Area& source, const Area& box, uint32_t seed) {
	constexpr int Rim = 16; // how far in from a side the light changes
	const int     inX = source.width - 2 * Rim, inY = source.height - 2 * Rim;
	if (inX <= 0 || inY <= 0 || box.width <= 0 || box.height <= 0 || box.x + box.width > out.width || box.y + box.height > out.height) return;
	detail::Random             random(seed ^ 0xB0CULL);
	std::vector<float>         values;
	detail::Color              middle {};
	detail::Plane              inside(inX, inY);
	for (size_t c = 0; c < 4; ++c) {
		values.clear();
		for (int y = 0; y < inY; ++y) {
			for (int x = 0; x < inX; ++x) values.push_back(detail::Pixel(frame, source.x + Rim + x, source.y + Rim + y)[c]);
		}
		middle[c] = detail::MedianOf(values);
		for (int y = 0; y < inY; ++y) {
			for (int x = 0; x < inX; ++x) inside.At(x, y)[c] = detail::Pixel(frame, source.x + Rim + x, source.y + Rim + y)[c] - middle[c];
		}
	}
	const detail::Plane fill = detail::Quilt(inside, box.width, box.height, random, 32, 32);

	// The four sides: the pixel of the art `along` a side and `in` from it.
	const auto at = [&](int side, int along, int in) {
		const int x = side < 2 ? source.x + Rim + along : side == 2 ? source.x + in : source.x + source.width - 1 - in;
		const int y = side >= 2 ? source.y + Rim + along : side == 0 ? source.y + in : source.y + source.height - 1 - in;
		return detail::Pixel(frame, x, y);
	};
	std::vector<detail::Color> profile[4];
	detail::Plane              made[4];
	for (int side = 0; side < 4; ++side) {
		const int     length = side < 2 ? inX : inY;
		detail::Plane grain(length, Rim);
		profile[side].resize(Rim);
		for (int in = 0; in < Rim; ++in) {
			for (size_t c = 0; c < 4; ++c) {
				values.clear();
				for (int i = 0; i < length; ++i) values.push_back(at(side, i, in)[c]);
				profile[side][static_cast<size_t>(in)][c] = detail::MedianOf(values);
				for (int i = 0; i < length; ++i) grain.At(i, in)[c] = at(side, i, in)[c] - profile[side][static_cast<size_t>(in)][c];
			}
		}
		made[side] = detail::Quilt(grain, side < 2 ? box.width : box.height, Rim, random, 32, Rim);
	}
	for (int y = 0; y < box.height; ++y) {
		for (int x = 0; x < box.width; ++x) {
			const int     distance[4] { y, box.height - 1 - y, x, box.width - 1 - x };
			const int     side = static_cast<int>(std::min_element(distance, distance + 4) - distance);
			const int     in   = distance[side];
			detail::Color color = middle;
			for (size_t c = 0; c < 4; ++c) color[c] += fill.At(x, y)[c];
			if (in < Rim) { // the deepest rows of the side go over into the fill
				const float           share = std::min(static_cast<float>(Rim - in) / 9, 1.0f);
				const detail::Color&  grain = made[side].At(side < 2 ? x : y, in);
				for (size_t c = 0; c < 4; ++c) color[c] += (profile[side][static_cast<size_t>(in)][c] + grain[c] - color[c]) * share;
			}
			detail::Put(out, box.x + x, box.y + y, color);
		}
	}
}

// The divider: what differs between the art with it and without, from `left` to the right side. Its two ends are those
// of the art, and between them it is made new.
inline void AddLine(Bitmap& out, const Bitmap& frame, const Bitmap& lined, const Art& art, int left, uint32_t seed) {
	const Area& line   = art.line;
	const int   right  = out.width - (frame.width - line.x - line.width);
	const int   length = right - left, end = art.lineEnd, middle = line.width - 2 * end;
	if (lined.width != frame.width || lined.height != frame.height || length < 2 * end || middle <= 0) return;
	const auto difference = [&](int x, int j) {
		detail::Color value = detail::Pixel(lined, x, line.y + j);
		const detail::Color bare = detail::Pixel(frame, x, line.y + j);
		for (size_t c = 0; c < 3; ++c) value[c] -= bare[c];
		return value;
	};
	detail::Plane              grain(middle, line.height);
	std::vector<detail::Color> profile(static_cast<size_t>(line.height));
	std::vector<float>         values;
	for (int j = 0; j < line.height; ++j) {
		for (size_t c = 0; c < 3; ++c) {
			values.clear();
			for (int i = 0; i < middle; ++i) values.push_back(difference(line.x + end + i, j)[c]);
			profile[static_cast<size_t>(j)][c] = detail::MedianOf(values);
			for (int i = 0; i < middle; ++i) grain.At(i, j)[c] = difference(line.x + end + i, j)[c] - profile[static_cast<size_t>(j)][c];
		}
	}
	detail::Random      random(seed ^ 0x11E5ULL);
	const detail::Plane made = detail::Quilt(grain, length, line.height, random);
	const int           top  = (out.height * (line.y + line.height / 2) + frame.height / 2) / frame.height - line.height / 2;
	for (int j = 0; j < line.height; ++j) {
		for (int i = 0; i < length; ++i) {
			detail::Color value = profile[static_cast<size_t>(j)];
			for (size_t c = 0; c < 3; ++c) value[c] += made.At(i, j)[c];
			const int fromEnd = std::min(i, length - 1 - i);
			if (end > 0 && fromEnd < end) { // the end of the art, going over into the new line
				const detail::Color kept  = difference(i < end ? line.x + i : line.x + line.width - (length - i), j);
				const float         share = std::min(static_cast<float>(end - fromEnd) / static_cast<float>(end / 2 + 1), 1.0f);
				for (size_t c = 0; c < 3; ++c) value[c] += (kept[c] - value[c]) * share;
			}
			detail::Add(out, left + i, top + j, value, 1);
		}
	}
}

inline void AddLedge(Bitmap& out, const Bitmap& frame, const Art& art, const std::vector<detail::Color>& shade, int title, uint32_t seed) {
	const Area& ledge  = art.ledge;
	const int   middle = detail::LedgeAt(art, out.height, title);
	if (middle <= 0 || out.width <= 2 * art.border) return;
	detail::Plane marks(art.stone.width, ledge.height);
	for (int j = 0; j < ledge.height; ++j) {
		for (int i = 0; i < marks.width; ++i) {
			const detail::Color pixel = detail::Pixel(frame, art.stone.x + i, ledge.y + j);
			for (size_t c = 0; c < 3; ++c) marks.At(i, j)[c] = pixel[c] - shade[static_cast<size_t>(ledge.y + j)][c];
		}
	}
	detail::Random      random(seed ^ 0x1ED6EULL);
	const int           from = art.border - 4, length = out.width - 2 * from;
	const detail::Plane made = detail::Quilt(marks, length, ledge.height, random);
	const int           top  = middle - ledge.height / 2;
	for (int j = 0; j < ledge.height; ++j) {
		for (int i = 0; i < length; ++i) detail::Add(out, from + i, top + j, made.At(i, j), std::min({ 1.0f, static_cast<float>(i + 1) / 4, static_cast<float>(length - i) / 4 }));
	}
}

inline void AddIcon(Bitmap& out, const Bitmap& frame, const Area& icon) {
	if (icon.width <= 0 || icon.height > out.height || icon.x + icon.width > out.width) return;
	constexpr float Feather = 14;
	const int       top     = (out.height - icon.height) / 2;
	for (int j = 0; j < icon.height; ++j) {
		for (int i = 0; i < icon.width; ++i) {
			const float share = std::min(static_cast<float>(i + 1) / Feather, 1.0f) * std::min(static_cast<float>(icon.width - i) / Feather, 1.0f)
			    * std::min(static_cast<float>(j + 1) / Feather, 1.0f) * std::min(static_cast<float>(icon.height - j) / Feather, 1.0f);
			detail::Mix(out, icon.x + i, top + j, detail::Pixel(frame, icon.x + i, icon.y + j), share);
		}
	}
}

// The stone and its edge, without parts. Empty if the frame is too small for the art, or a size is not positive.
inline auto Surface(const Bitmap& frame, const Art& art, int width, int height, uint32_t seed, int title = 0) -> Bitmap {
	const Area& stone = art.stone;
	if (width <= 0 || height <= 0 || stone.width <= 0 || stone.height <= 0 || stone.x < 0 || stone.y < 0 || stone.x + stone.width > frame.width || stone.y + stone.height > frame.height
	    || art.border * 2 > std::min(frame.width, frame.height)) {
		return {};
	}
	const auto shade = detail::Shade(frame, art);
	const auto light = detail::ShadeFor(shade, art, height, title);
	detail::Random random(seed);
	Bitmap         out(width, height);
	detail::Stone(out, detail::Grain(frame, art, shade), light, random);
	detail::EdgeAlong(out, frame, art, false, random);
	detail::EdgeAlong(out, frame, art, true, random);
	detail::EdgeDown(out, frame, art, shade, light, false, random);
	detail::EdgeDown(out, frame, art, shade, light, true, random);
	detail::Corners(out, frame, art);
	return out;
}

// The surface of an art with its parts. `lined` is the frame of art.lineFile, or null.
inline auto Build(const Bitmap& frame, const Art& art, int width, int height, const Options& options = {}, const Bitmap* lined = nullptr) -> Bitmap {
	Bitmap out = Surface(frame, art, width, height, options.seed, options.title);
	if (out.width == 0) return out;
	if (art.ledge.width > 0) AddLedge(out, frame, art, detail::Shade(frame, art), options.title, options.seed);
	AddBar(out, frame, art.bar, options.seed);
	AddIcon(out, frame, art.icon);
	const Area box = WellBox(art, height, options.wellWidth);
	if (box.width > 0) AddWell(out, frame, art.well, box, options.seed);
	if (lined != nullptr && art.line.width > 0) AddLine(out, frame, *lined, art, box.width > 0 ? box.x + box.width + 10 : art.border + 8, options.seed);
	return out;
}

}
