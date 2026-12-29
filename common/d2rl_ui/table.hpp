// A fixed header of column titles over a List (design/table). A sortable column has two arrows, and its title can be
// clicked. The table holds no data and sorts nothing: the plugin keeps the order and sorts its rows.
//
//   ui::Table table { "Monsters", box, {
//       { .key = "name", .title = "Monster", .least = 300, .sortable = true },
//       { .key = "kills", .title = "Kills", .width = 300, .align = ui::table::Align::Right, .sortable = true, .firstDescending = true },
//   } };
//   table.Rows().SetFill([](int slot, int item) { ... });
//   layout.Add(table.Json([](int slot, const std::vector<ui::Box>& cells) -> std::vector<std::string> { ... }));
//
// Call Bind after every open, then SetSort and Rows().SetCount. Everything about the rows is Rows(), a List: its
// SetCount, Frame, OnCommand, SetCovered, Closed and ScrollInput::Add. A header cell can hold other widgets in place of
// a title (Column::header); the plugin binds them and handles their clicks.
#pragma once

#include "label.hpp"
#include "layout.hpp"
#include "list.hpp"
#include "sort_arrows.hpp"
#include "table_model.hpp"
#include "theme.hpp"
#include "ui.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace d2rl_ui {

// The defaults are those of the game. Replace single ones for a panel where they look wrong.
struct TableStyle {
	int       headerHeight  = theme::TableHeader;
	int       headerGap     = theme::TableHeaderGap; // to the first row
	int       cellPadding   = theme::TableCellPadding;
	int       columnGap     = theme::ColumnGap;
	int       arrowGap      = theme::TableArrowGap;
	TextStyle title         = { "$FontColorGoldYellow", "$MediumLargeFontSize", "left", true, "Formal" };
	int       titlePoints   = theme::TableTitlePoints; // the number of title.size. It sizes the arrows
	ListStyle rows          = { .rowHeight = theme::TableRow, .gap = 0 };
};

class Table {
public:
	using RowJson = std::function<std::vector<std::string>(int slot, const std::vector<Box>& cells)>; // positions are relative to the row

	// The box is the whole table: the header, and the list below it.
	Table(std::string id, const Box& box, std::vector<table::Column> columns, const TableStyle& style = {});

	auto Rows() -> List& { return list_; }
	auto Rows() const -> const List& { return list_; }
	auto Cells() const -> std::vector<Box>; // of a row, one for each column

	// Call once when the plugin loads. The arrows are then placed by the letter widths of the game's font, and otherwise
	// by an estimate that leaves a gap after narrow letters.
	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) { context_ = context, resources_ = resources; }

	// Takes the titles that are keys of these strings from them. Before Json().
	template <class Strings> void Localize(const Strings& from) {
		for (size_t i = 0; i < columns_.size(); ++i) {
			if (!from.Has(columns_[i].title)) continue;
			texts_[i] = from.Get(columns_[i].title);
			refs_[i]  = from.Ref(columns_[i].title);
		}
	}

	auto Json(const RowJson& row, std::string_view empty = {}) const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);
	void SetSort(const Ui& ui, const std::optional<table::Sort>& sort) const; // shows it on the arrows
	void SetTitle(const Ui& ui, std::string_view column, const std::string& text);

	// A click on a title or an arrow of the header. True if it changed `sort`. Scroll to the top after sorting.
	auto OnSort(std::string_view command, std::optional<table::Sort>& sort) const -> bool;

private:
	auto Name(const char* part, size_t column) const -> std::string { return id_ + part + std::to_string(column); }
	auto Heads() const -> std::vector<table::Head>;
	auto WordWidth(const std::string& text) const -> int; // of a title, with the font if it is read
	auto ArrowScale() const -> float { return theme::TableArrowScale * static_cast<float>(style_.titlePoints) / theme::TableTitlePoints; }
	auto ButtonBox(const table::Head& head) const -> Box;
	auto ArrowsBox(const table::Head& head) const -> Box;
	void Place(const Ui& ui, WidgetHandle panel, size_t column, const table::Head& head) const; // moves the button and arrows

	std::string                id_;
	Box                        box_;
	std::vector<table::Column> columns_;
	TableStyle                 style_;
	List                       list_;
	std::vector<std::string>   texts_, refs_; // of the titles: as they read, and as the layout wants them
	std::vector<Label>         titles_;
	std::vector<SortArrows>    arrows_; // one for each column, only used for the sortable ones
	WidgetHandle               panel_ = NoItem;

	const D2RL::PluginContext*   context_   = nullptr;
	const D2RL::ResourceService* resources_ = nullptr;
};

}
