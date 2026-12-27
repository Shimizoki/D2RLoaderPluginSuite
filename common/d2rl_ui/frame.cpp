#include "frame.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

namespace d2rl_ui {

namespace {

constexpr int Join = 24; // pixels over which the original next to a corner fades into the edge

constexpr float ChipStrength = 13; // difference from the profile, in levels, that counts as damage
constexpr int   ChipArea     = 24; // the least pixels of damage that is worth a chip
constexpr float BoldSpacing  = 230;
constexpr int   BoldShare    = 12; // the strongest of this many chips of the pool are the bold ones

// Rows, columns and channels of floats.
struct Plane {
	int                width = 0, height = 0, channels = 0;
	std::vector<float> values;

	Plane() = default;
	Plane(int w, int h, int c) : width(w), height(h), channels(c), values(static_cast<size_t>(w) * static_cast<size_t>(h) * static_cast<size_t>(c)) {}

	auto At(int x, int y) -> float* { return values.data() + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * static_cast<size_t>(channels); }
	auto At(int x, int y) const -> const float* { return values.data() + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * static_cast<size_t>(channels); }
};

auto Crop(const Plane& source, int x, int y, int width, int height) -> Plane {
	Plane out(width, height, source.channels);
	for (int row = 0; row < height; ++row) std::copy_n(source.At(x, y + row), width * source.channels, out.At(0, row));
	return out;
}

void Paste(Plane& target, const Plane& source, int x, int y) {
	for (int row = 0; row < source.height; ++row) std::copy_n(source.At(0, row), source.width * source.channels, target.At(x, y + row));
}

// Each pixel of the result is the one that `from` names.
template <class From>
auto Remap(const Plane& source, int width, int height, From from) -> Plane {
	Plane out(width, height, source.channels);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			const auto [sx, sy] = from(x, y);
			std::copy_n(source.At(sx, sy), source.channels, out.At(x, y));
		}
	}
	return out;
}

// Swaps rows and columns, to use a side as an edge. It is its own inverse.
auto Turn(const Plane& p) -> Plane {
	return Remap(p, p.height, p.width, [](int x, int y) { return std::pair { y, x }; });
}
auto FlipRows(const Plane& p) -> Plane {
	return Remap(p, p.width, p.height, [&](int x, int y) { return std::pair { x, p.height - 1 - y }; });
}
auto FlipColumns(const Plane& p) -> Plane {
	return Remap(p, p.width, p.height, [&](int x, int y) { return std::pair { p.width - 1 - x, y }; });
}

// The same numbers on every compiler, which the standard distributions do not promise.
class Random {
public:
	explicit Random(uint32_t seed) : state_(seed) {}

	auto Unit() -> float { return static_cast<float>(Next() >> 40) * 0x1p-24f; } // [0, 1)
	auto Range(float low, float high) -> float { return low + (high - low) * Unit(); }
	auto Below(int count) -> int { return static_cast<int>(Next() % static_cast<uint64_t>(count)); }

private:
	auto Next() -> uint64_t { // splitmix64
		uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
		z          = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
		z          = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
		return z ^ (z >> 31);
	}
	uint64_t state_;
};

// An index beyond an end comes back from that end, without the end pixel twice.
auto Reflect(int i, int size) -> int {
	if (i < 0) i = -i;
	if (i >= size) i = 2 * (size - 1) - i;
	return std::clamp(i, 0, size - 1);
}

// Mean over 2 * radius + 1 columns.
auto BoxColumns(const Plane& source, int radius) -> Plane {
	radius = std::max(0, std::min(radius, source.width - 2));
	Plane out(source.width, source.height, source.channels);
	for (int y = 0; y < source.height; ++y) {
		for (int c = 0; c < source.channels; ++c) {
			double sum = 0;
			for (int i = -radius; i <= radius; ++i) sum += source.At(Reflect(i, source.width), y)[c];
			for (int x = 0; x < source.width; ++x) {
				out.At(x, y)[c] = static_cast<float>(sum / (2 * radius + 1));
				sum += source.At(Reflect(x + radius + 1, source.width), y)[c] - source.At(Reflect(x - radius, source.width), y)[c];
			}
		}
	}
	return out;
}

// The value of this rank among the pixels around each pixel, with the edge pixels repeated beyond the edges.
auto Rank(const Plane& source, int size, int rank) -> Plane {
	Plane             out(source.width, source.height, 1);
	std::vector<float> around(static_cast<size_t>(size) * static_cast<size_t>(size));
	const int          half = size / 2;
	for (int y = 0; y < source.height; ++y) {
		for (int x = 0; x < source.width; ++x) {
			size_t n = 0;
			for (int dy = -half; dy <= half; ++dy) {
				for (int dx = -half; dx <= half; ++dx) around[n++] = *source.At(std::clamp(x + dx, 0, source.width - 1), std::clamp(y + dy, 0, source.height - 1));
			}
			std::nth_element(around.begin(), around.begin() + rank, around.end());
			*out.At(x, y) = around[static_cast<size_t>(rank)];
		}
	}
	return out;
}
auto Median(const Plane& p, int size) -> Plane { return Rank(p, size, size * size / 2); }
auto Least(const Plane& p, int size) -> Plane { return Rank(p, size, 0); }
auto Most(const Plane& p, int size) -> Plane { return Rank(p, size, size * size - 1); }

// A Gaussian blur of one pixel.
auto Blur(const Plane& source) -> Plane {
	constexpr float kernel[] { 0.0545f, 0.2442f, 0.4026f, 0.2442f, 0.0545f };
	Plane           half(source.width, source.height, 1), out(source.width, source.height, 1);
	for (int y = 0; y < source.height; ++y) {
		for (int x = 0; x < source.width; ++x) {
			for (int i = -2; i <= 2; ++i) *half.At(x, y) += kernel[i + 2] * *source.At(std::clamp(x + i, 0, source.width - 1), y);
		}
	}
	for (int y = 0; y < source.height; ++y) {
		for (int x = 0; x < source.width; ++x) {
			for (int i = -2; i <= 2; ++i) *out.At(x, y) += kernel[i + 2] * *half.At(x, std::clamp(y + i, 0, source.height - 1));
		}
	}
	return out;
}

// Resamples the columns to another width.
auto Stretch(const Plane& source, int width) -> Plane {
	Plane out(width, source.height, source.channels);
	for (int x = 0; x < width; ++x) {
		const float at    = width > 1 ? static_cast<float>(x) * static_cast<float>(source.width - 1) / static_cast<float>(width - 1) : 0.0f;
		const int   left  = static_cast<int>(at);
		const int   right = std::min(left + 1, source.width - 1);
		const float part  = at - static_cast<float>(left);
		for (int y = 0; y < source.height; ++y) {
			for (int c = 0; c < source.channels; ++c) out.At(x, y)[c] = source.At(left, y)[c] * (1 - part) + source.At(right, y)[c] * part;
		}
	}
	return out;
}

// The weights of a cross-fade between two strips of grain. Dividing by their length keeps the contrast of the grain.
auto Fade(float from, float to, int i, int overlap) -> float {
	const float part = static_cast<float>(i + 1) / static_cast<float>(overlap + 1);
	return (from * (1 - part) + to * part) / std::sqrt((1 - part) * (1 - part) + part * part);
}

// A strip of the given length, from random pieces of the source that fade into each other. The source holds
// differences around zero.
auto Quilt(const Plane& source, int length, int piece, Random& random, bool mirror) -> Plane {
	piece             = std::min(piece, source.width);
	const int overlap = piece / 4;
	Plane     out(length + piece, source.height, source.channels);
	for (int x = 0; x < length; x += piece - overlap) {
		const int  start    = random.Below(source.width - piece + 1);
		const bool mirrored = mirror && random.Unit() < 0.5f;
		for (int y = 0; y < source.height; ++y) {
			for (int i = 0; i < piece; ++i) {
				const float* from = source.At(start + (mirrored ? piece - 1 - i : i), y);
				float*       to   = out.At(x + i, y);
				for (int c = 0; c < source.channels; ++c) to[c] = x > 0 && i < overlap ? Fade(to[c], from[c], i, overlap) : from[c];
			}
		}
	}
	return Crop(out, 0, 0, length, source.height);
}

struct Chip {
	int   top = 0; // row
	Plane difference; // 3 channels
	Plane weight;     // 1 channel
};

