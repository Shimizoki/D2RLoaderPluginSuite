// Settings for Gambling Tweaks, with TOML parsing and formatting. Pure C++, so tests can use it.
#pragma once

#include "odds.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <string_view>
#include <vector>

namespace settings {

inline constexpr int MaxPrice         = 1000; // percent
inline constexpr int MinOffset        = -99;
inline constexpr int MaxOffset        = 99;
inline constexpr int MaxSockets       = 6;

// A switch that adds items to the gamble pool: all of some item types, or some item codes.
struct Group {
	const char*                key;   // in the config file
	std::array<const char*, 3> types; // codes of itemtypes.txt
	std::array<const char*, 3> codes {}; // item codes
};

// Items without an exceptional and elite version. The plugin knows how to gamble these.
inline constexpr std::array<std::string_view, 4> Versionless { "jew", "cm1", "cm2", "cm3" };
inline auto IsVersionless(std::string_view code) -> bool { return std::find(Versionless.begin(), Versionless.end(), code) != Versionless.end(); }
inline auto IsCharm(std::string_view code) -> bool { return code == "cm1" || code == "cm2" || code == "cm3"; }
// Annihilus is the only unique small charm and Hellfire Torch the only unique large charm. The game keeps them out
// with their level, above the highest item level of 99. A charm that rolls 99 gets it.
inline constexpr int TopItemLevel    = 99;
inline constexpr int EventCharmLevel = 110;
inline auto IsEventCharm(std::string_view code) -> bool { return code == "cm1" || code == "cm2"; }
// Priced with the rings and amulets.
inline auto IsJewelry(std::string_view code) -> bool { return code == "rin" || code == "amu" || IsVersionless(code); }

inline constexpr std::array<Group, 13> Groups { {
	{ "wands", { "wand" } },
	{ "scepters", { "scep" } },
	{ "staves", { "staf" } },
	{ "orbs", { "orb" } },
	{ "daggers", { "knif" } },
	{ "amazon_weapons", { "abow", "aspe", "ajav" } },
	{ "druid_helms", { "pelt" } },
	{ "barbarian_helms", { "phlm" } },
	{ "paladin_shields", { "ashd" } },
	{ "necromancer_heads", { "head" } },
	{ "warlock_grimoires", { "grim" } },
	{ "jewels", {}, { "jew" } },
	{ "charms", {}, { "cm1", "cm2", "cm3" } },
} };

struct Values {
	odds::Chances chances;
	bool          magicFind = false;
	bool          eventCharms = false; // Annihilus and Hellfire Torch can be gambled
	bool          boughtUniques = false; // a unique that was only on the gamble screen does not count as dropped
	int           minOffset = odds::VanillaMinOffset;
	int           maxOffset = odds::VanillaMaxOffset;

	int equipmentPrice = 100;
	int jewelryPrice   = 100;
	int firstPrice     = 100; // at level 1
	int lastPrice      = 100; // at level 99

	int exceptionalTenths = 10; // 1.0x
	int eliteTenths       = 10;

	int socketChance = 0; // percent, 0 = never

	std::array<bool, Groups.size()> groups {};
	std::vector<std::string>        codes; // more item codes for the pool

	auto operator==(const Values&) const -> bool = default;

	// True if the game's own quality roll stays.
	auto KeepsQuality() const -> bool { return !magicFind && chances == odds::Chances {}; }
	auto KeepsItemLevel() const -> bool { return minOffset == odds::VanillaMinOffset && maxOffset == odds::VanillaMaxOffset; }
	auto KeepsPrice() const -> bool { return equipmentPrice == 100 && jewelryPrice == 100 && firstPrice == 100 && lastPrice == 100; }
	auto KeepsPool() const -> bool { return codes.empty() && std::none_of(groups.begin(), groups.end(), [](bool on) { return on; }); }
};

inline auto Trim(std::string_view text) -> std::string_view {
	while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) text.remove_prefix(1);
	while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
	return text;
}

inline void Read(std::string_view text, int& value, int low, int high) {
	int        parsed    = 0;
	const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), parsed);
	if (ec == std::errc {} && ptr == text.data() + text.size()) value = std::clamp(parsed, low, high);
}

// ["wnd", "cm1"]. An item code has 1 to 4 letters or digits.
inline auto ReadCodes(std::string_view text) -> std::vector<std::string> {
	std::vector<std::string> codes;
	while (true) {
		const auto open = text.find('"');
		if (open == std::string_view::npos) break;
		const auto close = text.find('"', open + 1);
		if (close == std::string_view::npos) break;
		const auto code = text.substr(open + 1, close - open - 1);
		if (!code.empty() && code.size() <= 4) codes.emplace_back(code);
		text.remove_prefix(close + 1);
	}
	return codes;
}

