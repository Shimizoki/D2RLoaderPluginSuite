// The item types of the Types tab: which row an item belongs to. Pure C++, so the tests can use it directly.
#pragma once

#include "rarity.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace types {

// The order of the panel: armor, weapons, the rest.
enum Kind : size_t {
	Helm, Body, Shield, Gloves, Boots, Belt,
	Sword, Dagger, Axe, Mace, Spear, Polearm, Throwing, Javelin, Bow, Crossbow, Staff, Wand, Scepter, Claw, Orb,
	Ring, Amulet, Charm, Jewel, Rune, Gem, Gold,
	Count
};

// The names in the config file, and of the rows.
inline constexpr std::array<const char*, Count> Keys {
	"helms", "body_armor", "shields", "gloves", "boots", "belts",
	"swords", "daggers", "axes", "maces", "spears", "polearms", "throwing", "javelins", "bows", "crossbows", "staves", "wands", "scepters", "claws", "orbs",
	"rings", "amulets", "charms", "jewels", "runes", "gems", "gold",
};

// Extra tenths of weight for each row, as the odds of rarity: -10 = never, 0 = 1.0x, 990 = 100x. There is no "always".
using Values = std::array<int, Count>;

inline constexpr auto Clamp(int value) -> int { return value < rarity::MinTenths ? rarity::MinTenths : value > rarity::MaxTenths ? rarity::MaxTenths : value; }
inline constexpr auto LastStop() -> int { return rarity::AlwaysStop() - 1; }
inline constexpr auto Factor(int tenths) -> double { return (10 + Clamp(tenths)) / 10.0; }

// Armor stands and weapon racks have no treasure class. The game picks their item, so the weights act on many picks of it.
inline constexpr Kind FirstArmor  = Helm;
inline constexpr Kind LastArmor   = Belt;
inline constexpr Kind FirstWeapon = Sword;
inline constexpr Kind LastWeapon  = Orb;
// Enough that a type with few items, such as the belts, is nearly sure to be among them.
inline constexpr int Picks = 256;

// True if a slider of this group is not at 1.0x.
inline auto Changes(const Values& values, Kind first, Kind last) -> bool {
	for (size_t kind = first; kind <= last; ++kind) {
		if (values[kind] != 0) return true;
	}
	return false;
}

// Takes one of `picks` picks of the game, each with its factor. A pick below 0 is no item. Below 0 if no pick has weight.
// `unit` gives numbers from 0 to below 1.
template <typename Pick, typename Weight, typename Unit>
auto Redraw(int picks, Pick pick, Weight weight, Unit unit) -> int {
	int    chosen = -1;
	double total  = 0;
	for (int i = 0; i < picks; ++i) {
		const int item = pick();
		if (item < 0) continue;
		const double factor = weight(item);
		if (factor <= 0) continue;
		total += factor;
		if (unit() * total < factor) chosen = item;
	}
	return chosen;
}

struct Code {
	std::string_view type; // of itemtypes.txt
	Kind             kind;
};

// A type that is not here belongs to the row of the type that it is a part of, such as a circlet to the helms.
inline constexpr Code Codes[] {
	{ "helm", Helm }, { "tors", Body }, { "shld", Shield }, { "glov", Gloves }, { "boot", Boots }, { "belt", Belt },
	{ "swor", Sword }, { "knif", Dagger }, { "axe", Axe }, { "mace", Mace }, { "club", Mace }, { "hamm", Mace }, { "spea", Spear }, { "pole", Polearm },
	{ "tkni", Throwing }, { "taxe", Throwing }, { "jave", Javelin }, { "bow", Bow }, { "xbow", Crossbow }, { "staf", Staff }, { "wand", Wand }, { "scep", Scepter },
	{ "h2h", Claw }, { "orb", Orb },
	{ "ring", Ring }, { "amul", Amulet }, { "char", Charm }, { "jewl", Jewel }, { "rune", Rune }, { "gem", Gem }, { "gold", Gold },
};

// One line of itemtypes.txt. The other two are the lines that it is a part of, below 0 if none.
struct Type {
	std::string code;
	int         equiv1 = -1;
	int         equiv2 = -1;
};

// The row of a type: the nearest type with a row, the type itself first. No value if it has none, such as for potions.
inline auto Classify(std::span<const Type> all, int type) -> std::optional<Kind> {
	std::vector<int> queue { type };
	for (size_t next = 0; next < queue.size() && next < all.size() * 2; ++next) {
		const int index = queue[next];
		if (index < 0 || static_cast<size_t>(index) >= all.size()) continue;
		const auto& line = all[static_cast<size_t>(index)];
		for (const auto& entry : Codes) {
			if (entry.type == line.code) return entry.kind;
		}
		queue.push_back(line.equiv1);
		queue.push_back(line.equiv2);
	}
	return std::nullopt;
}

}
