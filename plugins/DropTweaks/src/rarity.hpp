// Odds multipliers for the rarity, quality, ethereal and socket rolls. Pure C++, so the tests can use it directly.
//
// The settings multiply the odds (chance : no chance), not the chance, so a boost never makes something certain.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace rarity {

// The order of the panel and of the game's rolls. Each value is in extra tenths: 0 = 1.0x, 10 = 2.0x.
enum Kind : size_t { Unique, Set, Rare, Magic, Superior, Broken, Ethereal, Sockets, Count };

using Odds = std::array<int, Count>;

inline constexpr int MinTenths = 0; // vanilla is the floor for now
inline constexpr int MaxTenths = 990;  // 100x
inline constexpr int Always    = 1000; // the roll always succeeds (broken: never a base item)

// The stops of the sliders: fine steps at the low end, coarse ones at the high end, then Always.
struct Steps {
	int upTo;
	int step;
};
inline constexpr std::array<Steps, 4> Scale { { { 40, 1 }, { 90, 5 }, { 190, 10 }, { MaxTenths, 50 } } }; // to 5x, 10x, 20x, 100x

inline constexpr auto AlwaysStop() -> int {
	int stops = 0, from = 0;
	for (const auto& part : Scale) {
		stops += (part.upTo - from) / part.step;
		from = part.upTo;
	}
	return stops + 1;
}

// The value at a stop of the slider.
inline constexpr auto ValueAt(int stop) -> int {
	if (stop >= AlwaysStop()) return Always;
	int from = 0;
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

// A value from the config file.
inline constexpr auto Clamp(int value) -> int { return value >= Always ? Always : std::clamp(value, MinTenths, MaxTenths); }

inline constexpr std::array<const char*, Count> Keys { "unique", "set", "rare", "magic", "superior", "broken", "ethereal", "sockets" };

// The chances of the game, in percent.
inline constexpr int EtherealPercent = 5;
inline constexpr int SocketPercent   = 33;

// The quality rolls of the game succeed if a number below "range" is below this.
inline constexpr int Wins = 128;

// The new range for a roll whose success gets "extraTenths" more odds. 128 : (range - 128) are the odds of the game.
inline auto Boost(int range, int extraTenths) -> int {
	if (range <= Wins || extraTenths <= 0) return range;
	if (extraTenths >= Always) return Wins;
	const int tenths = 10 + extraTenths;
	return Wins + static_cast<int>((static_cast<int64_t>(range - Wins) * 10 + tenths / 2) / tenths);
}

// The new range for a roll whose failure gets "extraTenths" more odds. For broken items: the roll is for a base item,
// and they are what is left.
inline auto Weaken(int range, int extraTenths) -> int {
	if (extraTenths >= Always) return 0x7FFF'0000; // as good as never
	if (range <= Wins || extraTenths <= 0) return range;
	return Wins + static_cast<int>(std::min<int64_t>(static_cast<int64_t>(range - Wins) * (10 + extraTenths) / 10, 0x7FFF'0000));
}

// The chance after the boost, from 0 to 1.
inline auto Boosted(double chance, int extraTenths) -> double {
	if (extraTenths >= Always) return 1.0;
	const double factor = (10 + std::max(extraTenths, 0)) / 10.0;
	return factor * chance / (1.0 - chance + factor * chance);
}

// The game took "roll" from 0 to 99 and succeeds below "percent". "extra" is a number from 0 to 1 of our own. Returns the
// roll to use: a part of the failures becomes a success, so that the total chance is the boosted one.
inline auto Reroll(int roll, int percent, int extraTenths, double extra) -> int {
	if (roll < percent || extraTenths <= 0 || percent <= 0 || percent >= 100) return roll;
	const double chance = percent / 100.0;
	return extra < (Boosted(chance, extraTenths) - chance) / (1.0 - chance) ? 0 : roll;
}

inline auto Times(int extraTenths) -> std::string {
	if (extraTenths >= Always) return "Always";
	return std::to_string((10 + extraTenths) / 10) + "." + std::to_string((10 + extraTenths) % 10) + "x";
}

// "2.0x (9.5%)"
inline auto TimesWithPercent(int extraTenths, int percent) -> std::string {
	if (extraTenths >= Always) return "Always";
	const int tenthsOfPercent = static_cast<int>(Boosted(percent / 100.0, extraTenths) * 1000 + 0.5);
	std::string text = Times(extraTenths) + " (" + std::to_string(tenthsOfPercent / 10);
	if (tenthsOfPercent % 10 != 0) text += "." + std::to_string(tenthsOfPercent % 10);
	return text + "%)";
}

}
