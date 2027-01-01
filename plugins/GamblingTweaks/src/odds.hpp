// The rules of Gambling Tweaks. Pure C++, so the tests can use them directly.
#pragma once

#include <cstddef>
#include <optional>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace odds {

// Chances are in hundredths of a percent: 10000 = every time.
inline constexpr int Certain = 10000;

struct Chances {
	int unique = 5;    // 0.05%
	int set    = 10;   // 0.1%
	int rare   = 1000; // 10%

	auto operator==(const Chances&) const -> bool = default;
};

// The quality numbers of the game.
enum Quality : uint32_t { Magic = 4, Set = 5, Rare = 6, Unique = 7 };

// How much of a Magic Find value counts. A factor of 0 means no reduction.
inline auto Effective(int magicFind, int factor) -> double {
	if (magicFind <= 0) return 0;
	return factor <= 0 ? magicFind : static_cast<double>(magicFind) * factor / (magicFind + factor);
}

struct Factors {
	int unique = 250, set = 500, rare = 600; // of the game
};

inline auto WithMagicFind(const Chances& base, int magicFind, const Factors& factors) -> Chances {
	const auto boost = [magicFind](int chance, int factor) {
		return std::min(Certain, static_cast<int>(std::lround(chance * (100.0 + Effective(magicFind, factor)) / 100.0)));
	};
	return { boost(base.unique, factors.unique), boost(base.set, factors.set), boost(base.rare, factors.rare) };
}

// "roll" is from 0 to 9999. Unique is taken first, then set, then rare. The rest is magic.
inline auto Pick(const Chances& chances, int roll) -> Quality {
	if (roll < chances.unique) return Unique;
	if (roll < chances.unique + chances.set) return Set;
	if (roll < chances.unique + chances.set + chances.rare) return Rare;
	return Magic;
}

// The stops of a chance slider: 0.05% steps up to 1%, 0.25% steps up to 10%, then 1% steps.
inline constexpr int ChanceStops = 20 + 36 + 90 + 1;

inline constexpr auto ChanceAt(int stop) -> int {
	stop = std::clamp(stop, 0, ChanceStops - 1);
	if (stop <= 20) return stop * 5;
	if (stop <= 56) return 100 + (stop - 20) * 25;
	return 1000 + (stop - 56) * 100;
}

// The last stop that is not above this chance.
inline constexpr auto StopOf(int chance) -> int {
	int stop = 0;
	while (stop + 1 < ChanceStops && ChanceAt(stop + 1) <= chance) ++stop;
	return stop;
}

// The game gambles from 5 levels below the player to 4 above.
inline constexpr int VanillaMinOffset = -5;
inline constexpr int VanillaMaxOffset = 4;

// "roll" is any number. The two offsets can be in either order.
inline auto ItemLevel(int playerLevel, int minOffset, int maxOffset, uint32_t roll) -> int {
	const int low  = std::min(minOffset, maxOffset);
	const int high = std::max(minOffset, maxOffset);
	return std::clamp(playerLevel + low + static_cast<int>(roll % static_cast<uint32_t>(high - low + 1)), 1, 99);
}

// The percent of the price at this level: a straight line from level 1 to level 99.
inline auto LevelPercent(int level, int atFirst, int atLast) -> double {
	return atFirst + (atLast - atFirst) * (std::clamp(level, 1, 99) - 1) / 98.0;
}

