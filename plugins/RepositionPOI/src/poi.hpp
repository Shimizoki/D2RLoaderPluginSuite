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

struct Span {
	int min;
	int max;

	auto Has(int value) const -> bool { return value >= min && value <= max; }
};

// Positions are in subtiles from the stash. The game has more than one layout for some towns, so a position on the map
// would be wrong in the next game.
struct Town {
	const char* name;
	uint32_t    level; // the row in Levels.txt
	Span        x;     // the positions that the settings can have. In Acts II to V, this is the whole map of the town
	Span        y;
	const char* nameKey; // the game's string
};

inline constexpr std::array<Town, 5> Towns { {
	{ "Rogue Encampment", 1, { -70, 70 }, { -70, 70 }, "d2r:Rogue Encampment" },
	{ "Lut Gholein", 40, { -121, 163 }, { -76, 211 }, "d2r:Lut Gholein" },
	{ "Kurast Docks", 75, { -141, 183 }, { -57, 187 }, "d2r:Kurast Docktown" },
	{ "Pandemonium Fortress", 103, { -19, 145 }, { -40, 84 }, "d2r:The Pandemonium Fortress" },
	{ "Harrogath", 109, { -124, 80 }, { -57, 147 }, "d2r:Harrogath" },
} };

struct Offset {
	int x = 0;
	int y = 0;

	auto operator==(const Offset&) const -> bool = default;
};

// Every place where the game can put a thing. In Act I, one for each layout: east, north, south, west (towne1.ds1 and so
// on). In Act II, lutn.ds1 is first and lutw.ds1 is second.
using Homes = std::array<Offset, 4>;

constexpr auto Always(int x, int y) -> Homes { return { { { x, y }, { x, y }, { x, y }, { x, y } } }; }

constexpr auto LutGholein(Offset north, Offset west) -> Homes { return { { north, west, north, west } }; }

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
	RedPortal, // the portal to Nihlathak's Temple, which the game opens next to Anya
};

struct Poi {
	const char* key; // in the config file
	const char* name; // English, for the log
	int         act;
	uint32_t    monster; // *hcIdx in MonStats.txt, only for an NPC. After the Expansion line, this is one less than the row
	Homes       homes;   // where the game puts it, from the stash
	Settings    defaults;
	const char* absent = nullptr; // the string key for the player, if it can be missing in its town
	Kind        kind   = Kind::Npc;
	bool        walks  = true; // false for an NPC that the game never lets walk
};

constexpr auto CanWander(const Poi& what) -> bool { return what.kind == Kind::Npc && what.walks; }

constexpr auto TownOf(const Poi& what) -> const Town& { return Towns[static_cast<size_t>(what.act - 1)]; }

inline constexpr char NoCain[] = "NoCain";

