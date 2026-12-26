// Reads the tab-separated .txt tables of the game, such as levels.txt.
#pragma once

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace d2rl_data {

// The cells point into the text, so the text must live longer than the table.
class Table {
public:
	explicit Table(std::string_view text) {
		while (!text.empty()) {
			const auto end  = text.find('\n');
			auto       line = text.substr(0, end);
			text            = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
			if (line.ends_with('\r')) line.remove_suffix(1);
			rows_.push_back(Split(line));
		}
		if (rows_.empty()) return;
		names_ = std::move(rows_.front());
		rows_.erase(rows_.begin());
	}

	auto RowCount() const -> size_t { return rows_.size(); }

	// The index of a column that must be there. Problem() names the first one that is not.
	auto Column(std::string_view name) -> size_t {
		const auto found = std::find(names_.begin(), names_.end(), name);
		if (found == names_.end() && problem_.empty()) problem_ = "the column " + std::string(name) + " is missing";
		return static_cast<size_t>(found - names_.begin());
	}

	auto Problem() const -> const std::string& { return problem_; }

	auto Text(size_t row, size_t column) const -> std::string_view { return column < rows_[row].size() ? rows_[row][column] : std::string_view {}; }

	// Empty if the cell has no number.
	auto Int(size_t row, size_t column) const -> std::optional<int> {
		const auto cell  = Text(row, column);
		int        value = 0;
		if (std::from_chars(cell.data(), cell.data() + cell.size(), value).ec != std::errc {}) return std::nullopt;
		return value;
	}

private:
	using Cells = std::vector<std::string_view>;

	static auto Split(std::string_view line) -> Cells {
		Cells cells;
		for (;;) {
			const auto tab = line.find('\t');
			cells.push_back(line.substr(0, tab));
			if (tab == std::string_view::npos) return cells;
			line.remove_prefix(tab + 1);
		}
	}

	Cells              names_;
	std::vector<Cells> rows_;
	std::string        problem_;
};

}