inline auto Price(int native, int itemPercent, double levelPercent) -> int {
	if (native <= 0) return native;
	const double price = native * (itemPercent / 100.0) * (levelPercent / 100.0);
	return static_cast<int>(std::clamp(std::llround(price), 1LL, 2'000'000'000LL));
}

struct PoolItem {
	int32_t row;   // of the items table
	int     level; // from this level on the game can offer it
};

// The gamble pool is a list of item rows, and limits[level] is how many of its first entries the game can offer at that
// level. Each new item goes to the end of the part for its level.
inline void AddToPool(std::vector<int32_t>& pool, std::span<uint32_t, 100> limits, std::vector<PoolItem> added) {
	std::stable_sort(added.begin(), added.end(), [](const PoolItem& a, const PoolItem& b) { return a.level < b.level; });
	for (const auto& item : added) {
		const int level = std::clamp(item.level, 1, 99);
		pool.insert(pool.begin() + std::min<size_t>(limits[static_cast<size_t>(level)], pool.size()), item.row);
		for (size_t l = static_cast<size_t>(level); l < limits.size(); ++l) ++limits[l];
	}
}

// ---- exceptional and elite ----

// The settings multiply the odds of a tier, not its chance: the share of the tier is multiplied, and the three shares
// are made 100% again. So 2x elite doubles elite against normal and against exceptional.
enum class Tier { Normal, Exceptional, Elite };

// The settings are in tenths: 0 = never, 10 = 1.0x, 1000 = 100x, then always. The same range and steps as the odds of
// Drop Tweaks.
inline constexpr int Never     = 0;
inline constexpr int MaxTenths = 1000;
inline constexpr int Always    = 1010;

// The stops of the sliders: fine steps at the low end, coarse ones at the high end, then Always.
struct TierSteps {
	int upTo, step;
};
inline constexpr TierSteps TierScale[] { { 50, 1 }, { 100, 5 }, { 200, 10 }, { MaxTenths, 50 } }; // to 5x, 10x, 20x, 100x

inline constexpr auto AlwaysStop() -> int {
	int stops = 0, from = Never;
	for (const auto& part : TierScale) {
		stops += (part.upTo - from) / part.step;
		from = part.upTo;
	}
	return stops + 1;
}

// The value at a stop of the slider.
inline constexpr auto TierValueAt(int stop) -> int {
	if (stop >= AlwaysStop()) return Always;
	int from = Never;
	for (const auto& part : TierScale) {
		const int stops = (part.upTo - from) / part.step;
		if (stop <= stops) return from + (stop < 0 ? 0 : stop) * part.step;
		stop -= stops;
		from = part.upTo;
	}
	return MaxTenths;
}

// The last stop that is not above this value.
inline constexpr auto TierStopOf(int value) -> int {
	if (value >= Always) return AlwaysStop();
	int stop = 0;
	while (stop + 1 < AlwaysStop() && TierValueAt(stop + 1) <= value) ++stop;
	return stop;
}

// A value from the config file.
inline constexpr auto TierClamp(int value) -> int {
	if (value >= Always) return Always;
	return value < Never ? Never : value > MaxTenths ? MaxTenths : value;
}

struct TierOdds {
	double normal = 1, exceptional = 0, elite = 0;
};

// The chances are the game's, out of 10000. It rolls exceptional first, and elite only if that fails. With no
// chance of exceptional it does not roll elite.
inline auto WeighTiers(int exceptionalChance, int eliteChance, int exceptionalTenths, int eliteTenths) -> TierOdds {
	const auto share = [](int chance) { return (chance < 0 ? 0 : chance > 10000 ? 10000 : chance) / 10000.0; };
	const auto first = share(exceptionalChance), second = share(eliteChance);
	if (first <= 0) return {};
	// Always: every item that can have the version. Elite before exceptional.
	if (eliteTenths >= Always && second > 0) return { 0, 0, 1 };
	if (exceptionalTenths >= Always) return { 0, 1, 0 };
	const double normal      = (1 - first) * (1 - second);
	const double exceptional = first * exceptionalTenths / 10.0;
	const double elite       = (1 - first) * second * eliteTenths / 10.0;
	const double total       = normal + exceptional + elite;
	if (total <= 0) return {};
	return { normal / total, exceptional / total, elite / total };
}

// roll: 0 to just below 1.
inline auto PickTier(const TierOdds& odds, double roll) -> Tier {
	if (roll < odds.elite) return Tier::Elite;
	return roll < odds.elite + odds.exceptional ? Tier::Exceptional : Tier::Normal;
}

// ---- a bit the game set ----

struct Bit {
	size_t  byte = 0;
	uint8_t mask = 0;
};

// The one bit that is set in "after" and not in "before". Nothing if there is none, or more than one.
inline auto NewBit(const uint8_t* before, const uint8_t* after, size_t size) -> std::optional<Bit> {
	std::optional<Bit> found;
	for (size_t i = 0; i < size; ++i) {
		const auto added = static_cast<uint8_t>(after[i] & ~before[i]);
		if (added == 0) continue;
		if (found || (added & (added - 1)) != 0) return std::nullopt;
		found = Bit { i, added };
	}
	return found;
}

}