// The panel shows them in this order.
inline constexpr std::array<Poi, 45> Pois { {
	{ "akara", "Akara", 1, 148, Always(66, -23), { false, -3, 1, true } },
	{ "charsi", "Charsi", 1, 154, Always(-32, -12), { false, -6, 2, true } },
	{ "gheed", "Gheed", 1, 147, { { { -30, 49 }, { -31, 48 }, { -28, 53 }, { -31, 49 } } }, { false, -7, 5, true } },
	{ "cain_act1", "Cain", 1, 265, Always(18, 12), { false, 5, 5, true }, NoCain },
	{ "kashya", "Kashya", 1, 150, { { { 25, -3 }, { 27, 7 }, { 29, 7 }, { 22, -1 } } }, { false, 5, 1, true } },
	{ "warriv_act1", "Warriv", 1, 155, Always(0, 6), { false, 0, 6, true } },
	{ "portal_act1", "Town Portal", 1, 0, Always(27, 34), { false, 10, 4, true }, nullptr, Kind::Portal },
	{ "spawn_act1", "Player Spawn", 1, 0, Always(7, -1), { false, 7, -1, true }, nullptr, Kind::Spawn },

	// Act II. Jerhyn stands before the palace or in it, which depends on the quests.
	{ "warriv_act2", "Warriv", 2, 175, LutGholein({ 25, 127 }, { 25, 124 }), { false, 25, 127, true } },
	{ "atma", "Atma", 2, 176, LutGholein({ 10, -29 }, { 10, -32 }), { false, -6, 4, true } },
	{ "drognan", "Drognan", 2, 177, LutGholein({ -33, -47 }, { -33, -48 }), { false, -8, 6, true } },
	{ "fara", "Fara", 2, 178, LutGholein({ -6, 7 }, { -6, 4 }), { false, -3, 3, true } },
	{ "greiz", "Greiz", 2, 198, LutGholein({ -93, -25 }, { -95, -30 }), { false, -9, 9, true } },
	{ "elzix", "Elzix", 2, 199, LutGholein({ -91, 23 }, { -95, 26 }), { false, -9, 13, true } },
	{ "geglash", "Geglash", 2, 200, LutGholein({ 27, -45 }, { 27, -48 }), { false, 27, -45, true } },
	{ "lysander", "Lysander", 2, 202, LutGholein({ -8, 34 }, { -8, 31 }), { false, -8, 34, true } },
	{ "jerhyn", "Jerhyn", 2, 201, { { { 27, 118 }, { 26, 115 }, { -50, 75 }, { -50, 72 } } }, { false, 27, 118, true } },
	{ "meshif_act2", "Meshif", 2, 210, LutGholein({ 92, 5 }, { 92, 2 }), { false, 92, 5, true } },
	{ "cain_act2", "Cain", 2, 244, LutGholein({ 9, 13 }, { 9, 10 }), { false, 9, 13, true }, NoCain },
	{ "portal_act2", "Town Portal", 2, 0, LutGholein({ 57, -20 }, { 57, -23 }), { false, -13, 20, true }, nullptr, Kind::Portal },
	{ "spawn_act2", "Player Spawn", 2, 0, LutGholein({ 32, 130 }, { 32, 127 }), { false, 2, 10, true }, nullptr, Kind::Spawn },

	// Act III. Hratli waits at the start of the docks, and later he is at his forge.
	{ "asheara", "Asheara", 3, 252, Always(-108, 33), { false, 1, 26, true } },
	{ "ormus", "Ormus", 3, 255, Always(-23, 28), { false, 1, 22, true } },
	{ "alkor", "Alkor", 3, 254, Always(-58, -49), { false, 1, 18, true } },
	{ "hratli", "Hratli", 3, 253, { { { 78, -19 }, { -19, 108 }, { 78, -19 }, { -19, 108 } } }, { false, 1, 14, true } },
	{ "cain_act3", "Cain", 3, 245, Always(-2, 6), { false, -2, 6, true }, NoCain },
	{ "meshif_act3", "Meshif", 3, 264, Always(-30, 108), { false, -30, 108, true } },
	{ "natalya", "Natalya", 3, 297, Always(80, 54), { false, 80, 54, true }, "NoNatalya" },
	{ "portal_act3", "Town Portal", 3, 0, Always(17, 11), { false, 17, 11, true }, nullptr, Kind::Portal },
	{ "spawn_act3", "Player Spawn", 3, 0, Always(-23, 111), { false, 7, 1, true }, nullptr, Kind::Spawn },

	// Act IV. Its map has one marker for both the portal and the spawn, and so has Act V.
	{ "jamella", "Jamella", 4, 405, Always(64, 18), { false, -1, -10, true } },
	{ "halbu", "Halbu", 4, 257, Always(64, -17), { false, -1, -6, true } },
	{ "tyrael", "Tyrael", 4, 367, Always(1, -20), { false, 1, -20, true }, nullptr, Kind::Npc, false },
	{ "cain_act4", "Cain", 4, 246, Always(2, -12), { false, 2, -12, true }, NoCain },
	{ "portal_act4", "Town Portal", 4, 0, Always(29, 3), { false, 4, -27, true }, nullptr, Kind::Portal },
	{ "spawn_act4", "Player Spawn", 4, 0, Always(29, 3), { false, 9, -12, true }, nullptr, Kind::Spawn },

	// Act V. Anya and Nihlathak are never in town together, so they can have the same place.
	{ "malah", "Malah", 5, 513, Always(-42, -27), { false, 22, 1, true } },
	{ "larzuk", "Larzuk", 5, 511, { { { 19, -29 }, { -21, -26 }, { 19, -29 }, { -21, -26 } } }, { false, 19, -29, true } },
	{ "qual_kehk", "Qual-Kehk", 5, 515, Always(-66, 24), { false, 22, 6, true } },
	{ "cain_act5", "Cain", 5, 520, Always(-47, 29), { false, 16, 9, true }, NoCain },
	{ "anya", "Anya", 5, 512, Always(-17, 57), { false, 14, 9, true }, "NoAnya" },
	{ "nihlathak", "Nihlathak", 5, 514, Always(-48, 69), { false, 14, 9, true }, "NoNihlathak" },
	{ "portal_act5", "Town Portal", 5, 0, Always(-26, -34), { false, 9, -9, true }, nullptr, Kind::Portal },
	{ "red_portal", "Anya's Red Portal", 5, 0, Always(-7, 62), { false, -7, 62, true }, nullptr, Kind::RedPortal },
	{ "spawn_act5", "Player Spawn", 5, 0, Always(-26, -34), { false, 14, 1, true }, nullptr, Kind::Spawn },
} };