// The connected regions of a mask, as lists of pixels, in the order of their first pixel.
auto Components(const Plane& mask) -> std::vector<std::vector<std::pair<int, int>>> {
	std::vector<uint8_t> seen(mask.values.size());
	const auto           index = [&](int x, int y) { return static_cast<size_t>(y) * static_cast<size_t>(mask.width) + static_cast<size_t>(x); };

	std::vector<std::vector<std::pair<int, int>>> regions;
	std::vector<std::pair<int, int>>              todo;
	for (int sy = 0; sy < mask.height; ++sy) {
		for (int sx = 0; sx < mask.width; ++sx) {
			if (*mask.At(sx, sy) == 0 || seen[index(sx, sy)]) continue;
			seen[index(sx, sy)] = 1;
			auto& region = regions.emplace_back();
			todo.assign(1, { sx, sy });
			while (!todo.empty()) {
				const auto [x, y] = todo.back();
				todo.pop_back();
				region.push_back({ x, y });
				for (const auto& [nx, ny] : { std::pair { x, y - 1 }, std::pair { x, y + 1 }, std::pair { x - 1, y }, std::pair { x + 1, y } }) {
					if (nx >= 0 && nx < mask.width && ny >= 0 && ny < mask.height && *mask.At(nx, ny) != 0 && !seen[index(nx, ny)]) {
						seen[index(nx, ny)] = 1;
						todo.push_back({ nx, ny });
					}
				}
			}
		}
	}
	return regions;
}

// One edge of the frame. The run is the picture between two corners, with row 0 at the outside of the window.
class Edge {
public:
	Edge(Plane run, bool flipped, int frame, int piece, float period, bool matchLight)
	    : run_(std::move(run)), flipped_(flipped), piece_(piece), period_(period), matchLight_(matchLight) {
		FindProfile();
		solid_ = 0;
		while (solid_ < run_.height && profile_.At(0, solid_)[3] >= 254) ++solid_;
		frame = std::min(frame > 0 ? frame : solid_, solid_);

		const int length = run_.width;
		Plane     residual(length, solid_, 3);
		for (int y = 0; y < solid_; ++y) {
			for (int x = 0; x < length; ++x) {
				for (int c = 0; c < 3; ++c) residual.At(x, y)[c] = run_.At(x, y)[c] - profile_.At(0, y)[c];
			}
		}
		if (period_ > 0) TakePattern(residual);
		const Plane slow = BoxColumns(residual, 100); // slow changes of brightness are not stone
		ends_ = Plane(2, solid_, 3);
		for (int y = 0; y < solid_; ++y) {
			std::copy_n(slow.At(0, y), 3, ends_.At(0, y));
			std::copy_n(slow.At(length - 1, y), 3, ends_.At(1, y));
		}
		for (size_t i = 0; i < residual.values.size(); ++i) residual.values[i] -= slow.values[i];

		// Damage: strong differences in the frame.
		Plane strength(length, frame, 1);
		for (int y = 0; y < frame; ++y) {
			for (int x = 0; x < length; ++x) {
				const float* d = residual.At(x, y);
				*strength.At(x, y) = std::floor(std::min(std::abs((d[0] + d[1] + d[2]) / 3) * 4, 255.0f));
			}
		}
		Plane mask = Median(strength, 3);
		for (float& value : mask.values) value = value > ChipStrength * 4 ? 1.0f : 0.0f;
		const Plane grown = Most(mask, 5);

		for (const auto& region : Components(grown)) {
			int left = length, right = 0, top = frame, bottom = 0;
			for (const auto& [x, y] : region) {
				left   = std::min(left, x);
				right  = std::max(right, x + 1);
				top    = std::min(top, y);
				bottom = std::max(bottom, y + 1);
			}
			if (static_cast<int>(region.size()) < ChipArea || right - left > 120) continue;
			Plane weight(right - left, bottom - top, 1);
			for (const auto& [x, y] : region) *weight.At(x - left, y - top) = 1;
			chips_.push_back({ top, Crop(residual, left, top, right - left, bottom - top), Blur(weight) });
		}

		// The damaged pixels of the grain are replaced by stone from further along the same row.
		grain_ = residual;
		std::vector<uint8_t> damaged(static_cast<size_t>(length) * static_cast<size_t>(frame));
		for (size_t i = 0; i < damaged.size(); ++i) damaged[i] = grown.values[i] != 0;
		for (const int shift : { length / 3, -((length + 4) / 5), length / 2, -((length + 6) / 7), 37, -53 }) {
			const auto before = damaged;
			for (int y = 0; y < frame; ++y) {
				const size_t row = static_cast<size_t>(y) * static_cast<size_t>(length);
				for (int x = 0; x < length; ++x) {
					const int donor = ((x - shift) % length + length) % length;
					if (!before[row + static_cast<size_t>(x)] || before[row + static_cast<size_t>(donor)]) continue;
					std::copy_n(grain_.At(donor, y), 3, grain_.At(x, y));
					damaged[row + static_cast<size_t>(x)] = 0;
				}
			}
		}
	}

	// Cuts the big marks out of the whole side of the picture.
	void CutMarks(const Plane& side, std::span<const FrameMark> boxes) {
		for (const FrameMark& box : boxes) {
			Plane difference(box.last - box.first, box.bottom - box.top, 3);
			for (int y = 0; y < difference.height; ++y) {
				for (int x = 0; x < difference.width; ++x) {
					for (int c = 0; c < 3; ++c) difference.At(x, y)[c] = side.At(box.first + x, box.top + y)[c] - profile_.At(0, box.top + y)[c];
				}
			}
			std::vector<float> channel;
			for (int c = 0; c < 3; ++c) {
				channel.clear();
				for (size_t i = static_cast<size_t>(c); i < difference.values.size(); i += 3) channel.push_back(difference.values[i]);
				const float middle = MedianOf(channel);
				for (size_t i = static_cast<size_t>(c); i < difference.values.size(); i += 3) difference.values[i] -= middle;
			}
			Plane seen(difference.width, difference.height, 1);
			for (size_t i = 0; i < seen.values.size(); ++i) {
				const float* d = difference.values.data() + i * 3;
				seen.values[i] = std::abs((d[0] + d[1] + d[2]) / 3) > 9 ? 1.0f : 0.0f;
			}
			Plane weight = Blur(Most(seen, 3));
			// Fade out at the sides of the box, so that it never shows.
			const auto ramp = [](int i, int size) { return std::min(static_cast<float>(std::min(i + 1, size - i)) / 4, 1.0f); };
			for (int y = 0; y < weight.height; ++y) {
				for (int x = 0; x < weight.width; ++x) *weight.At(x, y) *= ramp(x, weight.width) * ramp(y, weight.height);
			}
			marks_.push_back({ box.top, std::move(difference), std::move(weight) });
		}
	}

	// Makes the pool of chips that this edge takes from: its own and those of the other edges.
	void Borrow(std::span<const Edge* const> edges) {
		for (const Edge* edge : edges) {
			const float strength = std::clamp(Level() / std::max(edge->Level(), 1.0f), 0.6f, 1.2f);
			for (const Chip& chip : edge->chips_) Take(pool_, *edge, chip, strength);
			for (const Chip& chip : edge->marks_) Take(big_, *edge, chip, std::clamp(strength, 0.85f, 1.15f));
		}
		// The bold ones change the picture the most in all, which is what makes them seen.
		std::vector<std::pair<float, size_t>> shows;
		for (size_t i = 0; i < pool_.size(); ++i) {
			float sum = 0;
			for (size_t p = 0; p < pool_[i].difference.values.size(); ++p) sum += std::abs(pool_[i].difference.values[p] * pool_[i].weight.values[p / 3]);
			shows.push_back({ -sum, i });
		}
		std::sort(shows.begin(), shows.end());
		for (size_t i = 0; i < shows.size() / BoldShare; ++i) bold_.push_back(pool_[shows[i].second]);
	}

