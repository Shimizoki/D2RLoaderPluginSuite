// A button of the game's art at another width (design/list-card). No game or SDK dependencies.
//
// The two ends are those of the art. The middle is new: the light of each row goes from one end to the other, with the
// highlight of the art in one fade over the whole middle (weaker the shorter it is, so it never flashes), and on it
// the grain of the art in random pieces of whole columns, so that the rails stay where they are and nothing repeats.
#pragma once

#include "card_build.hpp"

namespace d2rl_ui::button {

// The narrowest button that has its two ends and a little between them.
constexpr auto MinWidth(int cap) -> int { return 2 * cap + 16; }

// Every frame of a button has the same seed, so that the stone does not move when the mouse is on it. Empty if the art
// or the width is too small.
inline auto SliceWidth(const Bitmap& frame, int cap, int width, uint32_t seed = 1) -> Bitmap {
	const int length = frame.width - 2 * cap, out = width - 2 * cap, height = frame.height;
	if (cap <= 0 || length < 16 || width < MinWidth(cap) || height <= 0) return {};
	if (width == frame.width) return frame;
	constexpr int Window = 24, Piece = 64, Over = 16, Join = 8;

	card::detail::Plane light(length, height, 4), grain(length, height, 4);
	std::vector<card::detail::Color> sums(static_cast<size_t>(length) + 1);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < length; ++x) {
			const auto pixel = card::detail::Pixel(frame, cap + x, y);
			for (size_t c = 0; c < 4; ++c) sums[static_cast<size_t>(x) + 1][c] = sums[static_cast<size_t>(x)][c] + pixel[c];
		}
		for (int x = 0; x < length; ++x) {
			const int low = std::max(x - Window, 0), high = std::min(x + Window + 1, length);
			const auto pixel = card::detail::Pixel(frame, cap + x, y);
			for (size_t c = 0; c < 4; ++c) {
				light.At(x, y)[c] = (sums[static_cast<size_t>(high)][c] - sums[static_cast<size_t>(low)][c]) / static_cast<float>(high - low);
				grain.At(x, y)[c] = pixel[c] - light.At(x, y)[c];
			}
		}
	}

	card::detail::Random random(seed ^ 0xB770ULL);
	card::detail::Plane  made(out, height, 4);
	std::vector<float>   squares(static_cast<size_t>(out));
	const int            piece = std::min(Piece, length), over = std::min(Over, piece / 4);
	for (int left = 0; left < out; left += piece - over) {
		const int from = random.Below(length - piece + 1);
		for (int i = 0; i < piece && left + i < out; ++i) {
			const float weight = std::min({ 1.0f, static_cast<float>(i + 1) / static_cast<float>(over + 1), static_cast<float>(piece - i) / static_cast<float>(over + 1) });
			for (int y = 0; y < height; ++y) {
				for (size_t c = 0; c < 4; ++c) made.At(left + i, y)[c] += grain.At(from + i, y)[c] * weight;
			}
			squares[static_cast<size_t>(left + i)] += weight * weight;
		}
	}

	// A middle shorter than the art's cannot hold its highlight: it would go up and down again within a few columns.
	const float strength = std::min(static_cast<float>(out) / static_cast<float>(length), 1.0f);

	Bitmap built(width, height);
	for (int y = 0; y < height; ++y) {
		std::copy_n(frame.At(0, y), static_cast<size_t>(cap) * 4, built.At(0, y));
		std::copy_n(frame.At(frame.width - cap, y), static_cast<size_t>(cap) * 4, built.At(width - cap, y));
		for (int x = 0; x < out; ++x) {
			const float at   = out > 1 ? static_cast<float>(x) * static_cast<float>(length - 1) / static_cast<float>(out - 1) : 0.0f;
			const int   low  = static_cast<int>(at), high = std::min(low + 1, length - 1);
			const float part = at - static_cast<float>(low), root = std::sqrt(squares[static_cast<size_t>(x)]);
			card::detail::Color color;
			const float along = length > 1 ? at / static_cast<float>(length - 1) : 0.0f;
			for (size_t c = 0; c < 4; ++c) {
				const float plain = light.At(0, y)[c] * (1 - along) + light.At(length - 1, y)[c] * along; // end to end
				const float shine = light.At(low, y)[c] * (1 - part) + light.At(high, y)[c] * part - plain;
				color[c]          = plain + shine * strength + made.At(x, y)[c] / (root > 0 ? root : 1.0f);
			}
			const int past = std::min(x, out - 1 - x); // columns past the nearer end
			if (past < Join) { // from the column of the art that follows it
				const auto  kept  = card::detail::Pixel(frame, x <= out - 1 - x ? cap + past : frame.width - cap - 1 - past, y);
				const float share = static_cast<float>(past + 1) / static_cast<float>(Join + 1);
				for (size_t c = 0; c < 4; ++c) color[c] = kept[c] + (color[c] - kept[c]) * share;
			}
			card::detail::Put(built, cap + x, y, color);
		}
	}
	return built;
}

}
