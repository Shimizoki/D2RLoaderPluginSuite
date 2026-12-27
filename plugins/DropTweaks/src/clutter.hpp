// The declutter list: which drops the player wants less often. Pure C++, no SDK calls, so tests can use it directly.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace clutter {

inline constexpr int Normal       = 100; // percent: every drop stays
inline constexpr int DefaultKeep  = 50;  // of a new line in the list
inline constexpr int PercentStep  = 5;   // of the slider

// One line of the list. The id is an item code, or a group of the catalog.
struct Rule {
	std::string id;
	int         percent = Normal; // the chance to keep a drop

	auto operator==(const Rule&) const -> bool = default;
};

// Something that the panel offers. A group has members, and an item has none. The config can also have the code of any
// other item, for example from a mod.
struct Choice {
	std::string_view id;
	std::string_view name;
	std::string_view members = {}; // item codes with a space between them
	bool             common  = false; // for the button "Common"
};

// The order of the dropdown: by family (arrows, gems, gold, healing, ...), and in a family the group first, then by tier
// or name.
inline constexpr std::array Catalog {
	Choice { "all_ammo", "All Arrows & Bolts", "aqv cqv", true },
	Choice { "aqv", "Arrows" },
	Choice { "cqv", "Bolts" },
	Choice { "all_chipped", "All Chipped Gems", "gcv gcy gcb gcg gcr gcw skc" },
	Choice { "all_flawed", "All Flawed Gems", "gfv gfy gfb gfg gfr gfw skf" },
	Choice { "all_standard", "All Standard Gems", "gsv gsy gsb gsg gsr gsw sku" },
	Choice { "gld", "Gold", {}, true },
	Choice { "all_healing", "All Healing Potions", "hp1 hp2 hp3 hp4 hp5", true },
	Choice { "hp1", "Minor Healing Potion" },
	Choice { "hp2", "Light Healing Potion" },
	Choice { "hp3", "Healing Potion" },
	Choice { "hp4", "Greater Healing Potion" },
	Choice { "hp5", "Super Healing Potion" },
	Choice { "key", "Keys", {}, true },
	Choice { "all_mana", "All Mana Potions", "mp1 mp2 mp3 mp4 mp5", true },
	Choice { "mp1", "Minor Mana Potion" },
	Choice { "mp2", "Light Mana Potion" },
	Choice { "mp3", "Mana Potion" },
	Choice { "mp4", "Greater Mana Potion" },
	Choice { "mp5", "Super Mana Potion" },
	Choice { "all_rejuvenation", "All Rejuv Potions", "rvs rvl" },
	Choice { "rvs", "Rejuv Potion" },
	Choice { "rvl", "Full Rejuv Potion" },
	Choice { "all_scrolls", "All Scrolls", "tsc isc", true },
	Choice { "isc", "Scroll of Identify" },
	Choice { "tsc", "Scroll of Town Portal" },
	Choice { "all_throwing", "All Throwing Potions", "opl opm ops gpl gpm gps", true },
	Choice { "all_utility", "All Utility Potions", "vps yps wms", true },
	Choice { "yps", "Antidote Potion" },
	Choice { "vps", "Stamina Potion" },
	Choice { "wms", "Thawing Potion" },
};

inline auto Find(std::string_view id) -> const Choice* {
	const auto found = std::ranges::find(Catalog, id, &Choice::id);
	return found == Catalog.end() ? nullptr : &*found;
}

inline auto NameOf(std::string_view id) -> std::string {
	const auto* choice = Find(id);
	return std::string(choice != nullptr ? choice->name : id);
}

// The text of the packed code in a base item: "hp1 " becomes "hp1".
inline auto CodeText(uint32_t code) -> std::string {
	std::string text;
	for (int i = 0; i < 4; ++i) {
		const char letter = static_cast<char>(code >> (i * 8));
		if (letter > 32 && letter < 127) text += letter;
	}
	return text;
}

inline auto Contains(const Choice& group, std::string_view code) -> bool {
	for (auto rest = group.members; !rest.empty();) {
		const auto end = rest.find(' ');
		if (rest.substr(0, end) == code) return true;
		rest = end == std::string_view::npos ? std::string_view {} : rest.substr(end + 1);
	}
	return false;
}

// The chance to keep an item, in percent. A line for the item itself wins over a line for its group.
inline auto KeepChance(std::span<const Rule> rules, std::string_view code) -> int {
	int percent = Normal;
	for (const auto& rule : rules) {
		if (rule.id == code) return rule.percent;
		const auto* group = Find(rule.id);
		if (group != nullptr && Contains(*group, code)) percent = rule.percent;
	}
	return percent;
}

// Adds a line, or changes the one that is there already. Returns its place.
inline auto Put(std::vector<Rule>& rules, std::string_view id, int percent) -> size_t {
	auto found = std::ranges::find(rules, id, &Rule::id);
	if (found == rules.end()) found = rules.insert(rules.end(), Rule { std::string(id) });
	found->percent = std::clamp(percent, 0, Normal);
	return static_cast<size_t>(found - rules.begin());
}

inline auto Has(std::span<const Rule> rules, std::string_view id) -> bool { return std::ranges::find(rules, id, &Rule::id) != rules.end(); }

inline auto Snap(int percent) -> int { return std::clamp((percent + PercentStep / 2) / PercentStep * PercentStep, 0, Normal); }

// The next step of the slider. A percentage from the config can be between two steps.
inline auto StepUp(int percent) -> int { return std::min((percent / PercentStep + 1) * PercentStep, Normal); }
inline auto StepDown(int percent) -> int { return std::max(((percent + PercentStep - 1) / PercentStep - 1) * PercentStep, 0); }

}