	auto Build(int length, Random& random) const -> Plane {
		Plane image(length, run_.height, 4);
		for (int y = 0; y < image.height; ++y) {
			for (int x = 0; x < length; ++x) std::copy_n(profile_.At(0, y), 4, image.At(x, y));
		}
		if (length == 0) return image;

		const Plane grain = Quilt(grain_, length, piece_, random, true);
		for (int y = 0; y < solid_; ++y) {
			for (int x = 0; x < length; ++x) {
				for (int c = 0; c < 3; ++c) image.At(x, y)[c] += grain.At(x, y)[c];
			}
		}

		if (period_ > 0) AddPattern(image);
		if (matchLight_) {
			for (int y = 0; y < solid_; ++y) {
				for (int x = 0; x < length; ++x) {
					const float part = (static_cast<float>(x) + 0.5f) / static_cast<float>(length);
					for (int c = 0; c < 3; ++c) image.At(x, y)[c] += ends_.At(0, y)[c] * (1 - part) + ends_.At(1, y)[c] * part;
				}
			}
		}

		// As many chips for each pixel of length as the original has, each in its own slot so that they do not pile up.
		struct Place {
			const std::vector<Chip>* from;
			float                    x, fade;
		};
		std::vector<Place> places;
		const int          count = static_cast<int>(static_cast<float>(chips_.size()) * static_cast<float>(length) / static_cast<float>(run_.width) + random.Unit());
		for (int i = 0; i < count; ++i) {
			const float x = (static_cast<float>(i) + random.Unit()) * static_cast<float>(length) / static_cast<float>(count);
			places.push_back({ &pool_, x, random.Range(0.55f, 1.15f) });
		}
		// And the big and bold ones, at uneven steps with no long gap.
		for (float x = random.Range(0, BoldSpacing); x < static_cast<float>(length); x += BoldSpacing * random.Range(0.65f, 1.25f)) {
			if (random.Unit() < 0.6f) places.push_back({ &big_, x, random.Range(0.9f, 1.15f) });
			else places.push_back({ &bold_, x, random.Range(1.1f, 1.5f) });
		}

		// Every chip of a list comes up once before any comes up again.
		std::array<std::vector<int>, 3> left;
		for (const Place& place : places) {
			if (place.from->empty()) continue;
			auto& order = left[place.from == &pool_ ? 0 : place.from == &big_ ? 1 : 2];
			if (order.empty()) {
				order.resize(place.from->size());
				std::iota(order.begin(), order.end(), 0);
				for (int i = static_cast<int>(order.size()) - 1; i > 0; --i) std::swap(order[static_cast<size_t>(i)], order[static_cast<size_t>(random.Below(i + 1))]);
			}
			const Chip& chip = (*place.from)[static_cast<size_t>(order.back())];
			order.pop_back();
			Stamp(image, chip, place.x, place.fade, random);
		}

		// Next to a corner is the original, which fades into the made edge.
		const int join = std::min(Join, length / 2);
		for (int i = 0; i < join; ++i) {
			const float part = 1 - static_cast<float>(i + 1) / static_cast<float>(join + 1);
			for (int y = 0; y < image.height; ++y) {
				for (const auto& [to, from] : { std::pair { i, i }, std::pair { length - 1 - i, run_.width - 1 - i } }) {
					for (int c = 0; c < 4; ++c) image.At(to, y)[c] = run_.At(from, y)[c] * part + image.At(to, y)[c] * (1 - part);
				}
			}
		}
		return image;
	}

private:
	static auto MedianOf(std::vector<float>& values) -> float {
		std::sort(values.begin(), values.end());
		const size_t n = values.size();
		return (values[(n - 1) / 2] + values[n / 2]) / 2;
	}

	// The carving that repeats: at each place in the period the median of all repeats, which leaves the damage out. It
	// is taken out of the residual.
	void TakePattern(Plane& residual) {
		const int samples = static_cast<int>(period_ * 2);
		pattern_          = Plane(samples, residual.height, 3);
		std::vector<float> repeats;
		for (int y = 0; y < residual.height; ++y) {
			for (int i = 0; i < samples; ++i) {
				for (int c = 0; c < 3; ++c) {
					repeats.clear();
					for (float at = static_cast<float>(i) * period_ / static_cast<float>(samples); at <= static_cast<float>(residual.width - 1); at += period_) {
						const int   left = static_cast<int>(at);
						const float part = at - static_cast<float>(left);
						repeats.push_back(residual.At(left, y)[c] * (1 - part) + residual.At(std::min(left + 1, residual.width - 1), y)[c] * part);
					}
					if (!repeats.empty()) pattern_.At(i, y)[c] = MedianOf(repeats);
				}
			}
		}
		for (int y = 0; y < residual.height; ++y) {
			for (int x = 0; x < residual.width; ++x) {
				for (int c = 0; c < 3; ++c) residual.At(x, y)[c] -= Pattern(static_cast<float>(x), y, c);
			}
		}
	}

	auto Pattern(float at, int y, int c) const -> float {
		const float place = std::fmod(at, period_) / period_ * static_cast<float>(pattern_.width);
		const int   left  = static_cast<int>(place) % pattern_.width;
		const float part  = place - std::floor(place);
		return pattern_.At(left, y)[c] * (1 - part) + pattern_.At((left + 1) % pattern_.width, y)[c] * part;
	}

	// The pattern is in step with the original at both corners, as it has as many periods more or fewer as fit best. Only
	// the middle is stretched, so that it stays in step where the original fades in.
	void AddPattern(Plane& image) const {
		const float length = static_cast<float>(image.width);
		float       used   = static_cast<float>(run_.width) + std::round((length - static_cast<float>(run_.width)) / period_) * period_;
		while (used <= 0) used += period_;
		const float fixed = std::min({ static_cast<float>(Join), length / 4, used / 4 });
		for (int x = 0; x < image.width; ++x) {
			const float at = static_cast<float>(x) + 0.5f;
			float       in = fixed + (at - fixed) * (used - 2 * fixed) / (length - 2 * fixed);
			if (at < fixed) in = at;
			if (at > length - fixed) in = used - (length - at);
			in = std::max(in - 0.5f, 0.0f);
			for (int y = 0; y < solid_; ++y) {
				for (int c = 0; c < 3; ++c) image.At(x, y)[c] += Pattern(in, y, c);
			}
		}
	}

	void FindProfile() {
		profile_ = Plane(1, run_.height, 4);
		std::vector<float> row(static_cast<size_t>(run_.width));
		for (int y = 0; y < run_.height; ++y) {
			for (int c = 0; c < 4; ++c) {
				for (int x = 0; x < run_.width; ++x) row[static_cast<size_t>(x)] = run_.At(x, y)[c];
				profile_.At(0, y)[c] = MedianOf(row);
			}
		}
	}

	// How bright the frame is, to fit the chips of one edge to another.
	auto Level() const -> float {
		float sum = 0;
		for (int y = 0; y < solid_; ++y) sum += profile_.At(0, y)[0] + profile_.At(0, y)[1] + profile_.At(0, y)[2];
		return solid_ > 0 ? sum / static_cast<float>(solid_ * 3) : 0;
	}

	void Take(std::vector<Chip>& into, const Edge& from, const Chip& chip, float strength) {
		Chip copy = chip;
		// Turning a top edge into a left one keeps a light from the top left. Flipping does not, so a chip that moves
		// between a flipped edge and another is flipped back.
		if (from.flipped_ != flipped_) {
			copy.difference = FlipRows(copy.difference);
			copy.weight     = FlipRows(copy.weight);
		}
		const int height = std::min(copy.difference.height, solid_ - copy.top);
		if (height <= 2) return;
		copy.difference = Crop(copy.difference, 0, 0, copy.difference.width, height);
		copy.weight     = Crop(copy.weight, 0, 0, copy.weight.width, height);
		for (float& value : copy.difference.values) value *= strength;
		into.push_back(std::move(copy));
	}

	static void Stamp(Plane& image, const Chip& chip, float at, float fade, Random& random) {
		const bool  mirrored = random.Unit() < 0.5f;
		const int   width    = std::max(static_cast<int>(static_cast<float>(chip.difference.width) * random.Range(0.7f, 1.4f)), 4);
		if (width > image.width) return;
		const Plane difference = Stretch(mirrored ? FlipColumns(chip.difference) : chip.difference, width);
		const Plane weight     = Stretch(mirrored ? FlipColumns(chip.weight) : chip.weight, width);
		const int   x          = std::min(static_cast<int>(at), image.width - width);
		for (int y = 0; y < difference.height; ++y) {
			for (int i = 0; i < width; ++i) {
				for (int c = 0; c < 3; ++c) image.At(x + i, chip.top + y)[c] += difference.At(i, y)[c] * *weight.At(i, y) * fade;
			}
		}
	}

	Plane             run_, profile_, grain_, pattern_, ends_;
	float             period_     = 0;
	bool              matchLight_ = false;
	bool              flipped_ = false;
	int               solid_   = 0;
	int               piece_   = 0;
	std::vector<Chip> chips_, marks_, pool_, big_, bold_;
};

// The factor of brightness by distance from a side, from a line of brightness that starts at that side. The first
// pixels are under the frame, and take the value next to them.
auto Falloff(const std::vector<float>& line, std::vector<float> level, bool taper) -> std::vector<float> {
	constexpr int Hidden = 33, Reach = 400;
	Plane         plane(static_cast<int>(line.size()), 1, 1);
	plane.values = line;
	const Plane smooth = BoxColumns(plane, 15);
	std::sort(level.begin(), level.end());
	const float middle = std::max((level[(level.size() - 1) / 2] + level[level.size() / 2]) / 2, 1.0f);

	std::vector<float> factor;
	for (int i = 0; i < std::min(Reach, smooth.width); ++i) factor.push_back(std::min(smooth.values[static_cast<size_t>(i)] / middle, 1.0f));
	std::fill_n(factor.begin(), Hidden, factor[Hidden]);
	// A picture that is still darker where the reach ends would show a step there, so the shade is let go before that.
	if (taper) {
		const int count = static_cast<int>(factor.size());
		for (int i = count / 2; i < count; ++i) {
			const float part = static_cast<float>(i - count / 2 + 1) / static_cast<float>(count - count / 2);
			factor[static_cast<size_t>(i)] += (1 - factor[static_cast<size_t>(i)]) * part;
		}
	}
	return factor;
}

