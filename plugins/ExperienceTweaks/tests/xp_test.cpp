#include "../src/settings.hpp"

#include <cmath>
#include <cstdio>

namespace {

int Failed = 0;

void Check(bool ok, const char* what) {
	if (ok) return;
	std::printf("FAIL: %s\n", what);
	++Failed;
}

auto Near(double a, double b) -> bool { return std::abs(a - b) < 1e-9; }

}

int main() {
	using xp::Curve;

	for (const auto curve : { Curve::Linear, Curve::Exponential, Curve::Ease }) {
		const xp::CurveShape shape { .curve = curve, .start = 70, .endPercent = 10, .timing = -3, .sharpness = 25 };
		Check(Near(xp::Ratio(shape, 69), 1.0), "100% before the start level");
		Check(xp::Ratio(shape, 70) < 1.0, "the start level is the first with less");
		Check(Near(xp::Ratio(shape, 98), 0.10), "the end value on the last level");
		double previous = 1.0;
		for (int level = 70; level <= 98; ++level) {
			Check(xp::Ratio(shape, level) <= previous, "never goes up");
			previous = xp::Ratio(shape, level);
		}
	}

	const xp::CurveShape linear { .curve = Curve::Linear, .start = 70, .endPercent = 10 };
	Check(Near(xp::Ratio({ .curve = Curve::Linear, .start = 71, .endPercent = 10 }, 84), 0.55), "halfway of a linear curve");

	// Every curve, at the strongest settings, stays between 100% and the end value and has started to drop by the middle.
	for (const auto curve : { Curve::Linear, Curve::Exponential, Curve::Ease }) {
		for (const int timing : { -settings::MaxTiming, 0, settings::MaxTiming }) {
			for (const int start : { 2, 70, 98 }) {
				const xp::CurveShape shape { .curve = curve, .start = start, .endPercent = 5, .timing = timing, .sharpness = settings::MaxSharpness };
				Check(Near(xp::Ratio(shape, 98), 0.05), "ends at the end value");
				if (start == 70) Check(xp::Ratio(shape, 84) < 0.97, "a visible drop halfway");
			}
		}
	}
	Check(xp::SampleRange(70, 98).front() == 70 && xp::SampleRange(70, 98).back() == 98 && xp::SampleRange(70, 98).size() == 10, "sample levels");
	Check(xp::SampleRange(96, 98) == std::vector<int>({ 96, 97, 98 }), "few sample levels");
	Check(xp::SampleRange(1, 10, 5) == std::vector<int>({ 1, 3, 6, 8, 10 }), "five samples");
	Check(Near(xp::Ratio({ .curve = Curve::Linear, .endPercent = 10 }, 119, 120), 0.10), "the curve ends at the max level of the game");
	Check(Near(xp::Ratio({ .curve = Curve::None }, 98), 1.0), "no falloff");
	Check(xp::Ratio({ .curve = Curve::Exponential, .timing = -5 }, 80) < xp::Ratio({ .curve = Curve::Exponential, .timing = 5 }, 80), "early drops first");

	Check(Near(xp::VanillaLevelGap(20, 20), 1.0), "same level");
	Check(Near(xp::VanillaLevelGap(20, 26), 207 / 256.0), "six levels apart");
	Check(Near(xp::VanillaLevelGap(80, 40), 13 / 256.0), "far below");
	Check(Near(xp::VanillaLevelGap(40, 50), 0.8), "far above");

	const xp::Gaps gaps {
		.lower  = { .shape = { .curve = Curve::Linear, .start = 1, .endPercent = 0 }, .end = 10 },
		.higher = { .shape = { .curve = Curve::None }, .end = 20 },
	};
	Check(Near(xp::GapShare(gaps, 50, 50), 1.0), "same level is full");
	Check(Near(xp::GapShare(gaps, 50, 45), 0.5), "halfway down");
	Check(Near(xp::GapShare(gaps, 50, 30), 0.0), "past the end stays at the end");
	Check(Near(xp::GapShare(gaps, 50, 80), 1.0), "no falloff above");
	Check(Near(xp::GapShare({}, 50, 40), 13 / 256.0) && Near(xp::GapShare({}, 40, 50), 0.8), "vanilla by default");
	Check(Near(xp::GapShare({ .lower = { .shape = { .curve = Curve::Linear, .start = 8, .endPercent = 20 }, .end = 3 } }, 50, 42), 0.2), "an end before the start");
	Check(xp::Ratio({ .curve = Curve::Linear, .start = 1 }, 1) < 1.0, "the falloff can start at the first level");

	// Vanilla settings change nothing, whatever the kill is.
	Check(Near(xp::Factor(0, {}, {}, { .playerLevel = 90, .monsterLevel = 40, .vanillaRatio = 0.06 }), 1.0), "vanilla");
	// The factor cancels the game's own penalties, which leaves the wanted share.
	const xp::Kill kill { .playerLevel = 90, .monsterLevel = 80, .vanillaRatio = 61.0 / 1024 };
	const double   game = kill.vanillaRatio * xp::VanillaLevelGap(90, 80);
	Check(Near(xp::Factor(0, { .curve = Curve::None }, { .lower = { .shape = { .curve = Curve::None } } }, kill) * game, 1.0), "no penalties at all");
	Check(Near(xp::Factor(10, {}, {}, kill), 2.0), "2x");

	Check(xp::Scale(100, 2.5) == 250, "scale");
	Check(xp::Scale(100, 0.0) == 0, "0x");
	Check(xp::Scale(1, 0.01) == 1, "at least 1");
	Check(xp::Scale(2'000'000'000, 100.0) == INT32_MAX / 2, "limit");

	settings::Values values;
	values.extraTenths      = 15;
	values.shape            = { .curve = Curve::Ease, .start = 60, .endPercent = 20, .timing = -4, .sharpness = 23 };
	values.gaps.lower       = { .shape = { .curve = Curve::Exponential, .start = 1, .endPercent = 3, .timing = -10 }, .end = 12 };
	values.gaps.higher      = { .shape = { .curve = Curve::Linear, .start = 3, .endPercent = 40 }, .end = 25 };
	values.logKills         = true;
	Check(settings::Parse(settings::Format(values)) == values, "round trip");
	Check(settings::Parse("") == settings::Values {}, "empty file");
	Check(settings::Values {}.IsVanilla(), "defaults are vanilla");

	Check(settings::FormatMultiplier(-10) == "0.0x", "multiplier text");
	Check(settings::FormatShare(0.059) == "5.9%", "small share");
	Check(settings::FormatShare(0.55) == "55%", "large share");
	Check(settings::FormatShare(0.9996) == "99%", "almost full");
	Check(settings::FormatTiming(-3) == "Early 3", "timing text");

	return Failed == 0 ? 0 : 1;
}
