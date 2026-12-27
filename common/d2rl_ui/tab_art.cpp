#include "tab_art.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace d2rl_ui {

namespace {

constexpr int PictureWidth = 349, PictureHeight = 82;
constexpr int Corner = 8; // the gold border and its corners

// A frame of the picture: where its tab is, and the stone to fill with, from the left of the picture. The stone of the
// active frame ends before the marker.
struct Source {
	int left, right, stone, stoneEnd;
};
constexpr Source Frames[] { { 0, 174, 8, 68 }, { 175, 347, 183, 339 } };

// Rows of the picture. Those from BottomStart are the lower border and its shadow.
constexpr int StoneStart = Corner, BottomStart = 58, SourceHeight = TabArt::Height + TabArt::Shadow;

// The marker covers these columns of the active frame. The soft light across a tab is its average over this many
// columns to each side; what differs from that is the grain of the stone.
constexpr int MarkerFirst = 68, MarkerEnd = 102, Soft = 10;

// The average color of a row around a column of a frame, from inside its borders.
void SoftLight(const Bitmap& picture, const Source& source, int column, int row, float (&light)[4]) {
	const int first = std::max(source.left + Corner, column - Soft);
	const int last  = std::min(source.right - Corner - 1, column + Soft);
	for (float& c : light) c = 0;
	for (int x = first; x <= last; ++x) {
		for (int c = 0; c < 4; ++c) light[c] += picture.At(x, row)[c];
	}
	for (float& c : light) c /= static_cast<float>(last - first + 1);
}

// Back and forth over `count` entries, so that there is no seam.
auto Mirrored(int at, int count) -> int {
	const int step = at % (2 * count);
	return step < count ? step : 2 * count - 1 - step;
}

// The entry of the picture for entry `at` of a side that is `size` long: both ends as they are, the stone between them.
auto Sample(int at, int size, int first, int lead, int end, int trail, int stone, int stoneEnd) -> int {
	if (at < lead) return first + at;
	if (at >= size - trail) return end - (size - at);
	return stone + Mirrored(at - lead, stoneEnd - stone);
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
	for (int y = 0; y < body.height; ++y) {
		const int row = Sample(y, body.height, 0, top, SourceHeight, bottom, StoneStart, BottomStart);
		for (int x = 0; x < width; ++x) {
			const int column = Sample(x, width, source.left, Corner, source.right, Corner, source.stone, source.stoneEnd);
			std::memcpy(body.At(x, y), picture_.At(column, row), 4);
			if (x < Corner || x >= width - Corner) continue;
			// The light of the whole tab is stretched over the width once, so that only the grain repeats.
			const int   inner = source.right - source.left - 2 * Corner;
			const int   at    = source.left + Corner + (x - Corner) * inner / (width - 2 * Corner);
			float       wanted[4], here[4];
			SoftLight(picture_, source, at, row, wanted);
			SoftLight(picture_, source, column, row, here);
			for (int c = 0; c < 4; ++c) body.At(x, y)[c] = static_cast<uint8_t>(std::clamp(static_cast<float>(body.At(x, y)[c]) + wanted[c] - here[c] + 0.5F, 0.0F, 255.0F));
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
