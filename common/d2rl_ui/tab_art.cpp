#include "tab_art.hpp"
#include "grain.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

namespace d2rl_ui {

namespace {

constexpr int PictureWidth = 349, PictureHeight = 82;
constexpr int Corner = 8; // the gold border and its corners

// A frame of the picture: where its tab is, and its plain columns on both sides of the marker, from the left of the
// picture. Its borders are made new from those.
struct Span {
	int first, end;
};
struct Source {
	int                 left, right;
	std::array<Span, 2> stone; // the second may be empty
};
constexpr Source Frames[] { { 0, 174, { { { 8, 68 }, { 102, 146 } } } }, { 175, 347, { { { 183, 339 }, {} } } } };
constexpr int    Piece = 40; // columns and rows of one piece of grain

// The stone between the borders is made new from these, for both frames. The active frame has a gouge right of the
// marker, which would show again and again, so nothing is taken from there.
struct Plain {
	int  frame;
	Span columns;
};
constexpr Plain Stone[] { { 0, { 8, 68 } }, { 1, { 183, 339 } } };

// Rows of the picture. Those from BottomStart are the lower border and its shadow.
constexpr int StoneStart = Corner, BottomStart = 58, SourceHeight = TabArt::Height + TabArt::Shadow;

// The marker covers these columns of the active frame. The soft light across a tab is its average over this many
// columns to each side; what differs from that is the grain of the stone.
constexpr int MarkerFirst = 68, MarkerEnd = 102, Soft = 10, SoftRows = 3;

// The average color around a column of a frame, from inside its borders. Between the borders it is also taken over a
// few rows to each side, or single rows of the picture would be drawn out into streaks.
void SoftLight(const Bitmap& picture, const Source& source, int column, int row, float (&light)[4]) {
	const int first = std::max(source.left + Corner, column - Soft);
	const int last  = std::min(source.right - Corner - 1, column + Soft);
	const int rows  = std::max(0, std::min({ SoftRows, row - StoneStart, BottomStart - 1 - row }));
	for (float& c : light) c = 0;
	for (int y = row - rows; y <= row + rows; ++y) {
		for (int x = first; x <= last; ++x) {
			for (int c = 0; c < 4; ++c) light[c] += picture.At(x, y)[c];
		}
	}
	for (float& c : light) c /= static_cast<float>((last - first + 1) * (2 * rows + 1));
}

// Brightness times `gain`, after the color is taken out by `gray` of the way.
void Shade(Bitmap& sheet, int left, int width, float gain, float gray) {
	for (int y = 0; y < sheet.height; ++y) {
		for (int x = left; x < left + width; ++x) {
			uint8_t*    pixel = sheet.At(x, y);
			const float light = 0.3F * pixel[0] + 0.59F * pixel[1] + 0.11F * pixel[2];
			for (int c = 0; c < 3; ++c) pixel[c] = static_cast<uint8_t>(std::min(255.0F, (pixel[c] + (light - pixel[c]) * gray) * gain + 0.5F));
		}
	}
}

}

auto TabArt::Load(const Bitmap& picture) -> bool {
	if (picture.width != PictureWidth || picture.height != PictureHeight) return false;
	picture_ = picture;
	// The stone goes on where the marker is.
	for (int y = 0; y < SourceHeight; ++y) {
		const uint8_t* from = picture.At(MarkerFirst - 1, y);
		const uint8_t* to   = picture.At(MarkerEnd, y);
		for (int x = MarkerFirst; x < MarkerEnd; ++x) {
			const float part = static_cast<float>(x - MarkerFirst + 1) / static_cast<float>(MarkerEnd - MarkerFirst + 1);
			for (int c = 0; c < 4; ++c) picture_.At(x, y)[c] = static_cast<uint8_t>(static_cast<float>(from[c]) + static_cast<float>(to[c] - from[c]) * part + 0.5F);
		}
	}
	marker_ = picture;
	return true;
}

auto TabArt::Body(int frame, int width, int height) const -> Bitmap {
	if (!Loaded() || width < MinWidth || height < MinHeight || width > MaxSide || height > MaxSide) return {};
	const Source& source = Frames[frame];
	Bitmap        body(width, height + Shadow);
	// A low tab has less room for the lower border.
	const int bottom = SourceHeight - BottomStart;
	const int top    = std::min(Corner, body.height - bottom);
	const int middle = body.height - top - bottom, inner = width - 2 * Corner;
	const int stoneRows = BottomStart - StoneStart;

	// Columns of the picture without their soft light, side by side: this is what new material is made of.
	std::vector<std::pair<const Source*, int>> own, shared;
	for (const Span& span : source.stone) {
		for (int x = span.first; x < span.end; ++x) own.push_back({ &source, x });
	}
	for (const Plain& plain : Stone) {
		for (int x = plain.columns.first; x < plain.columns.end; ++x) shared.push_back({ &Frames[plain.frame], x });
	}
	const auto without = [&](const std::vector<std::pair<const Source*, int>>& from) {
		grain::Plane plane(static_cast<int>(from.size()), SourceHeight, 4);
		for (int y = 0; y < SourceHeight; ++y) {
			for (int to = 0; to < plane.width; ++to) {
				const auto [of, x] = from[static_cast<size_t>(to)];
				float light[4];
				SoftLight(picture_, *of, x, y, light);
				for (int c = 0; c < 4; ++c) plane.At(to, y)[c] = static_cast<float>(picture_.At(x, y)[c]) - light[c];
			}
		}
		return plane;
	};
	const grain::Plane border = without(own), stone = without(shared);
	grain::Random random(static_cast<uint32_t>(width * 31 + height * 131071 + frame));
	const auto    run = [&](int first, int rows) {
		return grain::Strip(grain::Crop(border, 0, first, border.width, rows), inner, Piece, random);
	};
	const grain::Plane above = run(0, top), below = run(SourceHeight - bottom, bottom);
	const grain::Plane fill  = middle > 0 ? grain::Quilt(grain::Crop(stone, 0, StoneStart, stone.width, stoneRows), inner, middle, random, Piece, Piece) : grain::Plane {};

	// The same for the two sides, which run down: their rows lie along the planes.
	const auto column = [&](int x) { return x < Corner ? source.left + x : source.right - (width - x); };
	const auto softDown = [&](int x, int row, float (&light)[4]) {
		const int first = std::max(StoneStart, row - Soft), last = std::min(BottomStart - 1, row + Soft);
		for (float& c : light) c = 0;
		for (int y = first; y <= last; ++y) {
			for (int c = 0; c < 4; ++c) light[c] += picture_.At(x, y)[c];
		}
		for (float& c : light) c /= static_cast<float>(last - first + 1);
	};
	const auto side = [&](int first) {
		grain::Plane along(stoneRows, Corner, 4);
		for (int i = 0; i < stoneRows; ++i) {
			for (int x = 0; x < Corner; ++x) {
				float light[4];
				softDown(first + x, StoneStart + i, light);
				for (int c = 0; c < 4; ++c) along.At(i, x)[c] = static_cast<float>(picture_.At(first + x, StoneStart + i)[c]) - light[c];
			}
		}
		return middle > 0 ? grain::Strip(along, middle, Piece, random) : grain::Plane {};
	};
	const grain::Plane leftSide = side(source.left), rightSide = side(source.right - Corner);

	for (int y = 0; y < body.height; ++y) {
		const bool upper = y < top, lower = y >= body.height - bottom;
		// The row of the picture: of the borders as it is, and between them stretched.
		const int row = upper ? y : lower ? SourceHeight - (body.height - y) : StoneStart + (y - top) * (stoneRows - 1) / std::max(middle - 1, 1);
		for (int x = 0; x < width; ++x) {
			const bool end = x < Corner || x >= width - Corner;
			if (end && (upper || lower)) { // a corner
				std::memcpy(body.At(x, y), picture_.At(column(x), row), 4);
				continue;
			}
			float        light[4];
			const float* fine;
			if (end) {
				softDown(column(x), row, light);
				fine = (x < Corner ? leftSide : rightSide).At(y - top, x < Corner ? x : x - (width - Corner));
			} else {
				// The light of the whole tab is stretched over the width once.
				const int at = source.left + Corner + (x - Corner) * (source.right - source.left - 2 * Corner) / inner;
				SoftLight(picture_, source, at, row, light);
				fine = upper ? above.At(x - Corner, y) : lower ? below.At(x - Corner, y - (body.height - bottom)) : fill.At(x - Corner, y - top);
			}
			for (int c = 0; c < 4; ++c) body.At(x, y)[c] = static_cast<uint8_t>(std::clamp(light[c] + fine[c] + 0.5F, 0.0F, 255.0F));
		}
	}
	return body;
}

auto TabArt::Active(int width, int height) const -> Bitmap { return Body(0, width, height); }

auto TabArt::Buttons(int width, int height) const -> Bitmap {
	const Bitmap body = Body(1, width, height);
	if (body.pixels.empty() || width > MaxSide / States) return {};
	Bitmap sheet(width * States, body.height);
	for (int state = 0; state < States; ++state) {
		for (int y = 0; y < body.height; ++y) std::memcpy(sheet.At(state * width, y), body.At(0, y), static_cast<size_t>(width) * 4);
	}
	Shade(sheet, Pressed * width, width, 0.75F, 0.0F);
	Shade(sheet, Disabled * width, width, 0.6F, 1.0F);
	Shade(sheet, Hovered * width, width, 1.3F, 0.0F);
	return sheet;
}

auto TabArt::Marker() const -> Bitmap {
	if (!Loaded()) return {};
	constexpr int   Left = 70, Top = 49;
	constexpr float CenterX = 85.0F, CenterY = 64.5F, Above = 15.5F, Below = 14.0F; // of the diamond in the picture
	Bitmap          marker(MarkerWidth, MarkerHeight);
	for (int y = 0; y < marker.height; ++y) {
		for (int x = 0; x < marker.width; ++x) {
			const float dx = std::abs(static_cast<float>(Left + x) + 0.5F - CenterX);
			const float dy = static_cast<float>(Top + y) + 0.5F - CenterY;
			const float in = std::clamp((dy < 0 ? Above : Below) - dx - std::abs(dy) + 0.5F, 0.0F, 1.0F);
			uint8_t*    out = marker.At(x, y);
			std::memcpy(out, marker_.At(Left + x, Top + y), 4);
			out[3] = static_cast<uint8_t>(static_cast<float>(out[3]) * in + 0.5F);
		}
	}
	return marker;
}

}
