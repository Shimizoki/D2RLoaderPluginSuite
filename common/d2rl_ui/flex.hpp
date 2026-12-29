// The layout rules of the setting rows. No game or SDK dependencies.
#pragma once

#include "theme.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace d2rl_ui::flex {

enum class Variant {
	Inline,  // label left, control right
	Stacked, // label on top, control below
	Leading, // checkbox left, text right
};

struct Fit {
	Variant variant;
	int     width; // of the control
};

// A row is a label with flex 1 and a minimum width, and a control with a preferred and a least width.
constexpr auto Resolve(int width, int preferred, int least) -> Fit {
	if (width - theme::ColumnGap - preferred >= theme::LabelMin) return { Variant::Inline, preferred };
	if (width - theme::ColumnGap - least >= theme::LabelMin) return { Variant::Inline, width - theme::ColumnGap - theme::LabelMin };
	return { Variant::Stacked, std::min(preferred, width - theme::Indent) };
}

// The lines that a text takes in a box of this width, by counting characters. Chinese, Japanese and Korean characters
// are wider, and a line can break between any two of them. An "@" key of a string table counts as one line, because its
// text is not known: translate it first, as Form::Localize does.
constexpr auto Lines(std::string_view text, int width, int narrow = theme::CharWidth, int broad = theme::WideCharWidth) -> int {
	if (text.starts_with('@')) return 1;
	int  lines = 1, used = 0;
	bool space = false; // before the next word
	for (size_t i = 0; i < text.size();) {
		const auto lead = static_cast<unsigned char>(text[i]);
		if (lead == '\n') {
			++lines;
			used  = 0;
			space = false;
			++i;
			continue;
		}
		if (lead == ' ') {
			space = used > 0;
			++i;
			continue;
		}
		// One wide character, or a word of the other ones. In UTF-8, the wide scripts start at the byte 0xE2.
		const bool wide   = lead >= 0xE3;
		int        length = 0;
		do {
			const auto first = static_cast<unsigned char>(text[i]);
			i += first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : first >= 0xC0 ? 2 : 1;
			length += wide ? broad : narrow;
		} while (!wide && i < text.size() && text[i] != ' ' && text[i] != '\n' && static_cast<unsigned char>(text[i]) < 0xE3);
		const int gap = space ? narrow : 0;
		if (used > 0 && used + gap + length > width) {
			++lines;
			used = length;
		} else {
			used += gap + length;
		}
		space = false;
	}
	return lines;
}

// The width of a text on one line, estimated as Lines does.
constexpr auto TextWidth(std::string_view text, int narrow = theme::CharWidth, int broad = theme::WideCharWidth) -> int {
	int width = 0;
	for (size_t i = 0; i < text.size();) {
		const auto lead = static_cast<unsigned char>(text[i]);
		i += lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
		width += lead >= 0xE3 ? broad : narrow;
	}
	return width;
}

// A column of a list row. A fixed one has a width. The others share what is left, and keep at least `least`.
struct Column {
	int  width = 0; // 0 for a flexible column
	int  least = 0; // of a flexible column
	bool wraps = false; // goes to a second line when the columns do not fit
};

struct Cell {
	int x = 0, width = 0, line = 0;
};

// Places the columns of a row, left to right. The columns that can wrap go to a second line only if the least widths
// do not fit on one. A flexible column alone on a line can be narrower than its least width.
inline auto Columns(int width, const std::vector<Column>& columns, int gap = theme::ColumnGap) -> std::vector<Cell> {
	const auto need = [&](const Column& column) { return column.width > 0 ? column.width : column.least; };
	int        total = columns.empty() ? 0 : -gap;
	for (const Column& column : columns) total += need(column) + gap;

	std::vector<Cell> cells(columns.size());
	for (int line = 0; line < 2; ++line) {
		const auto here = [&](const Column& column) { return (total > width && column.wraps) == (line == 1); };
		int        fixed = 0, flexible = 0, count = 0;
		for (const Column& column : columns) {
			if (!here(column)) continue;
			++count;
			if (column.width > 0) fixed += column.width;
			else ++flexible;
		}
		if (count == 0) continue;
		const int share = flexible > 0 ? std::max(0, (width - fixed - (count - 1) * gap) / flexible) : 0;
		int       x     = 0;
		for (size_t i = 0; i < columns.size(); ++i) {
			if (!here(columns[i])) continue;
			cells[i] = { x, columns[i].width > 0 ? columns[i].width : share, line };
			x += cells[i].width + gap;
		}
	}
	return cells;
}

// A row is never lower than its text.
constexpr auto TextHeight(int lines, int least) -> int { return std::max(least, lines * theme::LineHeight + 2 * theme::LabelPad); }

}
