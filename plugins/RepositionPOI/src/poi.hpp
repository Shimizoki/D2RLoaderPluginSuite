// The things that the plugin can move, and the settings for each of them. No game or SDK dependencies, so tests can use it.
#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace poi {

struct Town {
	const char* name;
	uint32_t    level; // the row in Levels.txt
};

inline constexpr std::array<Town, 5> Towns { {
	{ "Rogue Encampment", 1 },
	{ "Lut Gholein", 40 },
	{ "Kurast Docks", 75 },
	{ "The Pandemonium Fortress", 103 },
	{ "Harrogath", 109 },
} };

// Positions are in subtiles from the stash. The game places the town of Act I in four different ways, so a position on
// the map would be wrong in the next game.
inline constexpr int MaxOffset = 70;

struct Offset {
	int x = 0;
	int y = 0;

	auto operator==(const Offset&) const -> bool = default;
};

// One place for each layout of the town, in the order east, north, south, west (towne1.ds1 and so on).
using Homes = std::array<Offset, 4>;

constexpr auto Always(int x, int y) -> Homes { return { { { x, y }, { x, y }, { x, y }, { x, y } } }; }

struct Settings {
	bool custom = false; // use x and y. Otherwise the game's own place
	int  x      = 0;     // higher is down and to the right on the screen
	int  y      = 0;     // higher is down and to the left
	bool wander = true;

	auto operator==(const Settings&) const -> bool = default;
};

enum class Kind {
	Npc,
	Portal, // the town end of a town portal
	Spawn,  // where a player comes into the town
};

struct Poi {
	const char* key; // in the config file
	const char* name;
	int         act;
	uint32_t    monster; // the row in MonStats.txt, only for an NPC
	Homes       homes;   // where the game puts it, from the stash
	Settings    defaults;
	const char* absent = nullptr; // for the player, if it can be missing in its town
	Kind        kind   = Kind::Npc;
};

// The panel shows them in this order.
inline constexpr std::array<Poi, 8> Pois { {
	{ "akara", "Akara", 1, 148, Always(66, -23), { false, -3, 1, true } },
	{ "charsi", "Charsi", 1, 154, Always(-32, -12), { false, -6, 2, true } },
	{ "gheed", "Gheed", 1, 147, { { { -30, 49 }, { -31, 48 }, { -28, 53 }, { -31, 49 } } }, { false, -7, 5, true } },
	{ "cain_act1", "Cain", 1, 265, Always(18, 12), { false, 5, 5, true }, "Cain is not in town. He comes after you rescue him." },
	{ "kashya", "Kashya", 1, 150, { { { 25, -3 }, { 27, 7 }, { 29, 7 }, { 22, -1 } } }, { false, 5, 1, true } },
	{ "warriv_act1", "Warriv", 1, 155, Always(0, 6), { false, 0, 6, true } },
	{ "portal_act1", "Town Portal", 1, 0, Always(27, 34), { false, 10, 4, true }, nullptr, Kind::Portal },
	{ "spawn_act1", "Player Spawn", 1, 0, Always(7, -1), { false, 7, -1, true }, nullptr, Kind::Spawn },
} };

using AllSettings = std::array<Settings, Pois.size()>;

inline auto Defaults() -> AllSettings {
	AllSettings all {};
	for (size_t i = 0; i < Pois.size(); ++i) all[i] = Pois[i].defaults;
	return all;
}

inline auto Trim(std::string_view text) -> std::string_view {
	const auto first = text.find_first_not_of(" \t\r");
	return first == std::string_view::npos ? std::string_view {} : text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

// Everything that is missing or not valid keeps its default.
inline auto Parse(std::string_view text) -> AllSettings {
	auto      all     = Defaults();
	Settings* section = nullptr;
	while (!text.empty()) {
		const auto end  = text.find('\n');
		auto       line = text.substr(0, end);
		text            = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		line            = Trim(line.substr(0, line.find('#')));
		if (line.starts_with('[')) {
			section = nullptr;
			for (size_t i = 0; i < Pois.size(); ++i) {
				if (line == "[" + std::string(Pois[i].key) + "]") section = &all[i];
			}
			continue;
		}
		const auto equal = line.find('=');
		if (section == nullptr || equal == std::string_view::npos) continue;
		const auto key    = Trim(line.substr(0, equal));
		const auto value  = Trim(line.substr(equal + 1));
		const auto toggle = [&](bool& target) {
			if (value == "true" || value == "false") target = value == "true";
		};
		const auto number = [&](int& target) {
			int        parsed = 0;
			const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
			if (result.ec == std::errc {} && result.ptr == value.data() + value.size()) target = std::clamp(parsed, -MaxOffset, MaxOffset);
		};
		if (key == "custom_position") toggle(section->custom);
		if (key == "x") number(section->x);
		if (key == "y") number(section->y);
		if (key == "wander") toggle(section->wander);
	}
	return all;
}

inline auto Format(const AllSettings& all) -> std::string {
	std::string text = "# Reposition POI. The in-game panel writes this file.\n"
	                   "# x and y are the distance from the stash of the town, from -70 to 70.\n"
	                   "# On the screen, a higher x is down and to the right, and a higher y is down and to the left.\n";
	const auto toggle = [](bool on) { return on ? "true" : "false"; };
	for (size_t i = 0; i < Pois.size(); ++i) {
		text += "\n[" + std::string(Pois[i].key) + "]\ncustom_position = " + toggle(all[i].custom);
		text += "\nx = " + std::to_string(all[i].x) + "\ny = " + std::to_string(all[i].y);
		text += Pois[i].kind == Kind::Npc ? std::string("\nwander = ") + toggle(all[i].wander) + "\n" : "\n";
	}
	return text;
}

}
