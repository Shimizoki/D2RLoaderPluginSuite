// Settings for Experience Tweaks, with TOML parsing and formatting. Pure C++, so tests can use it.
#pragma once

#include "math.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>

namespace settings {

inline constexpr int MinExtraTenths = -10; // 0x
inline constexpr int MaxExtraTenths = 90;  // 10.0x
inline constexpr int MinStart       = 1;
inline constexpr int MaxStart       = 998; // the panel ends at the max level of the game
inline constexpr int MaxTiming      = 10;
inline constexpr int MinSharpness   = 10;
inline constexpr int MaxSharpness   = 30;
inline constexpr int MaxOffset      = 50; // level difference

// In the order of xp::Curve.
inline constexpr std::array<const char*, 5> CurveKeys { "vanilla", "none", "linear", "exponential", "ease" };

struct Values {
	int            extraTenths = 0;
	xp::CurveShape shape;
	xp::Gaps       gaps;
	bool           logKills   = false;

	auto operator==(const Values&) const -> bool = default;

	// True if no monster has to change.
	auto IsVanilla() const -> bool { return extraTenths == 0 && shape.curve == xp::Curve::Vanilla && gaps.lower.shape.curve == xp::Curve::Vanilla && gaps.higher.shape.curve == xp::Curve::Vanilla; }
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

// The keys that all three curves have.
inline void ReadShape(std::string_view key, std::string_view val, xp::CurveShape& shape) {
	if (key == "mode") {
		for (size_t i = 0; i < CurveKeys.size(); ++i) {
			if (val == std::string("\"") + CurveKeys[i] + "\"") shape.curve = static_cast<xp::Curve>(i);
		}
	} else if (key == "end_percent") Read(val, shape.endPercent, 0, 100);
	else if (key == "timing") Read(val, shape.timing, -MaxTiming, MaxTiming);
	else if (key == "sharpness_tenths") Read(val, shape.sharpness, MinSharpness, MaxSharpness);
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
		if (section == "multiplier" && key == "extra_tenths") {
			Read(val, out.extraTenths, MinExtraTenths, MaxExtraTenths);
		} else if (section == "curve") {
			if (key == "start_level") Read(val, out.shape.start, MinStart, MaxStart);
			else ReadShape(key, val, out.shape);
		} else if (section == "lower_monsters" || section == "higher_monsters") {
			auto& side = section == "lower_monsters" ? out.gaps.lower : out.gaps.higher;
			if (key == "start_difference") Read(val, side.shape.start, 1, MaxOffset);
			else if (key == "end_difference") Read(val, side.end, 1, MaxOffset);
			else ReadShape(key, val, side.shape);
		} else if (section == "diagnostics" && key == "log_kills") {
			out.logKills = val == "true";
		}
	}
	return out;
}

inline auto FormatShape(const xp::CurveShape& shape) -> std::string {
	std::string text = "mode = \"" + std::string(CurveKeys[static_cast<size_t>(shape.curve)]) + "\"\n";
	text += "end_percent = " + std::to_string(shape.endPercent) + "\n";
	text += "timing = " + std::to_string(shape.timing) + "\n";
	text += "sharpness_tenths = " + std::to_string(shape.sharpness) + "\n";
	return text;
}

inline auto Format(const Values& v) -> std::string {
	std::string text;
	text += "[multiplier]\nextra_tenths = " + std::to_string(v.extraTenths) + " # -10 = 0x, 0 = 1.0x, 10 = 2.0x\n";
	text += "\n# mode: vanilla, none, linear, exponential or ease\n";
	text += "# timing (exponential): below 0 drops early, above 0 drops late. sharpness_tenths (ease): 10 = a straight line\n";
	text += "\n# By your own level.\n[curve]\nstart_level = " + std::to_string(v.shape.start) + "\n" + FormatShape(v.shape);
	const auto side = [&](const char* name, const xp::GapSide& gap) {
		text += "\n[" + std::string(name) + "]\n";
		text += "start_difference = " + std::to_string(gap.shape.start) + "\n";
		text += "end_difference = " + std::to_string(gap.end) + "\n";
		text += FormatShape(gap.shape);
	};
	text += "\n# By the level difference to the monster.";
	side("lower_monsters", v.gaps.lower);
	side("higher_monsters", v.gaps.higher);
	text += "\n[diagnostics]\nlog_kills = " + std::string(v.logKills ? "true" : "false") + "\n";
	return text;
}

inline auto FormatMultiplier(int extraTenths) -> std::string {
	const int total = 10 + extraTenths;
	return std::to_string(total / 10) + "." + std::to_string(total % 10) + "x";
}

inline auto FormatTiming(int timing) -> std::string {
	if (timing == 0) return "Even";
	return (timing < 0 ? "Early " : "Late ") + std::to_string(timing < 0 ? -timing : timing);
}

inline auto FormatTenths(int tenths) -> std::string { return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10); }

// A share as a percent, with one decimal below 10%.
inline auto FormatShare(double share) -> std::string {
	int tenths = static_cast<int>(std::lround(share * 1000.0));
	if (share < 1.0) tenths = std::min(tenths, 990); // never "100%" for a level that already has less
	return (tenths < 100 ? FormatTenths(tenths) : std::to_string((tenths + 5) / 10)) + "%";
}

}
