// The rarity, quality, ethereal and socket rolls. Pure C++, so the tests can use it directly.
//
// Rarity and quality multiply the odds (chance : no chance), not the chance, so only Never and Always are certain.
// Ethereal and sockets are a roll of their own with a fixed chance, so their setting is that chance in percent.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace rarity {

// The order of the panel and of the game's rolls. Rarity and quality values are in extra tenths: -10 = never, 0 = 1.0x,
// 10 = 2.0x. Ethereal and sockets are a percentage.
enum Kind : size_t { Unique, Set, Rare, Magic, Superior, Broken, Ethereal, Sockets, Count };

using Odds = std::array<int, Count>;

inline constexpr int MinTenths = -10;  // 0x: the roll never succeeds (broken: never broken)
inline constexpr int MaxTenths = 990;  // 100x
inline constexpr int Always    = 1000; // the roll always succeeds (broken: never a base item)

// The chances of the game, in percent.
inline constexpr int EtherealPercent = 5;
inline constexpr int SocketPercent   = 33;

inline constexpr Odds Vanilla { 0, 0, 0, 0, 0, 0, EtherealPercent, SocketPercent };

inline constexpr auto IsPercent(Kind kind) -> bool { return kind == Ethereal || kind == Sockets; }

// The stops of the sliders: fine steps at the low end, coarse ones at the high end, then Always.
struct Steps {
	int upTo;
	int step;
};
inline constexpr std::array<Steps, 4> Scale { { { 40, 1 }, { 90, 5 }, { 190, 10 }, { MaxTenths, 50 } } }; // to 5x, 10x, 20x, 100x

inline constexpr auto AlwaysStop() -> int {
	int stops = 0, from = MinTenths;
	for (const auto& part : Scale) {
		stops += (part.upTo - from) / part.step;
		from = part.upTo;
	}
	return stops + 1;
}

// The value at a stop of the slider.
inline constexpr auto ValueAt(int stop) -> int {
	if (stop >= AlwaysStop()) return Always;
	int from = MinTenths;
	for (const auto& part : Scale) {
		const int stops = (part.upTo - from) / part.step;
		if (stop <= stops) return from + std::max(stop, 0) * part.step;
		stop -= stops;
		from = part.upTo;
	}
	return MaxTenths;
}

// The last stop that is not above this value.
inline constexpr auto StopOf(int value) -> int {
	if (value >= Always) return AlwaysStop();
	int stop = 0;
	while (stop + 1 < AlwaysStop() && ValueAt(stop + 1) <= value) ++stop;
	return stop;
}

// The slider of any roll. A percentage is its own stop.
inline constexpr auto LastStop(Kind kind) -> int { return IsPercent(kind) ? 100 : AlwaysStop(); }
inline constexpr auto ValueAt(Kind kind, int stop) -> int { return IsPercent(kind) ? std::clamp(stop, 0, 100) : ValueAt(stop); }
inline constexpr auto StopOf(Kind kind, int value) -> int { return IsPercent(kind) ? std::clamp(value, 0, 100) : StopOf(value); }

// A value from the config file.
inline constexpr auto Clamp(Kind kind, int value) -> int {
	if (IsPercent(kind)) return std::clamp(value, 0, 100);
	return value >= Always ? Always : std::clamp(value, MinTenths, MaxTenths);
}

inline constexpr std::array<const char*, Count> Keys { "unique", "set", "rare", "magic", "superior", "broken", "ethereal_percent", "sockets_percent" };

// The quality rolls of the game succeed if a number below "range" is below this.
inline constexpr int Wins = 128;

// A range so large that the roll is as good as never a success.
inline constexpr int NoChance = 0x7FFF'0000;

// The new range for a roll whose success gets "extraTenths" more odds. 128 : (range - 128) are the odds of the game.
inline auto Boost(int range, int extraTenths) -> int {
	if (extraTenths <= MinTenths) return NoChance;
	if (range <= Wins || extraTenths == 0) return range;
	if (extraTenths >= Always) return Wins;
	const int tenths = 10 + extraTenths;
	return Wins + static_cast<int>(std::min<int64_t>((static_cast<int64_t>(range - Wins) * 10 + tenths / 2) / tenths, NoChance));
}

// The new range for a roll whose failure gets "extraTenths" more odds. For broken items: the roll is for a base item,
// and they are what is left.
inline auto Weaken(int range, int extraTenths) -> int {
	if (extraTenths >= Always) return NoChance;
	if (range <= Wins || extraTenths == 0) return range;
	return Wins + static_cast<int>(std::min<int64_t>(static_cast<int64_t>(range - Wins) * (10 + extraTenths) / 10, NoChance));
}

// The game took "roll" from 0 to 99 and succeeds below "percent". "unit" is a number from 0 to 1 of our own. Returns the
// roll to use, so that the chance is "wanted" percent.
inline auto Reroll(int roll, int percent, int wanted, double unit) -> int {
	if (wanted == percent) return roll;
	return unit * 100 < wanted ? 0 : 99;
}

inline auto Times(int extraTenths) -> std::string {
	if (extraTenths >= Always) return "Always";
	if (extraTenths <= MinTenths) return "Never";
	return std::to_string((10 + extraTenths) / 10) + "." + std::to_string((10 + extraTenths) % 10) + "x";
}

// The rarity of a quality number of the game: 4 magic, 5 set, 6 rare, 7 unique.
inline auto KindOfQuality(int quality) -> std::optional<Kind> {
	switch (quality) {
		case 4: return Magic;
		case 5: return Set;
		case 6: return Rare;
		case 7: return Unique;
		default: return std::nullopt;
	}
}

inline auto IsNever(const Odds& odds, int quality) -> bool {
	const auto kind = KindOfQuality(quality);
	return kind && odds[*kind] <= MinTenths;
}

// True if a rarity or quality roll is not the game's own.
inline auto ChangesQuality(const Odds& odds) -> bool { return !std::equal(odds.begin(), odds.begin() + Ethereal, Vanilla.begin()); }

// A factor of a treasure class takes this part of the range away, so from here on there is no roll: the rarity is certain.
inline constexpr uint16_t CertainBonus = 1024;

// The factors without the certain ones. Returns false if there was none.
inline auto DropCertain(std::array<uint16_t, 4>& bonus) -> bool {
	bool found = false;
	for (auto& factor : bonus) {
		if (factor < CertainBonus) continue;
		factor = 0;
		found  = true;
	}
	return found;
}

inline auto Text(Kind kind, int value) -> std::string { return IsPercent(kind) ? std::to_string(value) + "%" : Times(value); }

}