struct Split {
	Plane stone;  // 3 channels
	Plane border; // 4 channels
};

// Takes the picture apart: the dark inside is found by its color, and the shadow that the frame casts on it is taken
// out of the stone and put into the frame layer. The stone under the frame is mirrored from the inside.
auto TakeApart(const Bitmap& art, const FrameStyle& style, Split& out) -> bool {
	const int W = style.width, H = style.height;
	const auto [Left, Top, Right, Bottom] = style.inside;
	const int SeedX = W / 2 - 22, SeedY = (Top + Bottom) / 2; // in the dark middle

	Plane light(W, H, 1);
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			const uint8_t* p = art.At(x, y);
			*light.At(x, y)  = static_cast<float>(static_cast<uint8_t>(p[0] * .3 + p[1] * .59 + p[2] * .11));
		}
	}
	Plane inside(W, H, 1);
	if (style.topRadius >= 0) {
		if (*light.At(SeedX, 4) < *light.At(SeedX, SeedY) + 20) return false; // a lighter frame
		const int r = style.topRadius;
		for (int y = Top; y <= Bottom; ++y) {
			for (int x = Left; x <= Right; ++x) {
				const int dx = std::max({ Left + r - x, x - (Right - r), 0 }), dy = std::max(Top + r - y, 0);
				*inside.At(x, y) = dx * dx + dy * dy <= r * r ? 1.0f : 0.0f;
			}
		}
	} else {
		Plane dark = Median(light, 5);
		for (float& value : dark.values) value = value < 22 ? 1.0f : 0.0f;
		if (*dark.At(SeedX, SeedY) == 0 || *dark.At(SeedX, 4) != 0) return false; // a dark middle in a lighter frame

		// The inside is the dark area around the middle, with its holes filled: all that cannot be reached from outside.
		const auto flood = [](Plane& mask, int x, int y, float from, float to) {
			std::vector<std::pair<int, int>> todo { { x, y } };
			*mask.At(x, y) = to;
			while (!todo.empty()) {
				const auto [cx, cy] = todo.back();
				todo.pop_back();
				for (const auto& [nx, ny] : { std::pair { cx, cy - 1 }, std::pair { cx, cy + 1 }, std::pair { cx - 1, cy }, std::pair { cx + 1, cy } }) {
					if (nx >= 0 && nx < mask.width && ny >= 0 && ny < mask.height && *mask.At(nx, ny) == from) {
						*mask.At(nx, ny) = to;
						todo.push_back({ nx, ny });
					}
				}
			}
		};
		flood(dark, SeedX, SeedY, 1, 2);
		Plane padded(W + 2, H + 2, 1);
		for (int y = 0; y < H; ++y) {
			for (int x = 0; x < W; ++x) *padded.At(x + 1, y + 1) = *dark.At(x, y) == 2 ? 1.0f : 0.0f;
		}
		flood(padded, 0, 0, 0, 2);

		// Trim the small leaks past the straight edges, and smooth ragged pixels.
		for (int y = Top; y <= Bottom; ++y) {
			for (int x = Left; x <= Right; ++x) *inside.At(x, y) = *padded.At(x + 1, y + 1) != 2 ? 1.0f : 0.0f;
		}
		inside = Least(Median(inside, 5), 5);
	}

	// The shadow, one profile of brightness for each side, measured from the picture.
	const std::array<float, 15> Sides[] { style.shadow.top, style.shadow.bottom, style.shadow.left, style.shadow.right };
	std::array<std::array<double, 15>, 4> alphas {};
	for (size_t side = 0; side < 4; ++side) {
		for (size_t i = 0; i < 13; ++i) alphas[side][i] = std::clamp(1.0 - static_cast<double>(Sides[side][i]) / Sides[side][13], 0.0, 0.62);
		for (size_t i = 14; i-- > 0;) alphas[side][i] = std::max(alphas[side][i], alphas[side][i + 1]);
	}
	const auto shadow = [&](size_t side, int distance) {
		const float d = static_cast<float>(distance);
		if (d <= ShadowKnots.front()) return alphas[side].front();
		if (d >= ShadowKnots.back()) return alphas[side].back();
		size_t i = 1;
		while (ShadowKnots[i] < d) ++i;
		const double part = static_cast<double>(d - ShadowKnots[i - 1]) / (ShadowKnots[i] - ShadowKnots[i - 1]);
		return alphas[side][i - 1] + (alphas[side][i] - alphas[side][i - 1]) * part;
	};

	// A dark box that is painted into the picture.
	const auto boxed = [&](int x, int y) { return y >= style.box.top && y < style.box.bottom && x >= style.box.left && x < style.box.right; };

	Plane alpha(W, H, 1), clean(W, H, 3);
	std::vector<uint8_t> visible(static_cast<size_t>(W) * static_cast<size_t>(H));
	const auto           index = [&](int x, int y) { return static_cast<size_t>(y) * static_cast<size_t>(W) + static_cast<size_t>(x); };
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			const bool in = *inside.At(x, y) != 0;
			double     a  = 0;
			if (in) {
				const int distances[] { y - Top, Bottom - y, x - Left, Right - x };
				for (size_t side = 0; side < 4; ++side) a = std::max(a, shadow(side, distances[side]));
			}
			*alpha.At(x, y)      = static_cast<float>(std::nearbyint(a * 255));
			visible[index(x, y)] = in && !boxed(x, y);
			for (int c = 0; c < 3; ++c) {
				const double value = art.At(x, y)[c] / (1.0 - *alpha.At(x, y) / 255.0);
				clean.At(x, y)[c]  = static_cast<float>(std::clamp(std::nearbyint(value), 0.0, 255.0));
			}
		}
	}

	// The stone: the clean middle, with the box and the corner notches filled from elsewhere, mirrored outwards.
	const int     Y0 = Top + 8, Y1 = Bottom - 8, X0 = Left + 8, X1 = Right - 8;
	Plane         core = Crop(clean, X0, Y0, X1 - X0, Y1 - Y0);
	std::vector<uint8_t> bad(static_cast<size_t>(core.width) * static_cast<size_t>(core.height));
	const auto           at = [&](int x, int y) { return static_cast<size_t>(y) * static_cast<size_t>(core.width) + static_cast<size_t>(x); };
	for (int y = 0; y < core.height; ++y) {
		for (int x = 0; x < core.width; ++x) bad[at(x, y)] = !visible[index(X0 + x, Y0 + y)];
	}
	constexpr std::pair<int, int> Shifts[] { { 90, 0 }, { -90, 0 }, { 0, 45 }, { 0, -45 }, { 100, 60 }, { -100, -60 }, { 200, 0 }, { -200, 0 } };
	for (const auto& [dx, dy] : Shifts) {
		const auto before = bad;
		for (int y = 0; y < core.height; ++y) {
			for (int x = 0; x < core.width; ++x) {
				const int sx = x + dx, sy = y + dy;
				if (!before[at(x, y)] || sx < 0 || sx >= core.width || sy < 0 || sy >= core.height || before[at(sx, sy)]) continue;
				std::copy_n(core.At(sx, sy), 3, core.At(x, y));
				bad[at(x, y)] = 0;
			}
		}
	}
	if (std::find(bad.begin(), bad.end(), uint8_t { 1 }) != bad.end()) return false;

	out.stone  = Remap(core, W, H, [&](int x, int y) { return std::pair { Reflect(x - X0, core.width), Reflect(y - Y0, core.height) }; });
	out.border = Plane(W, H, 4);
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			if (visible[index(x, y)]) std::copy_n(clean.At(x, y), 3, out.stone.At(x, y));
			float* pixel = out.border.At(x, y);
			if (*inside.At(x, y) != 0) {
				pixel[3] = *alpha.At(x, y);
				continue;
			}
			// Outside of the inside, the picture as it is. Under the box, the frame from further left.
			const uint8_t* from = art.At(boxed(x, y) ? x - 90 : x, y);
			for (int c = 0; c < 3; ++c) pixel[c] = from[c];
			pixel[3] = 255;
		}
	}
	return true;
}

constexpr int Band = 12; // rows of depth that share one light

