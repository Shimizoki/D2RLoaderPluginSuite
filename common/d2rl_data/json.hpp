// A small JSON reader for game files. Mods use comments and trailing commas in them, so it accepts both.
#pragma once

#include <charconv>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace d2rl_data::json {

struct Value {
	enum class Kind { Null, Bool, Number, String, Array, Object };

	Kind                                       kind   = Kind::Null;
	double                                     number = 0; // 1 for true
	std::string                                text;
	std::vector<Value>                         items;
	std::vector<std::pair<std::string, Value>> members;

	// The member with this name, or null. Null also if this is not an object.
	auto Get(std::string_view name) const -> const Value* {
		for (const auto& [key, value] : members) {
			if (key == name) return &value;
		}
		return nullptr;
	}

	auto Int() const -> std::optional<int> {
		if (kind != Kind::Number || std::abs(number) > 1e9 || number != std::floor(number)) return std::nullopt;
		return static_cast<int>(number);
	}
};

class Reader {
public:
	explicit Reader(std::string_view text) : text_(text) {
		if (text_.starts_with("\xEF\xBB\xBF")) at_ = 3;
	}

	// Empty if the text is not valid.
	auto Read() -> std::optional<Value> {
		Value value;
		if (!ReadValue(value, 0) || !Skip() || at_ != text_.size()) return std::nullopt;
		return value;
	}

private:
	static constexpr int MaxDepth = 64;

	// Goes to the next token. Returns false for a comment without an end.
	auto Skip() -> bool {
		while (at_ < text_.size()) {
			const auto rest = text_.substr(at_);
			if (rest[0] == ' ' || rest[0] == '\t' || rest[0] == '\r' || rest[0] == '\n') {
				++at_;
			} else if (rest.starts_with("//")) {
				const auto end = rest.find('\n');
				at_            = end == std::string_view::npos ? text_.size() : at_ + end;
			} else if (rest.starts_with("/*")) {
				const auto end = rest.find("*/", 2);
				if (end == std::string_view::npos) return false;
				at_ += end + 2;
			} else {
				break;
			}
		}
		return true;
	}

	auto Take(char wanted) -> bool {
		if (!Skip() || at_ >= text_.size() || text_[at_] != wanted) return false;
		++at_;
		return true;
	}

	auto TakeWord(std::string_view word) -> bool {
		if (!text_.substr(at_).starts_with(word)) return false;
		at_ += word.size();
		return true;
	}

	auto ReadValue(Value& value, int depth) -> bool {
		if (depth > MaxDepth || !Skip() || at_ >= text_.size()) return false;
		if (Take('{')) {
			value.kind = Value::Kind::Object;
			while (!Take('}')) {
				auto& [key, member] = value.members.emplace_back();
				if (!ReadString(key) || !Take(':') || !ReadValue(member, depth + 1)) return false;
				if (!Take(',')) return Take('}');
			}
			return true;
		}
		if (Take('[')) {
			value.kind = Value::Kind::Array;
			while (!Take(']')) {
				if (!ReadValue(value.items.emplace_back(), depth + 1)) return false;
				if (!Take(',')) return Take(']');
			}
			return true;
		}
		if (text_[at_] == '"') {
			value.kind = Value::Kind::String;
			return ReadString(value.text);
		}
		if (TakeWord("null")) return true;
		if (TakeWord("false") || TakeWord("true")) {
			value.kind   = Value::Kind::Bool;
			value.number = text_[at_ - 2] == 'u' ? 1 : 0;
			return true;
		}
		value.kind       = Value::Kind::Number;
		const auto  rest = text_.substr(at_);
		const auto  read = std::from_chars(rest.data(), rest.data() + rest.size(), value.number);
		if (read.ec != std::errc {}) return false;
		at_ += static_cast<size_t>(read.ptr - rest.data());
		return true;
	}

	auto ReadString(std::string& output) -> bool {
		if (!Take('"')) return false;
		while (at_ < text_.size()) {
			const char c = text_[at_++];
			if (c == '"') return true;
			if (c != '\\') {
				output += c;
				continue;
			}
			if (at_ >= text_.size()) return false;
			switch (const char escape = text_[at_++]) {
			case 'n': output += '\n'; break;
			case 't': output += '\t'; break;
			case 'r': output += '\r'; break;
			case 'b': output += '\b'; break;
			case 'f': output += '\f'; break;
			case 'u': // no text that the plugin uses has these
				if (text_.size() - at_ < 4) return false;
				at_ += 4;
				output += '?';
				break;
			default: output += escape;
			}
		}
		return false;
	}

	std::string_view text_;
	size_t           at_ = 0;
};

inline auto Parse(std::string_view text) -> std::optional<Value> { return Reader(text).Read(); }

}
