// A text with a cursor, wrapped to lines of a number of characters. The game's text box of more than one line takes no
// typing, so the panel draws the text itself. Pure.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kc {

// The Windows virtual-key codes of the keys that edit.
namespace key {
inline constexpr uint32_t Backspace = 0x08, Enter = 0x0D, End = 0x23, Home = 0x24, Left = 0x25, Up = 0x26, Right = 0x27, Down = 0x28, Delete = 0x2E;
}

inline auto DecodeUtf8(std::string_view text) -> std::u32string {
	std::u32string result;
	for (size_t i = 0; i < text.size();) {
		const auto first = static_cast<unsigned char>(text[i++]);
		const int  more  = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
		char32_t   code  = more == 0 ? first : first & (0x3F >> more);
		for (int n = 0; n < more && i < text.size(); ++n) code = (code << 6) | (static_cast<unsigned char>(text[i++]) & 0x3F);
		result += code;
	}
	return result;
}

inline auto EncodeUtf8(std::u32string_view text) -> std::string {
	std::string result;
	for (const char32_t code : text) {
		if (code < 0x80) {
			result += static_cast<char>(code);
			continue;
		}
		const int more = code >= 0x10000 ? 3 : code >= 0x800 ? 2 : 1;
		result += static_cast<char>((0xFF << (7 - more)) | (code >> (6 * more)));
		for (int n = more - 1; n >= 0; --n) result += static_cast<char>(0x80 | ((code >> (6 * n)) & 0x3F));
	}
	return result;
}

class Editor {
public:
	explicit Editor(size_t columns) : columns_(columns) { Wrap(); }

	void Set(std::string_view text) {
		text_   = DecodeUtf8(text);
		cursor_ = 0;
		column_ = 0;
		Wrap();
	}
	auto Text() const -> std::string { return EncodeUtf8(text_); }

	// Returns false for a control character.
	auto Type(char32_t code) -> bool {
		if (code < 0x20 || code == 0x7F) return false;
		Insert(code);
		return true;
	}

	// Returns false for a key that does not edit.
	auto Press(uint32_t code) -> bool {
		const size_t line = CursorLine();
		switch (code) {
		case key::Backspace:
			if (cursor_ > 0) text_.erase(--cursor_, 1);
			break;
		case key::Delete:
			if (cursor_ < text_.size()) text_.erase(cursor_, 1);
			break;
		case key::Enter: Insert(U'\n'); return true;
		case key::Left: cursor_ -= cursor_ > 0 ? 1 : 0; break;
		case key::Right: cursor_ += cursor_ < text_.size() ? 1 : 0; break;
		case key::Home: cursor_ = lines_[line].begin; break;
		case key::End: cursor_ = lines_[line].last; break;
		// Up and down keep the column, also over shorter lines.
		case key::Up:
			if (line > 0) cursor_ = At(line - 1, column_);
			return true;
		case key::Down:
			if (line + 1 < lines_.size()) cursor_ = At(line + 1, column_);
			return true;
		default: return false;
		}
		Wrap();
		column_ = cursor_ - lines_[CursorLine()].begin;
		return true;
	}

	void Click(size_t line, size_t column) {
		cursor_ = At(std::min(line, lines_.size() - 1), column);
		column_ = cursor_ - lines_[CursorLine()].begin;
	}

	auto Lines() const -> size_t { return lines_.size(); }

	auto CursorLine() const -> size_t {
		size_t line = 0;
		while (line + 1 < lines_.size() && lines_[line + 1].begin <= cursor_) ++line;
		return line;
	}

	// A line as shown, with the cursor in its line.
	auto Line(size_t line) const -> std::string {
		if (line >= lines_.size()) return {};
		auto shown = text_.substr(lines_[line].begin, lines_[line].end - lines_[line].begin);
		if (line == CursorLine()) shown.insert(cursor_ - lines_[line].begin, 1, U'|');
		return EncodeUtf8(shown);
	}

private:
	struct Span {
		size_t begin, end; // the characters on the line, without the line break
		size_t last;       // the last place of the cursor on the line
	};

	void Insert(char32_t code) {
		text_.insert(cursor_++, 1, code);
		Wrap();
		column_ = cursor_ - lines_[CursorLine()].begin;
	}

	auto At(size_t line, size_t column) const -> size_t { return std::min(lines_[line].begin + column, lines_[line].last); }

	// A line breaks after its last space, or in a word that is longer than a line.
	void Wrap() {
		lines_.clear();
		size_t begin = 0;
		while (true) {
			const size_t newline = text_.find(U'\n', begin);
			const size_t stop    = newline == std::u32string::npos ? text_.size() : newline;
			if (stop - begin > columns_) {
				const size_t space = text_.rfind(U' ', begin + columns_ - 1);
				const size_t end   = space != std::u32string::npos && space >= begin ? space + 1 : begin + columns_;
				lines_.push_back({ begin, end, end - 1 });
				begin = end;
				continue;
			}
			lines_.push_back({ begin, stop, stop });
			if (newline == std::u32string::npos) return;
			begin = newline + 1;
		}
	}

	std::u32string    text_;
	std::vector<Span> lines_;
	size_t            columns_;
	size_t            cursor_ = 0;
	size_t            column_ = 0;
};

}