// How bright one side of the frame is along its length, in bands of depth from the outside: a column for each band. The
// side lies along the rows of `border`, at its first columns, or at its last if `far`.
auto RailLight(const Plane& border, int depth, bool far) -> Plane {
	const int          bands = std::max(depth / Band, 1);
	std::vector<float> band;
	Plane              light(bands, border.height, 1);
	for (int y = 0; y < border.height; ++y) {
		for (int b = 0; b < bands; ++b) {
			band.clear();
			for (int d = b * Band; d < (b + 1 < bands ? (b + 1) * Band : depth); ++d) {
				const float* p = border.At(far ? border.width - 1 - d : d, y);
				band.push_back((p[0] + p[1] + p[2]) / 3);
			}
			std::nth_element(band.begin(), band.begin() + static_cast<std::ptrdiff_t>(band.size() / 2), band.end());
			*light.At(b, y) = band[band.size() / 2];
		}
	}
	return Turn(BoxColumns(Turn(light), 20)); // smoothed along the length
}

// The light of the four sides, for frames that match their light.
struct Lights {
	Plane top, bottom, left, right;
};

// One side of a window, along its length: the lengths of the two corners it goes between, the parts at both ends that
// stay as they are, and how far it reaches inward.
struct Side {
	int startCorner, endCorner, keepStart, keepEnd, depth;
};

// A window that is smaller than the picture has its corners from far apart in the picture's light, with little or nothing
// between them to go from one to the other. This spreads the change over the whole side: each place along it is made as
// bright as the picture is at the same part of the way. `frame` has the side along its rows, at its first columns.
void SpreadLight(Plane& frame, const Plane& light, const Side& side, bool far) {
	constexpr int Fade = 24; // pixels of depth over which the change fades out
	const int     length = frame.height, art = light.height;

	std::vector<float> gains(static_cast<size_t>(light.width));
	int                band = 0;
	const auto         at   = [&](float place) {
		place           = std::clamp(place, 0.0f, static_cast<float>(art - 1));
		const int   low = static_cast<int>(place), high = std::min(low + 1, art - 1);
		const float part = place - static_cast<float>(low);
		return *light.At(band, low) * (1 - part) + *light.At(band, high) * part;
	};
	for (int i = side.keepStart + 1; i < length - side.keepEnd; ++i) {
		const float part = static_cast<float>(i - side.keepStart) / static_cast<float>(length - side.keepStart - side.keepEnd);
		for (band = 0; band < light.width; ++band) {
			const float wanted = at(static_cast<float>(side.keepStart) + part * static_cast<float>(art - side.keepStart - side.keepEnd));
			float       now;
			if (i < side.startCorner) now = at(static_cast<float>(i));
			else if (i >= length - side.endCorner) now = at(static_cast<float>(art - length + i));
			else {
				const float run = (static_cast<float>(i - side.startCorner) + 0.5f) / static_cast<float>(length - side.startCorner - side.endCorner);
				now             = at(static_cast<float>(side.startCorner)) * (1 - run) + at(static_cast<float>(art - side.endCorner)) * run;
			}
			// Not smoothed: where two corners meet, the brightness jumps and the gain has to jump with it.
			gains[static_cast<size_t>(band)] = std::clamp((wanted + 3) / (now + 3), 0.4f, 1.6f);
		}
		for (int d = 0; d < std::min(side.depth + Fade, frame.width / 2); ++d) {
			const float place  = std::clamp((static_cast<float>(d) + 0.5f) / Band - 0.5f, 0.0f, static_cast<float>(light.width - 1));
			const int   low    = static_cast<int>(place), high = std::min(low + 1, light.width - 1);
			const float gain   = gains[static_cast<size_t>(low)] + (gains[static_cast<size_t>(high)] - gains[static_cast<size_t>(low)]) * (place - static_cast<float>(low));
			const float weight = std::min(static_cast<float>(side.depth + Fade - d) / Fade, 1.0f);
			float*      pixel  = frame.At(far ? frame.width - 1 - d : d, i);
			for (int c = 0; c < 3; ++c) pixel[c] *= 1 + (gain - 1) * weight;
		}
	}
}

void SpreadLight(Plane& frame, const FrameStyle& style, const Lights& lights) {
	const int above = style.topFrame + 14, below = style.height - style.inside.bottom;
	const int sides = style.inside.left + 11;
	SpreadLight(frame, lights.left, { style.topCorner, style.bottomCorner, above, below, sides }, false);
	SpreadLight(frame, lights.right, { style.topCorner, style.bottomCorner, above, below, sides }, true);
	// The top and bottom are turned to be sides.
	Plane turned = Turn(frame);
	SpreadLight(turned, lights.top, { style.cornerWidth, style.cornerWidth, sides, sides, style.inside.top }, false);
	SpreadLight(turned, lights.bottom, { style.cornerWidth, style.cornerWidth, sides, sides, below }, true);
	frame = Turn(turned);
}

// Copies a part of a rail from the other side of the picture (see FrameMirror). The light is matched in thin bands of
// depth: at the corner to the corner that was there, and at the far end to the rail that goes on from it.
void Mirror(const Bitmap& picture, Bitmap& out, const FrameMirror& mirror) {
	constexpr int DepthBand = 4, Window = 48;
	const auto [left, top, right, bottom] = mirror.to;
	const int first = mirror.down ? left : top, depth = (mirror.down ? right : bottom) - first;
	const int start = mirror.down ? top : left, seam = mirror.down ? bottom : right;

	std::vector<float> own, other;
	const auto         median = [](std::vector<float>& values) {
		std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2), values.end());
		return values[values.size() / 2];
	};
	// How much brighter this side is than the other, over a window of the rail.
	const auto ratio = [&](int from, int lines, int along) {
		own.clear();
		other.clear();
		for (int d = from; d < from + lines; ++d) {
			for (int a = along; a < along + Window; ++a) {
				const int      x = mirror.down ? d : a, y = mirror.down ? a : d;
				const uint8_t *here = picture.At(x, y), *there = picture.At(picture.width - 1 - x, y);
				own.push_back(static_cast<float>(here[0] + here[1] + here[2]) / 3);
				other.push_back(static_cast<float>(there[0] + there[1] + there[2]) / 3);
			}
		}
		return (median(own) + 2) / (median(other) + 2);
	};
	std::vector<std::array<float, 2>> gains; // at the corner and at the far end, for each band
	for (int d = 0; d < depth; d += DepthBand) {
		const int lines = std::min(DepthBand, depth - d);
		gains.push_back({ ratio(first + d, lines, 0), ratio(first + d, lines, seam) });
	}

	for (int y = top; y < bottom; ++y) {
		for (int x = left; x < right; ++x) {
			const int   along = mirror.down ? y : x, line = (mirror.down ? x : y) - first;
			const float place = std::clamp((static_cast<float>(line) + 0.5f) / DepthBand - 0.5f, 0.0f, static_cast<float>(gains.size() - 1));
			const auto  low = static_cast<size_t>(place), high = std::min(low + 1, gains.size() - 1);
			const float part = place - static_cast<float>(low);
			const float t    = std::clamp(static_cast<float>(along - start) / static_cast<float>(std::max(seam - 1 - start, 1)), 0.0f, 1.0f);
			const float near = gains[low][0] * (1 - part) + gains[high][0] * part, far = gains[low][1] * (1 - part) + gains[high][1] * part;
			const float gain = near * (1 - t) + far * t;
			const uint8_t* from = picture.At(picture.width - 1 - x, y);
			for (int c = 0; c < 3; ++c) out.At(x, y)[c] = static_cast<uint8_t>(std::clamp(static_cast<float>(from[c]) * gain + 0.5f, 0.0f, 255.0f));
		}
	}
}

// A button on the top edge: in a slot that is put there, or in a corner slot of the style.
struct Button {
	int  middle;
	bool corner;
};

