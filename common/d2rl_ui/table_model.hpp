// The columns, header places and sort order of a Table (design/table). No game or SDK dependencies.
#pragma once

#include "flex.hpp"
#include "layout.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace d2rl_ui::table {

enum class Align { Left, Right };

struct Column {
	std::string key;
	std::string title;       // a text or a key of the strings. Empty for none
	int         width = 0;   // 0 for a flexible column
	int         least = 0;   // of a flexible column
	Align       align = Align::Left;
	bool        sortable        = false;
	bool        firstDescending = false; // the order of the first click on the title: numbers, mostly
	// Any widgets in place of the title, at the place of its header cell (from the center of the panel, as the table).
	// The caller binds them and handles their clicks.
	std::function<std::vector<std::string>(const Box& cell)> header;
};

struct Sort {
	std::string column;
	bool        descending = false;
	auto operator==(const Sort&) const -> bool = default;
};

// A click on the title of a column: its first order, then the other one, then none.
inline auto ByTitle(const std::optional<Sort>& now, const Column& column) -> std::optional<Sort> {
	if (!now || now->column != column.key) return Sort { column.key, column.firstDescending };
	if (now->descending == column.firstDescending) return Sort { column.key, !column.firstDescending };
	return std::nullopt;
}

// A click on an arrow: that order. A click on the order that is set removes it.
inline auto ByArrow(const std::optional<Sort>& now, const Column& column, bool descending) -> std::optional<Sort> {
	const Sort wanted { column.key, descending };
	if (now == wanted) return std::nullopt;
	return wanted;
}

// The boxes of the columns in a row of this width, from the left of the row. Only x and width are set.
inline auto Cells(int width, const std::vector<Column>& columns, int padding, int gap) -> std::vector<Box> {
	std::vector<flex::Column> wanted;
	for (const Column& column : columns) wanted.push_back({ column.width, column.least });
	std::vector<Box> cells;
	for (const flex::Cell& cell : flex::Columns(width - 2 * padding, wanted, gap)) cells.push_back({ padding + cell.x, 0, cell.width, 0 });
	return cells;
}

struct HeadMetrics {
	int arrowWidth = 31;
	int arrowGap   = 12; // between a title and its arrows
};

// The header of one column. All x are from the left of the row.
struct Head {
	Box  title;          // of the text. Empty without one
	Box  button;         // the click target of a sortable title: the word and its arrows
	int  arrows = 0;     // the left of the arrows of a sortable column
	bool cut    = false; // the title is likely too long, and ends in "..."
};

// `words` are the widths of the titles on the screen, one for each column.
inline auto Heads(const std::vector<Column>& columns, const std::vector<Box>& cells, const std::vector<int>& words, const HeadMetrics& metrics = {}) -> std::vector<Head> {
	const size_t      count = columns.size();
	std::vector<Head> heads(count);
	std::vector<int>  left(count), right(count);
	std::vector<bool> taken(count, false);
	for (size_t i = 0; i < count; ++i) left[i] = cells[i].x, right[i] = cells[i].x + cells[i].width;

	// A title spreads over the neighbors that have nothing in their header: a right aligned one to the left, the others
	// to the right. The right aligned ones choose first.
	const auto free = [&](size_t i) { return !taken[i] && columns[i].title.empty() && !columns[i].header && !columns[i].sortable; };
	for (const Align align : { Align::Right, Align::Left }) {
		for (size_t i = 0; i < count; ++i) {
			if (columns[i].title.empty() || columns[i].header || columns[i].align != align) continue;
			if (align == Align::Right) {
				for (size_t j = i; j > 0 && free(j - 1); --j) taken[j - 1] = true, left[i] = cells[j - 1].x;
			} else {
				for (size_t j = i + 1; j < count && free(j); ++j) taken[j] = true, right[i] = cells[j].x + cells[j].width;
			}
		}
	}

	for (size_t i = 0; i < count; ++i) {
		const Column& column = columns[i];
		if (column.header || (column.title.empty() && !column.sortable)) continue;
		Head&      head   = heads[i];
		const int  arrows = column.sortable ? metrics.arrowWidth + metrics.arrowGap : 0;
		const int  room   = std::max(0, right[i] - left[i] - arrows);
		const int  wanted = words[i];
		const int  word   = std::min(wanted, room);
		head.cut   = wanted > room;
		head.title = { left[i], 0, room, 0 };
		if (!column.sortable) continue;
		if (column.align == Align::Left) {
			head.arrows = left[i] + word + metrics.arrowGap;
			head.button = { left[i], 0, word + arrows, 0 };
		} else {
			head.arrows = right[i] - metrics.arrowWidth;
			head.button = { right[i] - word - arrows, 0, word + arrows, 0 };
		}
	}
	return heads;
}

}
