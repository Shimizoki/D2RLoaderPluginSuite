// The experience math. Pure C++, so tests can use it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace xp {

// The max level of the stock game. A mod can have a different one, see kills::MaxLevel.
inline constexpr int DefaultMaxLevel = 99;

enum class Curve { Vanilla, None, Linear, Exponential, Ease };

struct CurveShape {
	Curve curve      = Curve::Vanilla;
	int   start      = 70; // the first level, or level difference, with less than 100%
	int   endPercent = 5;  // at the end of the curve
	int   timing     = 0;  // Exponential: below 0 drops early, above 0 drops late
	int   sharpness  = 20; // Ease: in tenths, 10 is a straight line

	auto operator==(const CurveShape&) const -> bool = default;
};

// The share of XP that is left at `at`, 0 to 1, on a curve that ends at `last`. 1 for Curve::Vanilla: the game has its own.
inline auto Share(const CurveShape& shape, int at, int last) -> double {
	if (shape.curve == Curve::None || shape.curve == Curve::Vanilla || at < shape.start) return 1.0;
	const int    from = shape.start - 1; // the last one at 100%
	const double t    = std::clamp(static_cast<double>(at - from) / std::max(1, last - from), 0.0, 1.0);
	double       y    = t;
	if (shape.curve == Curve::Exponential && shape.timing != 0) {
		const double k = shape.timing * 0.3; // a larger k is flat for most of the way, then a cliff
		y              = std::expm1(k * t) / std::expm1(k);
	} else if (shape.curve == Curve::Ease) {
		const double p     = shape.sharpness / 10.0;
		const double rise  = std::pow(t, p);
		const double other = std::pow(1.0 - t, p);
		y                  = rise / (rise + other);
	}
	return 1.0 + (shape.endPercent / 100.0 - 1.0) * y;
}

// The share that a character of this level keeps. Not for Curve::Vanilla: that is the game's table.
// The curve ends at the last level that still gains XP.
inline auto Ratio(const CurveShape& shape, int level, int maxLevel = DefaultMaxLevel) -> double { return Share(shape, level, maxLevel - 1); }

// The curve for monsters on one side of the player's level. shape.start and end are level differences.
struct GapSide {
	CurveShape shape { .start = 6 };
	int        end = 10; // further away keeps the share of this difference

	auto operator==(const GapSide&) const -> bool = default;
};

struct Gaps {
	GapSide lower;
	GapSide higher { .end = 20 };

	auto operator==(const Gaps&) const -> bool = default;
};

// Up to `count` numbers, evenly from first to last, for the preview of the panel.
inline auto SampleRange(int first, int last, int count = 10) -> std::vector<int> {
	std::vector<int> samples;
	const int        span = std::max(0, last - first);
	for (int i = 0; i < count; ++i) {
		const int sample = first + (i * span + (count - 1) / 2) / std::max(1, count - 1);
		if (samples.empty() || samples.back() != sample) samples.push_back(sample);
	}
	return samples;
}

// The share that the game itself keeps because the monster and the player have different levels.
// From community documentation of the game's formula, not from the running game.
inline auto VanillaLevelGap(int playerLevel, int monsterLevel) -> double {
	// In 256ths, for a difference of 0 to 10 or more.
	static constexpr int Table[] { 256, 256, 256, 256, 256, 256, 207, 159, 110, 61, 13 };
	if (playerLevel >= 25 && monsterLevel > playerLevel) return static_cast<double>(playerLevel) / monsterLevel;
	return Table[std::min(10, std::abs(monsterLevel - playerLevel))] / 256.0;
}

// The share that is left because of the level difference, with the settings.
inline auto GapShare(const Gaps& gaps, int playerLevel, int monsterLevel) -> double {
	const GapSide& side = monsterLevel < playerLevel ? gaps.lower : gaps.higher;
	if (side.shape.curve == Curve::Vanilla) return VanillaLevelGap(playerLevel, monsterLevel);
	return Share(side.shape, std::abs(monsterLevel - playerLevel), std::max(side.end, side.shape.start));
}

struct Kill {
	int    playerLevel  = 1;
	int    monsterLevel = 1;
	double vanillaRatio = 1.0; // of the game's table at playerLevel, 0 if not known
	int    maxLevel     = DefaultMaxLevel;
};

// What to multiply the XP of a monster with, so that the game's own penalties then give the wanted result.
inline auto Factor(int extraTenths, const CurveShape& shape, const Gaps& gaps, const Kill& kill) -> double {
	double factor = std::max(0, 10 + extraTenths) / 10.0;
	if (shape.curve != Curve::Vanilla && kill.vanillaRatio > 0.0) factor *= Ratio(shape, kill.playerLevel, kill.maxLevel) / kill.vanillaRatio;
	const double game = VanillaLevelGap(kill.playerLevel, kill.monsterLevel);
	if (game > 0.0) factor *= GapShare(gaps, kill.playerLevel, kill.monsterLevel) / game;
	return factor;
}

// The new XP of a monster. It stays well inside the game's 32-bit values.
inline auto Scale(int32_t base, double factor) -> int32_t {
	constexpr double Limit = INT32_MAX / 2;
	if (base <= 0 || factor <= 0.0) return base <= 0 ? base : 0;
	return static_cast<int32_t>(std::clamp(std::round(base * factor), 1.0, Limit));
}

}