// Puts button slots into the top edge of a window (see FrameMount). `group` holds buttons that are closer to each other
// than separate slots can be, from left to right, so that they share one opening. The opening is made as bright as what
// it interrupts, row by row, and fades into it at both ends and at the bottom.
void Mount(Plane& frame, const Plane& art, const FrameMount& mount, std::span<const Button> group) {
	constexpr int Reach = 24, Overlap = 8, Near = 12, Fade = 12, BottomFade = 6;
	constexpr int Hidden = 28, Groove = 3; // under a button; from the end of the rail to the dark line beside it
	const Button &first = group.front(), &last = group.back();
	if (group.size() == 1 && first.corner) return;

	const int slot  = art.width - mount.x; // the middle of the slot that the pieces are taken from
	const int start = first.middle - (first.corner ? 0 : mount.half);
	const int end   = last.middle + (last.corner ? 0 : mount.half);

	// The column of the picture that goes to column x.
	const auto from = [&](int x) {
		if (x <= first.middle) return slot + (x - first.middle);
		if (x >= last.middle) return slot - (x - last.middle);
		size_t i = 1;
		while (group[i].middle < x) ++i;
		const int a = group[i - 1].middle, b = group[i].middle;
		// A divider: the end of the rail, mirrored, half way. Or the dark line beside that end, so nothing shows between.
		if (b - a >= mount.thin) return slot - mount.cap - std::abs(2 * x - a - b) / 2;
		const int near = std::min(x - a, b - x); // to the nearer button
		return near < Hidden ? slot - near : slot - mount.cap + Groove;
	};

	std::vector<float> values;
	const auto         median = [&values](auto value, int low, int high) {
		values.clear();
		for (int i = low; i < high; ++i) values.push_back(value(i));
		std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2), values.end());
		return values[values.size() / 2];
	};

	for (int y = 0; y < mount.rows; ++y) {
		const float low = std::min(static_cast<float>(mount.rows - y) / (BottomFade + 1), 1.0f);
		for (int c = 0; c < 3; ++c) {
			const auto rail  = [&](int x) { return frame.At(std::clamp(x, 0, frame.width - 1), y)[c]; };
			const auto piece = [&](int x) { return art.At(from(x), y)[c]; };
			// How much brighter the window is at an end than the piece that goes there.
			const auto gainAt = [&](const Button& button, int outer) {
				if (button.corner) {
					const auto own = [&](int i) { return art.At(slot + i, y)[c]; };
					return (median(rail, button.middle - Near, button.middle + Near) + 2) / (median(own, -Near, Near) + 2);
				}
				const bool left   = outer == start;
				const int  inward = left ? start : end - Reach;
				return (median(rail, outer - (left ? Reach : Overlap), outer + (left ? Overlap : Reach)) + 2) / (median(piece, inward, inward + Reach) + 2);
			};
			const float left = gainAt(first, start), right = gainAt(last, end);
			for (int x = start; x < end; ++x) {
				const float t      = static_cast<float>(x - start) / static_cast<float>(end - start - 1);
				const float gain   = std::clamp(left * (1 - t) + right * t, 0.6f, 1.5f);
				const float weight = std::min(static_cast<float>(std::min(x - start + 1, end - x)) / (Fade + 1), 1.0f) * low;
				float&      pixel  = frame.At(x, y)[c];
				pixel += (std::min(piece(x) * gain, 255.0f) - pixel) * weight;
			}
		}
	}
}

// Bends the moulding of the rail down around the buttons (see FrameCup). `buttons` go from left to right; those closer
// than separate cups can be share one, with a rib between them if there is room for it. The cup of a corner button reaches
// to the side of the window, so that the moulding comes down the side rail, round the button and on along the top. It
// takes the place of the corner ornament.
void Cup(Plane& frame, const Plane& art, const FrameStyle& style, std::span<const Button> buttons) {
	constexpr int   Under = 20, UnderFade = 8; // rows of the rail's shadow that go along, and over which they fade out
	constexpr int   SideRow = 200;             // where the side rails of the picture are read
	constexpr int   FlatRow = 8;               // the first row of the flat of the rail
	constexpr float Ridge = 16, Groove = 24;   // depths of the light line and the dark one of the moulding
	constexpr float Rib = 8, RibStep = 1.6f;   // half the width of a rib, and depth of the moulding for each pixel of it
	const FrameCup&   cup   = style.cup;
	const FrameMount& mount = style.mount;

	struct Tab {
		float left, right;
	};
	constexpr float Far       = 10'000; // beyond a side, for a cup that has no wall there
	constexpr int   CornerFade = 24;    // columns over which a cleared corner fades into what was there
	const bool      atLeft = buttons.front().corner && buttons.front().middle < frame.width / 2;
	const bool      atRight = buttons.back().corner && buttons.back().middle > frame.width / 2;
	std::vector<Tab>   tabs;
	std::vector<float> ribs;
	for (size_t first = 0, i = 1; i <= buttons.size(); ++i) {
		if (i < buttons.size() && buttons[i].middle - buttons[i - 1].middle < 2 * mount.half) {
			if (buttons[i].middle - buttons[i - 1].middle >= mount.thin) ribs.push_back(static_cast<float>(buttons[i - 1].middle + buttons[i].middle) / 2);
			continue;
		}
		tabs.push_back({ static_cast<float>(buttons[first].middle - cup.half), static_cast<float>(buttons[i - 1].middle + cup.half) });
		first = i;
	}
	if (atLeft) tabs.front().left = -Far;
	if (atRight) tabs.back().right = static_cast<float>(frame.width) + Far;

	// The distance from the edge of the rail with its cups, below zero on the rail. The two meet in a round turn.
	const auto distance = [&](float x, float y) {
		const float radius = static_cast<float>(cup.radius), fillet = static_cast<float>(cup.fillet);
		float       nearest = 1e6f;
		for (const Tab& tab : tabs) {
			const float qx = std::abs(x - (tab.left + tab.right) / 2) - ((tab.right - tab.left) / 2 - radius);
			const float qy = y - (static_cast<float>(cup.bottom) - radius);
			nearest        = std::min(nearest, std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - radius);
		}
		float strip = y - static_cast<float>(cup.inner);
		if (atLeft) strip = std::min(strip, x - static_cast<float>(cup.inner)); // the side rail
		if (atRight) strip = std::min(strip, static_cast<float>(frame.width) - x - static_cast<float>(cup.inner));
		return std::max(fillet, std::min(strip, nearest)) - std::hypot(std::max(fillet - strip, 0.0f), std::max(fillet - nearest, 0.0f));
	};

	const int rows = std::min(mount.rows, frame.height);
	Plane     rail = Crop(frame, 0, 0, frame.width, rows); // as it was, for the cross-section of the top
	// A corner with a button loses its ornament first: inside the outer bevel it becomes plain side rail, and beyond that
	// what is under the middle of the top rail.
	for (const bool right : { false, true }) {
		if (!(right ? atRight : atLeft)) continue;
		for (int y = cup.flat + 1; y < rows; ++y) {
			for (int i = cup.flat; i < style.cornerWidth; ++i) {
				const float* side   = art.At(right ? art.width - 1 - i : i, SideRow + y);
				const float* top    = art.At(art.width / 2 + (right ? -i : i), y);
				const float* from   = i < cup.inner ? side : top;
				const float  weight = std::min(static_cast<float>(style.cornerWidth - i) / CornerFade, 1.0f);
				float*       to     = frame.At(right ? frame.width - 1 - i : i, y);
				for (int c = 0; c < 4; ++c) {
					// In the inside, both rails cast their shadow.
					const float value = c == 3 && top[3] < 255 && side[3] < 255 ? std::max(top[3], side[3]) : from[c];
					to[c] += (value - to[c]) * weight;
					float& above = rail.At(right ? frame.width - 1 - i : i, y)[c]; // the corner is top rail here
					above += (top[c] - above) * weight;
				}
			}
		}
	}
	using Pixel      = std::array<float, 4>;                 // colors times alpha, so that the shadow blends right

	const auto sample = [](const Plane& plane, float depth, bool across, int row) {
		const int   low  = static_cast<int>(depth);
		const float part = depth - static_cast<float>(low);
		Pixel       out {};
		for (int i = 0; i < 2; ++i) {
			const float* p = across ? plane.At(low + i, row) : plane.At(plane.width - 1 - low - i, row);
			const float  w = i == 0 ? 1 - part : part;
			for (int c = 0; c < 3; ++c) out[static_cast<size_t>(c)] += p[c] * p[3] / 255 * w;
			out[3] += p[3] * w;
		}
		return out;
	};
	const auto down = [&](int x, float depth) { // a column of the rail as it was
		const int   low  = static_cast<int>(depth);
		const float part = depth - static_cast<float>(low);
		Pixel       out {};
		for (int i = 0; i < 2; ++i) {
			const float* p = rail.At(x, std::min(low + i, rows - 1));
			const float  w = i == 0 ? 1 - part : part;
			for (int c = 0; c < 3; ++c) out[static_cast<size_t>(c)] += p[c] * p[3] / 255 * w;
			out[3] += p[3] * w;
		}
		return out;
	};
	const auto mix = [](const Pixel& a, const Pixel& b, float part) {
		Pixel out {};
		for (size_t c = 0; c < 4; ++c) out[c] = a[c] + (b[c] - a[c]) * part;
		return out;
	};

	// The light and the alpha of the straight rail by depth, to shade what a cup casts its shadow on.
	std::array<std::vector<float>, 2> straight;
	std::vector<float>                values;
	for (int y = 0; y <= cup.inner + Under; ++y) {
		for (size_t i = 0; i < 2; ++i) {
			values.clear();
			for (int x = style.cornerWidth; x < art.width - style.cornerWidth; ++x) {
				const float* p = art.At(x, y);
				values.push_back(i == 0 ? (p[0] + p[1] + p[2]) / 3 : p[3]);
			}
			std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2), values.end());
			straight[i].push_back(values[values.size() / 2]);
		}
	}

	const float reach = static_cast<float>(cup.fillet + 6);
	const int   from  = std::max(static_cast<int>(tabs.front().left - reach), atLeft ? cup.flat : 0);
	const int   to    = std::min(static_cast<int>(tabs.back().right + reach) + 1, frame.width - (atRight ? cup.flat : 0));
	for (int y = cup.flat + 1; y < rows; ++y) {
		for (int x = from; x < to; ++x) {
			const float cx = static_cast<float>(x) + 0.5f, cy = static_cast<float>(y) + 0.5f;
			float       beyond = 1e6f; // past the sides of the nearest cup
			for (const Tab& tab : tabs) beyond = std::min(beyond, std::max({ tab.left - cx, cx - tab.right, 0.0f }));

			const float raw   = static_cast<float>(cup.inner) + distance(cx, cy) - 0.5f; // depth into the rail's cross-section
			// Inside the cup, the few rows of the flat of the rail repeat, up and down in turn, each time from further along.
			float depth = raw;
			int   along = x;
			if (raw < static_cast<float>(cup.flat)) {
				const float rowsOfFlat = static_cast<float>(cup.flat - FlatRow), into = cy - static_cast<float>(cup.flat); // by rows, so that damage is not drawn out
				const int   time = static_cast<int>(into / rowsOfFlat);
				const float step = std::fmod(into, rowsOfFlat);
				depth            = time % 2 == 0 ? static_cast<float>(cup.flat) - step : static_cast<float>(FlatRow) + step;
				const int between = frame.width - 2 * style.cornerWidth;
				if (time > 0 && between > 0) along = style.cornerWidth + (((x - style.cornerWidth + time * 67) % between) + between) % between;
			}
			depth = std::clamp(depth, 0.0f, static_cast<float>(cup.inner + Under));
			const float weight = std::clamp((static_cast<float>(cup.inner + Under) - depth) / UnderFade, 0.0f, 1.0f) * std::clamp((reach - beyond) / 6, 0.0f, 1.0f);
			if (weight <= 0) continue;

			// Where the moulding runs down, it is lit as the side rails are.
			const float gx = distance(cx + 0.5f, cy) - distance(cx - 0.5f, cy), gy = distance(cx, cy + 0.5f) - distance(cx, cy - 0.5f);
			// Past the inner edge the side rails have the dark inside, so there the shadow is that of the top.
			const float sideways = gx * gx / std::max(gx * gx + gy * gy, 1e-6f) * std::clamp((static_cast<float>(cup.inner) - depth) / 6, 0.0f, 1.0f)
			    * std::clamp((raw - static_cast<float>(cup.flat - 4)) / 4, 0.0f, 1.0f);
			Pixel       mould    = mix(down(along, depth), sample(art, depth, gx > 0, SideRow + y), sideways);

			for (const float rib : ribs) {
				const float off = std::abs(cx - rib);
				if (off >= Rib) continue;
				const float part = std::clamp((Rib - off) / 2, 0.0f, 1.0f) * std::clamp((cy - Ridge) / 6, 0.0f, 1.0f) * std::clamp((Groove - raw) / 4, 0.0f, 1.0f);
				mould            = mix(mould, sample(art, Ridge + off * RibStep, cx > rib, SideRow + y), part);
			}

			float*      pixel = frame.At(x, y);
			const Pixel old { pixel[0] * pixel[3] / 255, pixel[1] * pixel[3] / 255, pixel[2] * pixel[3] / 255, pixel[3] };
			// Off the rail nothing is painted: what is there gets the shadow that it does not have from the straight rail yet.
			// Next to a corner button the side rail is as near as the top, and its edge is off the rail already where the inside
			// begins, or the top rail's cross-section would draw a light line there.
			const bool corner = (atLeft && cx < tabs.front().right + reach) || (atRight && cx > tabs.back().left - reach);
			const bool edge   = corner && y >= style.inside.top && raw >= static_cast<float>(cup.inner) - 1;
			// Where the straight picture is opaque at this depth, as in a title band, it has no shadow to give. Taking its alpha
			// would paint the inside black.
			if (raw > static_cast<float>(cup.inner) || edge) {
				int        near   = y;
				if (atLeft) near = std::min(near, x);
				if (atRight) near = std::min(near, frame.width - 1 - x);
				const auto  at    = static_cast<size_t>(depth), here = static_cast<size_t>(std::min(near, cup.inner + Under));
				const float less  = std::min((straight[0][at] + 1) / (straight[0][here] + 1), 1.0f);
				const float alpha = straight[1][at] >= 254 ? old[3] : std::max(old[3], straight[1][at]);
				for (size_t c = 0; c < 3; ++c) mould[c] = pixel[c] * less * alpha / 255;
				mould[3] = alpha;
			}
			const Pixel now = mix(old, mould, weight);
			for (int c = 0; c < 3; ++c) pixel[c] = now[3] > 0 ? std::min(now[static_cast<size_t>(c)] * 255 / now[3], 255.0f) : 0.0f;
			pixel[3] = now[3];
		}
	}
}

