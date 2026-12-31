// Sparse settings over a TOML text. Pure C++, no SDK calls.
// A value can be on more than one line (arrays, inline tables). Arrays of tables and multi-line strings are not
// supported: see Supported().
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace overlay {

// The value of a key that the character does not have, but the normal settings do.
inline constexpr std::string_view Removed = "\"@removed\"";

using Key     = std::pair<std::string, std::string>; // section, key
using Entries = std::map<Key, std::string>;

inline auto Trim(std::string_view text) -> std::string_view {
	while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) text.remove_prefix(1);
	while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
	return text;
}

// The part of a line before its comment. A # inside quotes is not a comment. Adds the brackets it opens to depth.
inline auto Code(std::string_view line, int* depth = nullptr) -> std::string_view {
	char quote = 0;
	for (size_t i = 0; i < line.size(); ++i) {
		const char c = line[i];
		if (quote != 0) {
			if (c == '\\' && quote == '"') ++i;
			else if (c == quote) quote = 0;
		} else if (c == '"' || c == '\'') quote = c;
		else if (c == '#') return Trim(line.substr(0, i));
		else if (depth != nullptr && (c == '[' || c == '{')) ++*depth;
		else if (depth != nullptr && (c == ']' || c == '}')) --*depth;
	}
	return Trim(line);
}

inline auto Lines(std::string_view text) -> std::vector<std::string_view> {
	std::vector<std::string_view> out;
	while (!text.empty()) {
		const auto nl   = text.find('\n');
		auto       line = text.substr(0, nl);
		text.remove_prefix(nl == std::string_view::npos ? text.size() : nl + 1);
		if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
		out.push_back(line);
	}
	return out;
}

inline auto Supported(std::string_view text) -> bool {
	for (const auto line : Lines(text)) {
		const auto code = Code(line);
		if (code.starts_with("[[") || code.find("\"\"\"") != std::string_view::npos || code.find("'''") != std::string_view::npos) return false;
	}
	return true;
}

// A section head, a key with its value, or a line that is neither.
struct Item {
	enum class Kind { Section, Entry, Other };
	Kind        kind = Kind::Other;
	std::string name;  // of the section or the key
	std::string value; // of an entry, without comments
	size_t      first = 0, last = 0; // lines, last is not part of it
};

inline auto Items(const std::vector<std::string_view>& lines) -> std::vector<Item> {
	std::vector<Item> out;
	for (size_t i = 0; i < lines.size();) {
		Item       item { .first = i, .last = i + 1 };
		const auto code = Code(lines[i]);
		const auto eq   = code.find('=');
		if (code.size() >= 2 && code.front() == '[' && code.back() == ']') {
			item.kind = Item::Kind::Section;
			item.name = Trim(code.substr(1, code.size() - 2));
		} else if (eq != std::string_view::npos) {
			item.kind  = Item::Kind::Entry;
			item.name  = Trim(code.substr(0, eq));
			item.value = Trim(code.substr(eq + 1));
			int depth  = 0;
			(void)Code(item.value, &depth);
			while (depth > 0 && item.last < lines.size()) {
				item.value += "\n";
				item.value += Code(lines[item.last++], &depth);
			}
		}
		i = item.last;
		out.push_back(std::move(item));
	}
	return out;
}

inline auto Parse(std::string_view text) -> Entries {
	Entries     out;
	std::string section;
	for (auto& item : Items(Lines(text))) {
		if (item.kind == Item::Kind::Section) section = item.name;
		else if (item.kind == Item::Kind::Entry) out[{ section, item.name }] = std::move(item.value);
	}
	return out;
}

// The value without layout, so that a list which is only wrapped in another way is not a change.
inline auto Normal(std::string_view value) -> std::string {
	std::string out;
	char        quote = 0;
	for (size_t i = 0; i < value.size(); ++i) {
		const char c = value[i];
		if (quote != 0) {
			out += c;
			if (c == '\\' && quote == '"' && i + 1 < value.size()) out += value[++i];
			else if (c == quote) quote = 0;
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
		if (c == '"' || c == '\'') quote = c;
		if ((c == ']' || c == '}') && !out.empty() && out.back() == ',') out.pop_back();
		out += c;
	}
	return out;
}

// What is different in current, compared with base.
inline auto Diff(std::string_view base, std::string_view current) -> Entries {
	const auto before = Parse(base);
	const auto after  = Parse(current);
	Entries    out;
	for (const auto& [key, value] : after) {
		const auto found = before.find(key);
		if (found == before.end() || Normal(found->second) != Normal(value)) out[key] = value;
	}
	for (const auto& [key, value] : before) {
		if (!after.contains(key)) out[key] = Removed;
	}
	return out;
}

inline auto Format(const Entries& entries) -> std::string {
	std::string text, section;
	// The map is in section order, and keys without a section come first.
	for (const auto& [key, value] : entries) {
		if (key.first != section) {
			section = key.first;
			text += "[" + section + "]\n";
		}
		text += key.second + " = " + value + "\n";
	}
	return text;
}

// base with the entries of the character. Comments and order of base stay.
inline auto Apply(std::string_view base, Entries entries) -> std::string {
	const auto               lines = Lines(base);
	std::vector<std::string> out;
	std::string              section;
	size_t                   end = 0; // after the last entry or head of the section

	// Puts the keys that base does not have at the end of their section.
	const auto finish = [&] {
		for (auto it = entries.begin(); it != entries.end();) {
			if (it->first.first != section) {
				++it;
				continue;
			}
			if (it->second != Removed) out.insert(out.begin() + static_cast<std::ptrdiff_t>(end++), it->first.second + " = " + it->second);
			it = entries.erase(it);
		}
	};

	for (const auto& item : Items(lines)) {
		if (item.kind == Item::Kind::Section) {
			finish();
			section = item.name;
		}
		const auto found = item.kind == Item::Kind::Entry ? entries.find({ section, item.name }) : entries.end();
		if (found == entries.end()) {
			for (size_t i = item.first; i < item.last; ++i) out.emplace_back(lines[i]);
		} else {
			if (found->second != Removed) out.push_back(item.name + " = " + found->second);
			entries.erase(found);
		}
		if (item.kind != Item::Kind::Other) end = out.size();
	}
	finish();

	std::string text;
	for (const auto& line : out) text += line + "\n";
	std::erase_if(entries, [](const auto& entry) { return entry.second == Removed; });
	if (!entries.empty()) text += Format(entries); // sections that base does not have
	return text;
}

}