inline auto Parse(std::string_view toml) -> Values {
	Values           out;
	std::string_view section;
	while (!toml.empty()) {
		const auto nl   = toml.find('\n');
		auto       line = toml.substr(0, nl);
		toml            = nl == std::string_view::npos ? std::string_view {} : toml.substr(nl + 1);
		line            = Trim(line.substr(0, line.find('#')));
		if (line.empty()) continue;
		if (line.front() == '[' && line.back() == ']') {
			section = Trim(line.substr(1, line.size() - 2));
			continue;
		}
		const auto eq = line.find('=');
		if (eq == std::string_view::npos) continue;
		const auto key = Trim(line.substr(0, eq));
		const auto val = Trim(line.substr(eq + 1));
		if (section == "rarity") {
			if (key == "unique") Read(val, out.chances.unique, 0, odds::Certain);
			else if (key == "set") Read(val, out.chances.set, 0, odds::Certain);
			else if (key == "rare") Read(val, out.chances.rare, 0, odds::Certain);
			else if (key == "magic_find") out.magicFind = val == "true";
			else if (key == "event_charms") out.eventCharms = val == "true";
			else if (key == "only_bought_uniques") out.boughtUniques = val == "true";
		} else if (section == "item_level") {
			if (key == "min_offset") Read(val, out.minOffset, MinOffset, MaxOffset);
			else if (key == "max_offset") Read(val, out.maxOffset, MinOffset, MaxOffset);
		} else if (section == "price") {
			if (key == "equipment_percent") Read(val, out.equipmentPrice, 0, MaxPrice);
			else if (key == "jewelry_percent") Read(val, out.jewelryPrice, 0, MaxPrice);
			else if (key == "level_1_percent") Read(val, out.firstPrice, 0, MaxPrice);
			else if (key == "level_99_percent") Read(val, out.lastPrice, 0, MaxPrice);
		} else if (section == "upgrade") {
			if (key == "exceptional_tenths") Read(val, out.exceptionalTenths, odds::Never, odds::Always);
			else if (key == "elite_tenths") Read(val, out.eliteTenths, odds::Never, odds::Always);
			out.exceptionalTenths = odds::TierClamp(out.exceptionalTenths);
			out.eliteTenths       = odds::TierClamp(out.eliteTenths);
		} else if (section == "sockets") {
			if (key == "chance_percent") Read(val, out.socketChance, 0, 100);
		} else if (section == "pool") {
			if (key == "codes") out.codes = ReadCodes(val);
			for (size_t i = 0; i < Groups.size(); ++i) {
				if (key == Groups[i].key) out.groups[i] = val == "true";
			}
		}
	}
	return out;
}

inline auto Format(const Values& v) -> std::string {
	const auto  flag = [](bool on) { return std::string(on ? "true" : "false"); };
	std::string text;
	text += "# Chances in hundredths of a percent: 1000 = 10%. The rest is magic.\n[rarity]\n";
	text += "unique = " + std::to_string(v.chances.unique) + "\n";
	text += "set = " + std::to_string(v.chances.set) + "\n";
	text += "rare = " + std::to_string(v.chances.rare) + "\n";
	text += "magic_find = " + flag(v.magicFind) + "\n";
	text += "event_charms = " + flag(v.eventCharms) + " # at item level 99, a unique small or large charm is Annihilus or Hellfire Torch\n";
	text += "only_bought_uniques = " + flag(v.boughtUniques) + " # a unique you only saw on the gamble screen can drop again\n";
	text += "\n# Levels from your own. The game: -5 to 4.\n[item_level]\n";
	text += "min_offset = " + std::to_string(v.minOffset) + "\n";
	text += "max_offset = " + std::to_string(v.maxOffset) + "\n";
	text += "\n# 100 = the price of the game.\n[price]\n";
	text += "equipment_percent = " + std::to_string(v.equipmentPrice) + "\n";
	text += "jewelry_percent = " + std::to_string(v.jewelryPrice) + "\n";
	text += "level_1_percent = " + std::to_string(v.firstPrice) + "\n";
	text += "level_99_percent = " + std::to_string(v.lastPrice) + "\n";
	text += "\n# Multipliers of the odds, in tenths: 0 = never, 10 = 1.0x, 1000 = 100x, 1010 = always.\n[upgrade]\n";
	text += "exceptional_tenths = " + std::to_string(v.exceptionalTenths) + "\n";
	text += "elite_tenths = " + std::to_string(v.eliteTenths) + "\n";
	text += "\n[sockets]\n";
	text += "chance_percent = " + std::to_string(v.socketChance) + "\n";
	text += "\n# More items to gamble.\n[pool]\n";
	for (size_t i = 0; i < Groups.size(); ++i) text += std::string(Groups[i].key) + " = " + flag(v.groups[i]) + "\n";
	text += "codes = [";
	for (size_t i = 0; i < v.codes.size(); ++i) text += (i ? ", \"" : "\"") + v.codes[i] + "\"";
	text += "] # item codes, such as \"wnd\"\n";
	return text;
}

// "0.05%", "1.25%", "10%"
inline auto FormatChance(int chance) -> std::string {
	std::string text = std::to_string(chance / 100);
	if (const int rest = chance % 100; rest != 0) text += "." + std::to_string(rest / 10) + (rest % 10 ? std::to_string(rest % 10) : "");
	return text + "%";
}

inline auto FormatTimes(int tenths) -> std::string {
	if (tenths >= odds::Always) return "Always";
	if (tenths <= odds::Never) return "Never";
	return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "x";
}
inline auto FormatOffset(int offset) -> std::string { return (offset > 0 ? "+" : "") + std::to_string(offset); }

}
