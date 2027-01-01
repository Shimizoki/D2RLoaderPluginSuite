// A fix for a line of the game's item tooltip. Pure C++, so tests can use it.
//
// On an item for Warlocks, such as a grimoire on the gamble screen, the game can show "CHAT" where "(Warlock Only)"
// belongs. The class lines are numbered from the Amazon's, and the number for Warlock is the chat button's.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace tooltip {

// A line without its color codes: one character after U+E07E (as the tooltip has them) or after "ÿc", both in UTF-8.
inline auto Plain(std::string_view line) -> std::string {
	std::string text;
	for (size_t i = 0; i < line.size();) {
		const auto rest = line.substr(i);
		if (rest.starts_with("\xEE\x81\xBE") && rest.size() > 3) i += 4;
		else if (rest.starts_with("\xC3\xBF" "c") && rest.size() > 3) i += 4;
		else text += line[i++];
	}
	return text;
}

// The text with each line that is only "wrong" changed to "right". Nothing if there is no such line.
inline auto ReplaceLine(std::string_view text, std::string_view wrong, std::string_view right) -> std::optional<std::string> {
	if (wrong.empty() || text.find(wrong) == std::string_view::npos) return std::nullopt;
	std::string out;
	bool        changed = false;
	while (true) {
		const auto  end = text.find('\n');
		std::string line(text.substr(0, end));
		if (Plain(line) == wrong) {
			if (const auto at = line.find(wrong); at != std::string::npos) {
				line.replace(at, wrong.size(), right);
				changed = true;
			}
		}
		out += line;
		if (end == std::string_view::npos) break;
		out += '\n';
		text.remove_prefix(end + 1);
	}
	if (!changed) return std::nullopt;
	return out;
}

}