// All the buttons of a window from left to right: the slots that are asked for, and the corner slots of the style.
auto Buttons(const FrameStyle& style, int width, std::span<const int> slots) -> std::vector<Button> {
	std::vector<Button> buttons;
	for (const int middle : slots) buttons.push_back({ middle, false });
	for (const FrameSlot& slot : style.slots) buttons.push_back({ slot.right ? width - slot.x : slot.x, true });
	std::sort(buttons.begin(), buttons.end(), [](const Button& a, const Button& b) { return a.middle < b.middle; });
	return buttons;
}

auto ToBitmap(const Plane& plane) -> Bitmap {
	Bitmap bitmap(plane.width, plane.height);
	for (int y = 0; y < plane.height; ++y) {
		for (int x = 0; x < plane.width; ++x) {
			for (int c = 0; c < 4; ++c) bitmap.At(x, y)[c] = c < plane.channels ? static_cast<uint8_t>(std::clamp(plane.At(x, y)[c] + 0.5f, 0.0f, 255.0f)) : 255;
		}
	}
	return bitmap;
}

constexpr int StonePiece = 192; // columns and rows of one piece of background

}

struct FrameArt::Parts {
	Split              layers;
	Plane              stone; // the part of the background that the falloff does not reach, around zero
	std::array<float, 3> mean {};
	std::vector<float> fromLeft, fromRight, fromBottom;
	Lights             lights; // for frames that match their light
	std::unique_ptr<Edge> top, bottom, left, right;

	auto Background(int width, int height, Random& random) const -> Plane {
		// Stone quilted in rows as high as the source allows, and the rows quilted onto each other.
		constexpr int Overlap = StonePiece / 4;
		Plane         out(width, height + StonePiece, 3);
		for (int y = 0; y < height; y += StonePiece - Overlap) {
			const int   start = random.Below(stone.height - StonePiece + 1);
			const Plane part  = Quilt(Crop(stone, 0, start, stone.width, StonePiece), width, StonePiece, random, false);
			for (int row = 0; row < StonePiece; ++row) {
				for (int x = 0; x < width; ++x) {
					for (int c = 0; c < 3; ++c) out.At(x, y + row)[c] = y > 0 && row < Overlap ? Fade(out.At(x, y + row)[c], part.At(x, row)[c], row, Overlap) : part.At(x, row)[c];
				}
			}
		}

		const auto reach = [](const std::vector<float>& factor, int distance) { return distance < static_cast<int>(factor.size()) ? factor[static_cast<size_t>(distance)] : 1.0f; };
		Plane      result(width, height, 3);
		for (int y = 0; y < height; ++y) {
			const float low = reach(fromBottom, height - 1 - y);
			for (int x = 0; x < width; ++x) {
				const float shade = std::min(reach(fromLeft, x), reach(fromRight, width - 1 - x)) * low;
				for (int c = 0; c < 3; ++c) result.At(x, y)[c] = std::clamp((out.At(x, y)[c] + mean[static_cast<size_t>(c)]) * shade, 0.0f, 255.0f);
			}
		}
		return result;
	}
};

FrameArt::FrameArt(const FrameStyle& style) : style_(style) {}
FrameArt::~FrameArt() = default;

