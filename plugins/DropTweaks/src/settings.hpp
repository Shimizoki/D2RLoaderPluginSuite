// Settings for Drop Tweaks, with TOML parsing and formatting. Pure C++, no SDK calls, so tests can use it directly.
#pragma once

#include "clutter.hpp"
#include "rarity.hpp"
#include "types.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace settings {

inline constexpr int MinExtraTenths = -10; // 1.0x - 1.0x = 0x: no drops
inline constexpr int MaxExtraTenths = 90; // 1.0x + 9.0x = 10.0x

struct Values {
	int  extraTenths = 0;     // 0 = 1.0x (vanilla), 5 = 1.5x, 10 = 2.0x
	bool monsters    = true;
	bool chests      = true;
	bool findItem    = true;
	bool quests      = false; // quest drops off by default
	bool pluginRolls = false; // rolls that other plugins ask for, such as rewards
	bool logRolls    = false; // diagnostic drop-log.tsv

	std::vector<clutter::Rule> clutter; // in the order of the panel
	rarity::Odds               odds = rarity::Vanilla; // see rarity::Kind
	types::Values              types {};               // weight of each item type, see types::Values

	auto operator==(const Values&) const -> bool = default;
};

inline auto Defaults() -> Values { return {}; }

inline auto Trim(std::string_view text) -> std::string_view {
	while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) text.remove_prefix(1);
	while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
	return text;
}

inline auto ParseBool(std::string_view text, bool fallback) -> bool {
	if (text == "true") return true;
	if (text == "false") return false;
	return fallback;
}

inline auto ParseInt(std::string_view text, int fallback) -> int {
	int        value = 0;
	const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
	if (ec != std::errc {} || ptr != text.data() + text.size()) return fallback;
	return value;
}

inline auto Parse(std::string_view toml) -> Values {
	Values           out = Defaults();
	std::string_view section;
	while (!toml.empty()) {
		const auto nl   = toml.find('\n');
		auto       line = nl == std::string_view::npos ? toml : toml.substr(0, nl);
		toml            = nl == std::string_view::npos ? std::string_view {} : toml.substr(nl + 1);
		if (const auto hash = line.find('#'); hash != std::string_view::npos) line = line.substr(0, hash);
		line = Trim(line);
		if (line.empty()) continue;
		if (line.front() == '[' && line.back() == ']') {
			section = Trim(line.substr(1, line.size() - 2));
			continue;
		}
		const auto eq = line.find('=');
		if (eq == std::string_view::npos) continue;
		const auto key = Trim(line.substr(0, eq));
		const auto val = Trim(line.substr(eq + 1));
		if (section == "multiplier") {
			if (key == "extra_tenths") out.extraTenths = std::clamp(ParseInt(val, out.extraTenths), MinExtraTenths, MaxExtraTenths);
			else if (key == "monsters") out.monsters = ParseBool(val, out.monsters);
			else if (key == "chests") out.chests = ParseBool(val, out.chests);
			else if (key == "find_item") out.findItem = ParseBool(val, out.findItem);
			else if (key == "quests") out.quests = ParseBool(val, out.quests);
			else if (key == "plugin_rolls") out.pluginRolls = ParseBool(val, out.pluginRolls);
		} else if (section == "rarity") {
				for (size_t i = 0; i < rarity::Count; ++i) {
					if (key == rarity::Keys[i]) out.odds[i] = rarity::Clamp(static_cast<rarity::Kind>(i), ParseInt(val, out.odds[i]));
				}
			} else if (section == "types") {
				for (size_t i = 0; i < types::Count; ++i) {
					if (key == types::Keys[i]) out.types[i] = types::Clamp(ParseInt(val, out.types[i]));
				}
			} else if (section == "diagnostics") {
			if (key == "log_rolls") out.logRolls = ParseBool(val, out.logRolls);
		} else if (section == "declutter") {
			if (const int percent = ParseInt(val, -1); !key.empty() && percent >= 0) (void)clutter::Put(out.clutter, key, percent);
		}
	}
	return out;
}

inline auto Format(const Values& values) -> std::string {
	auto b = [](bool v) { return v ? "true" : "false"; };
	std::string text;
	text += "[multiplier]\n";
	text += "extra_tenths = " + std::to_string(std::clamp(values.extraTenths, MinExtraTenths, MaxExtraTenths)) + "\n";
	text += "monsters = " + std::string(b(values.monsters)) + "\n";
	text += "chests = " + std::string(b(values.chests)) + "\n";
	text += "find_item = " + std::string(b(values.findItem)) + "\n";
	text += "quests = " + std::string(b(values.quests)) + "\n";
	text += "plugin_rolls = " + std::string(b(values.pluginRolls)) + "\n";
	text += "\n# Multipliers of the odds, in extra tenths: -10 = never, 0 = 1.0x, 10 = 2.0x, 1000 = always. The _percent lines are a chance.\n";
	text += "[rarity]\n";
	for (size_t i = 0; i < rarity::Count; ++i) text += std::string(rarity::Keys[i]) + " = " + std::to_string(rarity::Clamp(static_cast<rarity::Kind>(i), values.odds[i])) + "\n";
	text += "\n# The weight of each item type, in extra tenths: -10 = never, 0 = 1.0x, 10 = 2.0x, 990 = 100x. It changes the mix of drops,\n# not their number.\n";
	text += "[types]\n";
	for (size_t i = 0; i < types::Count; ++i) text += std::string(types::Keys[i]) + " = " + std::to_string(types::Clamp(values.types[i])) + "\n";
	text += "\n# The chance to keep a drop, in percent. The name is an item code (hp1) or a group (all_healing).\n";
	text += "[declutter]\n";
	for (const auto& rule : values.clutter) text += rule.id + " = " + std::to_string(rule.percent) + "\n";
	text += "\n[diagnostics]\n";
	text += "log_rolls = " + std::string(b(values.logRolls)) + "\n";
	return text;
}

// Below 1.0x a drop only happens some of the time: at 0.3x, if a uniform roll in [0, 9] is below 3.
inline auto KeepDrop(int extraTenths, int roll0to9) -> bool { return roll0to9 < 10 + extraTenths; }

// Formats extraTenths as "1.0x", "1.5x", "2.0x", etc.
inline auto FormatMultiplier(int extraTenths) -> std::string {
	const int total = 10 + extraTenths;
	const int whole = total / 10;
	const int frac  = total % 10;
	return std::to_string(whole) + "." + std::to_string(frac) + "x";
}

// Given extraTenths and a uniform roll in [0, 9], returns how many extra rolls to perform.
inline auto ExtraRolls(int extraTenths, int roll0to9) -> int {
	if (extraTenths <= 0) return 0;
	const int whole = extraTenths / 10;
	const int rem   = extraTenths % 10;
	return whole + (roll0to9 < rem ? 1 : 0);
}

}
