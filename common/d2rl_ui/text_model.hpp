// A text of several lines with a cursor and a selection, wrapped to a width (design/text-box). The game's input of more
// than one line cannot move up and down or scroll, so TextArea draws the text itself. No game or SDK dependencies.
#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace d2rl_ui {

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

class TextModel {
public:
	using Advance = std::function<float(char32_t)>; // the width of a character, in any unit

	struct Line {
		size_t begin, end; // the characters on the line, without the line break
		size_t last;       // the last place of the cursor on the line
	};

	TextModel(Advance advance, float width, size_t maxCharacters) : advance_(std::move(advance)), width_(width), max_(maxCharacters) { Wrap(); }

	void Set(std::string_view text) {
		text_   = Clean(DecodeUtf8(text)).substr(0, max_);
		cursor_ = anchor_ = 0;
		Wrap();
		Remember();
	}
	auto Text() const -> std::string { return EncodeUtf8(text_); }
	auto Empty() const -> bool { return text_.empty(); }

	auto Cursor() const -> size_t { return cursor_; }
	auto Selected() const -> bool { return cursor_ != anchor_; }
	auto SelectionBegin() const -> size_t { return std::min(cursor_, anchor_); }
	auto SelectionEnd() const -> size_t { return std::max(cursor_, anchor_); }
	auto SelectedText() const -> std::string { return EncodeUtf8(text_.substr(SelectionBegin(), SelectionEnd() - SelectionBegin())); }

	// ---------------------------------------------------------- editing: these replace the selection

	void Type(char32_t code) {
		if (code >= 0x20 && code != 0x7F) Replace(std::u32string(1, code));
	}
	void NewLine() { Replace(U"\n"); }
	void Paste(std::string_view text) { Replace(Clean(DecodeUtf8(text))); }
	void Backspace(bool word = false) {
		if (!Selected()) anchor_ = word ? WordStart(cursor_) : cursor_ - (cursor_ > 0 ? 1 : 0);
		Replace({});
	}
	void Delete(bool word = false) {
		if (!Selected()) anchor_ = word ? WordEnd(cursor_) : std::min(cursor_ + 1, text_.size());
		Replace({});
	}
	void DeleteSelection() {
		if (Selected()) Replace({});
	}

	// ---------------------------------------------------------- moving: `extend` keeps the other end of the selection

	void Left(bool extend, bool word = false) {
		if (!extend && Selected()) return Place(SelectionBegin(), false);
		Place(word ? WordStart(cursor_) : cursor_ - (cursor_ > 0 ? 1 : 0), extend);
	}
	void Right(bool extend, bool word = false) {
		if (!extend && Selected()) return Place(SelectionEnd(), false);
		Place(word ? WordEnd(cursor_) : cursor_ + 1, extend);
	}
	void Home(bool extend, bool all = false) { Place(all ? 0 : lines_[CursorLine()].begin, extend); }
	void End(bool extend, bool all = false) { Place(all ? text_.size() : lines_[CursorLine()].last, extend); }
	// Up and down keep the place across the screen, also over shorter lines.
	void Up(bool extend) { Vertical(-1, extend); }
	void Down(bool extend) { Vertical(1, extend); }
	void SelectAll() {
		anchor_ = 0;
		cursor_ = text_.size();
		Remember();
	}
	void SelectWord() {
		const size_t at = cursor_;
		anchor_         = at;
		while (anchor_ > 0 && Letter(text_[anchor_ - 1])) --anchor_;
		cursor_ = at;
		while (cursor_ < text_.size() && Letter(text_[cursor_])) ++cursor_;
		Remember();
	}
	void Place(size_t at, bool extend) {
		cursor_ = std::min(at, text_.size());
		if (!extend) anchor_ = cursor_;
		Remember();
	}
	// The place nearest to `x` from the left end of a line, as for a click.
	auto At(size_t line, float x) const -> size_t {
		const Line& at    = lines_[std::min(line, lines_.size() - 1)];
		float       width = 0;
		for (size_t i = at.begin; i < at.last; ++i) {
			const float next = width + advance_(text_[i]);
			if (x < (width + next) / 2) return i;
			width = next;
		}
		return at.last;
	}