// The string key of the name: the game's own for an NPC, the plugin's for the rest.
inline auto NameKey(const Poi& what) -> std::string {
	if (what.kind == Kind::Portal) return "TownPortal";
	if (what.kind == Kind::Spawn) return "PlayerSpawn";
	if (what.kind == Kind::RedPortal) return "RedPortal";
	switch (what.monster) {
	case 244:
	case 245:
	case 246:
	case 265:
	case 520: return "d2r:DeckardCain";
	case 252: return "d2r:asheara";
	case 253: return "d2r:hratli";
	case 254: return "d2r:alkor";
	case 255: return "d2r:ormus";
	case 257: return "d2r:halbu";
	case 264: return "d2r:meshif";
	case 367: return "d2r:tyrael";
	case 512: return "d2r:Drehya";
	case 514: return "d2r:Nihlathak Town";
	default: return std::string("d2r:") + what.name;
	}
}

// A message for the player, as the panel gets it from the game thread. In its string, {0} is the name of the thing and
// {1} and {2} are the numbers.
struct Message {
	std::string_view key; // empty: no message
	int              x = 0;
	int              y = 0;

	auto operator==(const Message&) const -> bool = default;
};

struct Status {
	Message main;
	Message extra; // a second sentence

	auto operator==(const Status&) const -> bool = default;
};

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
	auto        all     = Defaults();
	Settings*   section = nullptr;
	const Town* town    = nullptr;
	while (!text.empty()) {
		const auto end  = text.find('\n');
		auto       line = text.substr(0, end);
		text            = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
		line            = Trim(line.substr(0, line.find('#')));
		if (line.starts_with('[')) {
			section = nullptr;
			for (size_t i = 0; i < Pois.size(); ++i) {
				if (line == "[" + std::string(Pois[i].key) + "]") {
					section = &all[i];
					town    = &TownOf(Pois[i]);
				}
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
		const auto number = [&](int& target, const Span& span) {
			int        parsed = 0;
			const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
			if (result.ec == std::errc {} && result.ptr == value.data() + value.size()) target = std::clamp(parsed, span.min, span.max);
		};
		if (key == "custom_position") toggle(section->custom);
		if (key == "x") number(section->x, town->x);
		if (key == "y") number(section->y, town->y);
		if (key == "wander") toggle(section->wander);
	}
	return all;
}

inline auto Format(const AllSettings& all) -> std::string {
	std::string text = "# Reposition POI. The in-game panel writes this file.\n"
	                   "# x and y are the distance from the stash of the town.\n"
	                   "# On the screen, a higher x is down and to the right, and a higher y is down and to the left.\n";
	const auto toggle = [](bool on) { return on ? "true" : "false"; };
	for (size_t i = 0; i < Pois.size(); ++i) {
		text += "\n[" + std::string(Pois[i].key) + "]\ncustom_position = " + toggle(all[i].custom);
		text += "\nx = " + std::to_string(all[i].x) + "\ny = " + std::to_string(all[i].y);
		text += CanWander(Pois[i]) ? std::string("\nwander = ") + toggle(all[i].wander) + "\n" : "\n";
	}
	return text;
}

}
