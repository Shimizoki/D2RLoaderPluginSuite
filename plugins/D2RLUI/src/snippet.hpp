// Takes the code of an example out of the source file that runs it, so that the guide cannot show other code than the
// code that made the control. In a source file, a region starts with a line "//! name" and ends with a line "//! end".
// Regions of the same name are one snippet, with an empty line between them. No game or SDK dependencies.
#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace d2rlui {

struct CodeLine {
	int         indent = 0; // in levels, after what all lines of the region have
	std::string text;       // without them
};

inline constexpr size_t CodeWidth = 110; // characters that a code block can show on one line, with the indent

// Where to break a line that is too long: after the last ", " before `limit` that is not inside a string, or after the
// last space outside a string. 0 for no such place.
inline auto BreakAt(std::string_view text, size_t limit) -> size_t {
	size_t comma = 0, space = 0;
	char   quote = 0;
	for (size_t i = 0; i < text.size() && i < limit; ++i) {
		const char c = text[i];
		if (quote != 0) {
			if (c == '\\') ++i;
			else if (c == quote) quote = 0;
		} else if (c == '"' || c == '\'') {
			quote = c;
		} else if (c == ' ') {
			space = i + 1;
			if (i > 0 && text[i - 1] == ',') comma = i + 1;
		}
	}
	return comma > limit / 2 ? comma : space;
}

// Adds a line, broken into several where it is too long. The following parts are one level further in.
inline void AddWrapped(std::vector<CodeLine>& lines, CodeLine line) {
	for (;;) {
		const size_t used = static_cast<size_t>(line.indent) * 4;
		const size_t room = CodeWidth > used + 20 ? CodeWidth - used : 20;
		const size_t at   = line.text.size() > room ? BreakAt(line.text, room) : 0;
		if (at == 0) break;
		std::string rest = line.text.substr(at);
		line.text.erase(line.text.find_last_not_of(' ', at - 1) + 1);
		const int indent = line.indent;
		lines.push_back(std::move(line));
		// A second break stays at the level of the first one.
		line = { indent + (lines.back().text.empty() || lines.back().indent == indent ? 1 : 0), std::move(rest) };
	}
	lines.push_back(std::move(line));
}

inline auto Snippet(std::string_view source, std::string_view name) -> std::vector<CodeLine> {
	std::vector<CodeLine>         result, region;
	bool                          inside = false;
	const auto                    start  = "//! " + std::string(name);
	const auto                    close  = [&] {
		int least = -1;
		for (const CodeLine& line : region) {
			if (!line.text.empty() && (least < 0 || line.indent < least)) least = line.indent;
		}
		if (!region.empty() && !result.empty()) result.push_back({});
		for (CodeLine& line : region) {
			line.indent = line.text.empty() ? 0 : line.indent - std::max(least, 0);
			AddWrapped(result, std::move(line));
		}
		region.clear();
	};
	while (!source.empty()) {
		const size_t     end  = source.find('\n');
		std::string_view line = source.substr(0, end);
		source.remove_prefix(end == std::string_view::npos ? source.size() : end + 1);
		if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

		// A tab or four spaces are one level.
		size_t at = 0, tabs = 0;
		while (at < line.size() && (line[at] == '\t' || line.substr(at, 4) == "    ")) at += line[at] == '\t' ? 1 : 4, ++tabs;
		const std::string_view text = line.substr(at);
		if (!inside) {
			inside = text == start;
		} else if (text == "//! end") {
			inside = false;
			close();
		} else {
			region.push_back({ static_cast<int>(tabs), std::string(text) });
		}
	}
	close();
	return result;
}

}