	// ---------------------------------------------------------- the lines

	auto Lines() const -> size_t { return lines_.size(); }
	auto LineAt(size_t line) const -> const Line& { return lines_[line]; }
	auto LineText(size_t line) const -> std::string { return EncodeUtf8(text_.substr(lines_[line].begin, lines_[line].end - lines_[line].begin)); }
	auto CursorLine() const -> size_t {
		size_t line = 0;
		while (line + 1 < lines_.size() && lines_[line + 1].begin <= cursor_) ++line;
		return line;
	}
	// The width from the start of a line to a place on it.
	auto Width(size_t line, size_t at) const -> float {
		float width = 0;
		for (size_t i = lines_[line].begin; i < std::min(at, lines_[line].end); ++i) width += advance_(text_[i]);
		return width;
	}

private:
	static auto Letter(char32_t code) -> bool { return code != U' ' && code != U'\n' && code != U',' && code != U'.' && code != U';'; }

	// Line breaks of every kind become '\n', tabs become spaces, and other control characters go away.
	static auto Clean(const std::u32string& text) -> std::u32string {
		std::u32string result;
		for (size_t i = 0; i < text.size(); ++i) {
			const char32_t code = text[i];
			if (code == U'\r') {
				if (i + 1 >= text.size() || text[i + 1] != U'\n') result += U'\n';
			} else if (code == U'\t') {
				result += U' ';
			} else if (code == U'\n' || (code >= 0x20 && code != 0x7F)) {
				result += code;
			}
		}
		return result;
	}

	auto WordStart(size_t at) const -> size_t {
		while (at > 0 && !Letter(text_[at - 1])) --at;
		while (at > 0 && Letter(text_[at - 1])) --at;
		return at;
	}
	auto WordEnd(size_t at) const -> size_t {
		while (at < text_.size() && Letter(text_[at])) ++at;
		while (at < text_.size() && !Letter(text_[at])) ++at;
		return at;
	}

	void Replace(const std::u32string& with) {
		const size_t begin = SelectionBegin(), count = SelectionEnd() - begin;
		const size_t room  = max_ - std::min(max_, text_.size() - count);
		const auto   added = with.substr(0, room);
		text_.replace(begin, count, added);
		cursor_ = anchor_ = begin + added.size();
		Wrap();
		Remember();
	}

	void Remember() {
		const size_t line = CursorLine();
		goal_             = Width(line, cursor_);
	}

	void Vertical(int step, bool extend) {
		const size_t line = CursorLine();
		const float  goal = goal_;
		if (step < 0 && line == 0) {
			Place(0, extend);
		} else if (step > 0 && line + 1 == lines_.size()) {
			Place(text_.size(), extend);
		} else {
			Place(At(step < 0 ? line - 1 : line + 1, goal), extend);
		}
		goal_ = goal;
	}

	// A line breaks after its last space, or in a word that is wider than a line. Spaces can hang over the end.
	void Wrap() {
		lines_.clear();
		size_t begin = 0, space = 0; // space: the place after the last space of the line
		float  width = 0;
		for (size_t i = 0; i < text_.size(); ++i) {
			const char32_t code = text_[i];
			if (code == U'\n') {
				lines_.push_back({ begin, i, i });
				begin = i + 1;
				width = 0;
				continue;
			}
			width += advance_(code);
			if (code == U' ') {
				space = i + 1;
				continue;
			}
			if (width <= width_ || i == begin) continue;
			const size_t end = space > begin ? space : i;
			lines_.push_back({ begin, end, end - 1 });
			begin = end;
			width = 0;
			for (size_t k = begin; k <= i; ++k) width += advance_(text_[k]);
		}
		lines_.push_back({ begin, text_.size(), text_.size() });
	}

	Advance           advance_;
	float             width_;
	size_t            max_;
	std::u32string    text_;
	std::vector<Line> lines_;
	size_t            cursor_ = 0;
	size_t            anchor_ = 0;
	float             goal_   = 0;
};

}