auto FrameArt::Load(const Bitmap& picture) -> bool {
	parts_.reset();
	const int W = style_.width, H = style_.height;
	if (picture.width != W || picture.height != H || picture.pixels.size() != static_cast<size_t>(W) * static_cast<size_t>(H) * 4) return false;
	auto parts = std::make_unique<Parts>();
	const bool painted = !style_.patches.empty() || !style_.mirrors.empty();
	Bitmap     patched;
	if (painted) {
		patched = picture;
		for (const FrameMirror& mirror : style_.mirrors) Mirror(picture, patched, mirror);
		for (const FramePatch& patch : style_.patches) {
			const auto [left, top, right, bottom] = patch.to;
			for (int y = top; y < bottom; ++y) std::copy_n(picture.At(left, y + patch.down), static_cast<size_t>(right - left) * 4, patched.At(left, y));
		}
	}
	if (!TakeApart(painted ? patched : picture, style_, parts->layers)) return false;

	const int corner = style_.cornerWidth, topCorner = style_.topCorner, bottomCorner = style_.bottomCorner;
	const int topDepth = style_.topDepth, sideDepth = style_.sideDepth, bottomDepth = style_.bottomDepth;
	const float  period = style_.period;
	const bool   light  = style_.matchLight;
	const Plane& art    = parts->layers.border;
	const int    across = W - 2 * corner;
	const int    along  = H - topCorner - bottomCorner;
	// Every run is turned or flipped so that row 0 is outside. Flipping back keeps the light of each bevel.
	parts->top    = std::make_unique<Edge>(Crop(art, corner, 0, across, topDepth), false, style_.topFrame, 160, period, light);
	parts->bottom = std::make_unique<Edge>(FlipRows(Crop(art, corner, H - bottomDepth, across, bottomDepth)), true, 0, 160, period, light);
	parts->left   = std::make_unique<Edge>(Turn(Crop(art, 0, topCorner, sideDepth, along)), false, 0, 96, period, light);
	parts->right  = std::make_unique<Edge>(Turn(FlipColumns(Crop(art, W - sideDepth, topCorner, sideDepth, along))), true, 0, 96, period, light);

	parts->top->CutMarks(Crop(art, 0, 0, W, topDepth), style_.topMarks);
	parts->bottom->CutMarks(FlipRows(Crop(art, 0, H - bottomDepth, W, bottomDepth)), style_.bottomMarks);
	parts->left->CutMarks(Turn(Crop(art, 0, 0, sideDepth, H)), style_.leftMarks);
	parts->right->CutMarks(Turn(FlipColumns(Crop(art, W - sideDepth, 0, sideDepth, H))), style_.rightMarks);
	const std::array<const Edge*, 4> edges { parts->top.get(), parts->bottom.get(), parts->left.get(), parts->right.get() };
	for (Edge* edge : { parts->top.get(), parts->bottom.get(), parts->left.get(), parts->right.get() }) edge->Borrow(edges);

	// The background, from the middle of the stone.
	const Plane& stone = parts->layers.stone;
	const int    under = style_.inside.top; // the rows below are measured from the top of the inside
	const FrameRect from = style_.sample.right > 0 ? style_.sample : FrameRect { 200, under + 7, 1040, under + 247 };
	parts->stone         = Crop(stone, from.left, from.top, from.right - from.left, from.bottom - from.top);
	// The rows that show how bright the stone is in the middle.
	const bool sampled = style_.sample.right > 0;
	const int  first = sampled ? from.top : under + 57, last = sampled ? from.bottom : under + 257;
	for (size_t i = 0; i < parts->stone.values.size(); ++i) parts->mean[i % 3] += parts->stone.values[i];
	for (float& value : parts->mean) value /= static_cast<float>(parts->stone.width * parts->stone.height);
	for (size_t i = 0; i < parts->stone.values.size(); ++i) parts->stone.values[i] -= parts->mean[i % 3];

	// The stone gets darker toward the sides and the bottom.
	const auto brightness = [&](int x, int y) { return (stone.At(x, y)[0] + stone.At(x, y)[1] + stone.At(x, y)[2]) / 3; };
	std::vector<float> columns(static_cast<size_t>(W)), rows(static_cast<size_t>(H));
	for (int x = 0; x < W; ++x) {
		for (int y = first; y < last; ++y) columns[static_cast<size_t>(x)] += brightness(x, y) / static_cast<float>(last - first);
	}
	for (int y = 0; y < H; ++y) {
		for (int x = 400; x < 850; ++x) rows[static_cast<size_t>(y)] += brightness(x, y) / 450;
	}
	const std::vector<float> middle(columns.begin() + 400, columns.begin() + 850);
	const std::vector<float> upper(rows.begin() + first, rows.begin() + (sampled ? last : under + 207));
	parts->fromLeft   = Falloff(columns, middle, sampled);
	parts->fromRight  = Falloff({ columns.rbegin(), columns.rend() }, middle, sampled);
	parts->fromBottom = Falloff({ rows.rbegin(), rows.rend() }, upper, sampled);

	if (light) {
		const Plane turned = Turn(art);
		parts->lights      = { RailLight(turned, style_.topFrame, false), RailLight(turned, H - 1 - style_.inside.bottom, true), RailLight(art, style_.inside.left, false),
			                   RailLight(art, W - 1 - style_.inside.right, true) };
	}

	parts_ = std::move(parts);
	return true;
}

auto FrameArt::FirstSlot() const -> int {
	for (const FrameSlot& slot : style_.slots) {
		if (!slot.right) return slot.x + style_.mount.beside;
	}
	if (style_.cup.inner > 0) return style_.cup.clear + style_.cup.half + style_.cup.fillet;
	return style_.cornerWidth;
}

auto FrameArt::LastSlot(int width) const -> int {
	for (const FrameSlot& slot : style_.slots) {
		if (slot.right) return width - slot.x - style_.mount.beside;
	}
	if (style_.cup.inner > 0) return width - FirstSlot();
	return width - style_.cornerWidth;
}

auto FrameArt::SlotsFit(int width, std::span<const int> slots) const -> bool {
	if (slots.empty()) return true;
	if (style_.mount.half <= 0) return false;
	for (const int middle : slots) {
		if (middle < FirstSlot() || middle > LastSlot(width)) return false;
	}
	std::vector<int> sorted(slots.begin(), slots.end());
	std::sort(sorted.begin(), sorted.end());
	for (size_t i = 1; i < sorted.size(); ++i) {
		if (sorted[i] - sorted[i - 1] < style_.mount.beside) return false;
	}
	return true;
}

auto FrameArt::Build(int width, int height, uint32_t seed, std::span<const int> slots) const -> Bitmap {
	if (!parts_ || width < MinWidth() || height < MinHeight() || width > MaxSide || height > MaxSide || !SlotsFit(width, slots)) return {};
	const Parts& parts = *parts_;
	const Plane& art   = parts.layers.border;
	Random       random(seed);

	const int corner = style_.cornerWidth, top = style_.topCorner, bottom = style_.bottomCorner;
	const int artWidth = style_.width, artHeight = style_.height;

	Plane     frame(width, height, 4);
	const int across = width - 2 * corner;
	const int along  = height - top - bottom;
	Paste(frame, parts.top->Build(across, random), corner, 0);
	Paste(frame, FlipRows(parts.bottom->Build(across, random)), corner, height - style_.bottomDepth);
	// A window as low as the corners has no sides between them. Its top corners reach under the bottom ones.
	if (along > 0) {
		Paste(frame, Turn(parts.left->Build(along, random)), 0, top);
		Paste(frame, FlipColumns(Turn(parts.right->Build(along, random))), width - style_.sideDepth, top);
	}

	Paste(frame, Crop(art, 0, 0, corner, top), 0, 0);
	Paste(frame, Crop(art, artWidth - corner, 0, corner, top), width - corner, 0);
	Paste(frame, Crop(art, 0, artHeight - bottom, corner, bottom), 0, height - bottom);
	Paste(frame, Crop(art, artWidth - corner, artHeight - bottom, corner, bottom), width - corner, height - bottom);

	if (style_.matchLight) SpreadLight(frame, style_, parts.lights);
	// A cup is also drawn for a corner slot, which the other kind of slot has in its picture.
	if (!slots.empty() || (style_.cup.inner > 0 && !style_.slots.empty())) {
		// Buttons that are too close for slots of their own are one group.
		const std::vector<Button> buttons = Buttons(style_, width, slots);
		if (style_.cup.inner > 0) {
			Cup(frame, art, style_, buttons);
		} else {
			for (size_t first = 0, i = 1; i <= buttons.size(); ++i) {
				if (i < buttons.size() && buttons[i].middle - buttons[i - 1].middle < 2 * style_.mount.half) continue;
				Mount(frame, art, style_.mount, std::span { buttons }.subspan(first, i - first));
				first = i;
			}
		}
	}

	Plane out = parts.Background(width, height, random);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			const float* over  = frame.At(x, y);
			const float  alpha = over[3] / 255;
			for (int c = 0; c < 3; ++c) out.At(x, y)[c] = over[c] * alpha + out.At(x, y)[c] * (1 - alpha);
		}
	}
	return ToBitmap(out);
}

auto FrameArt::Stone() const -> Bitmap { return parts_ ? ToBitmap(parts_->layers.stone) : Bitmap {}; }
auto FrameArt::Border() const -> Bitmap { return parts_ ? ToBitmap(parts_->layers.border) : Bitmap {}; }

}
