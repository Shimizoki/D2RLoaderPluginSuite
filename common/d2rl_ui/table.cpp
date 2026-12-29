#include "table.hpp"

#include "font_metrics.hpp"
#include "game_art.hpp"

#include <map>
#include <utility>

namespace d2rl_ui {

namespace {

auto ListBox(const Box& box, const TableStyle& style) -> Box {
	const int above = style.headerHeight + style.headerGap;
	return { box.x, box.y + above, box.width, box.height - above };
}

// The font that the game draws a face with, read once. It can be one that is not Loaded().
auto Font(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* face) -> const FontMetrics& {
	static std::map<std::string, FontMetrics> fonts;
	const std::string path = face != nullptr && std::string_view(face) == "Formal" ? "data/hd/ui/fonts/formal436bt.ttf" : "data/hd/ui/fonts/exocetblizzardot-medium.otf";
	auto found = fonts.find(path);
	if (found == fonts.end()) {
		found = fonts.emplace(path, FontMetrics(game_art::ReadFile(context, resources, path.c_str()))).first;
		if (!found->second.Loaded()) context->LogWarn(("UI: could not read " + path + ". Sort arrows are placed by an estimate.").c_str());
	}
	return found->second;
}

}

Table::Table(std::string id, const Box& box, std::vector<table::Column> columns, const TableStyle& style)
    : id_(std::move(id)), box_(box), columns_(std::move(columns)), style_(style), list_(id_, ListBox(box, style), style.rows) {
	for (size_t i = 0; i < columns_.size(); ++i) {
		texts_.push_back(columns_[i].title);
		refs_.push_back(columns_[i].title);
		titles_.emplace_back(Name("Title", i));
		arrows_.emplace_back(Name("Sort", i), Position {}); // placed by Json, when the titles are known
	}
}

auto Table::Cells() const -> std::vector<Box> {
	auto cells = table::Cells(list_.RowWidth(), columns_, style_.cellPadding, style_.columnGap);
	for (Box& cell : cells) cell.height = style_.rows.rowHeight;
	return cells;
}

auto Table::WordWidth(const std::string& text) const -> int {
	if (context_ != nullptr && panel_ != NoItem && game_art::CanRead(context_, resources_)) {
		if (const FontMetrics& font = Font(context_, resources_, style_.title.face); font.Loaded()) {
			return static_cast<int>(font.Width(text) * static_cast<float>(style_.titlePoints) * theme::UnitsPerPoint + 0.5F);
		}
	}
	// Without the font: three quarters of the size for a letter, and an em for a wide one.
	return flex::TextWidth(text, style_.titlePoints * 3 / 4, static_cast<int>(static_cast<float>(style_.titlePoints) * theme::UnitsPerPoint));
}

auto Table::Heads() const -> std::vector<table::Head> {
	std::vector<int> words;
	for (const std::string& text : texts_) words.push_back(WordWidth(text));
	return table::Heads(columns_, Cells(), words, { SortArrows::WidthAt(ArrowScale()), style_.arrowGap });
}

auto Table::ButtonBox(const table::Head& head) const -> Box { return { box_.x + head.button.x, box_.y, head.button.width, style_.headerHeight }; }

auto Table::ArrowsBox(const table::Head& head) const -> Box {
	const int height = SortArrows::HeightAt(ArrowScale());
	return { box_.x + head.arrows, box_.y + (style_.headerHeight - height) / 2, SortArrows::WidthAt(ArrowScale()), height };
}

void Table::Place(const Ui& ui, WidgetHandle panel, size_t column, const table::Head& head) const {
	const auto move = [&](const std::string& name, const Box& box) {
		const D2RL::Widgets::Rect rect { box.x, box.y, box.width, box.height };
		(void)ui.widgets->setWidgetRect(ui.context, ui.Find(panel, name), &rect);
	};
	move(Name("Sort", column), ButtonBox(head));
	move(Name("Arrows", column), ArrowsBox(head));
}

auto Table::Json(const RowJson& row, std::string_view empty) const -> std::string {
	const std::vector<Box> cells = Cells();
	std::vector<std::string> parts { list_.Json([&](int slot, const Box&) { return row(slot, cells); }, empty) };

	// The header is after the list, so that a control in it that opens downwards is over the rows.
	const auto heads = Heads();
	for (size_t i = 0; i < columns_.size(); ++i) {
		const table::Column& column = columns_[i];
		const table::Head&   head   = heads[i];
		if (column.header) {
			for (auto& part : column.header({ box_.x + cells[i].x, box_.y, cells[i].width, style_.headerHeight })) parts.push_back(std::move(part));
			continue;
		}
		if (head.title.width == 0) continue;
		TextStyle text = style_.title;
		text.align     = column.align == table::Align::Right ? "right" : "left";
		parts.push_back(TextBox(Name("Title", i), { box_.x + head.title.x, box_.y, head.title.width, style_.headerHeight }, refs_[i], text));
		if (!column.sortable) continue;
		// A button without a picture, as the names in the Key bindings are. It is over the title, so it also has to show
		// the whole of a title that is cut.
		Fields fields(ButtonBox(head));
		fields.Text("sound", "cursor_menu_select_hd");
		if (head.cut) fields.Tooltip(refs_[i]);
		parts.push_back(Element("ButtonWidget", Name("Sort", i), fields));
		// In a box of their own, which can move: D2R does not keep the scale of a moved button.
		parts.push_back(Container(Name("Arrows", i), ArrowsBox(head), { SortArrows(Name("Sort", i), {}, ArrowScale()).Json() }));
	}
	return Join(parts);
}

void Table::Bind(const Ui& ui, WidgetHandle panel) {
	list_.Bind(ui, panel);
	panel_ = panel; // the panel is open, so the files of the game can be read
	const auto heads = Heads();
	for (size_t i = 0; i < columns_.size(); ++i) {
		if (columns_[i].header || heads[i].title.width == 0) continue;
		titles_[i].Bind(ui, panel);
		if (!columns_[i].sortable) continue;
		(void)ui.Connect(panel, Name("Sort", i));
		arrows_[i].Bind(ui, panel);
		Place(ui, panel, i, heads[i]);
	}
}

void Table::SetSort(const Ui& ui, const std::optional<table::Sort>& sort) const {
	using State = SortArrows::State;
	for (size_t i = 0; i < columns_.size(); ++i) {
		if (!columns_[i].sortable) continue;
		const bool own = sort && sort->column == columns_[i].key;
		arrows_[i].Set(ui, !own ? State::Off : sort->descending ? State::Down : State::Up);
	}
}

void Table::SetTitle(const Ui& ui, std::string_view column, const std::string& text) {
	for (size_t i = 0; i < columns_.size(); ++i) {
		if (columns_[i].key != column) continue;
		titles_[i].Set(ui, text);
		texts_[i] = text;
		if (columns_[i].sortable && panel_ != NoItem) Place(ui, panel_, i, Heads()[i]);
	}
}

auto Table::OnSort(std::string_view command, std::optional<table::Sort>& sort) const -> bool {
	if (list_.Covered()) return false; // a click on a dropdown list can reach the header below it
	for (size_t i = 0; i < columns_.size(); ++i) {
		if (!columns_[i].sortable) continue;
		const auto arrow = arrows_[i].Clicked(command);
		if (arrow == SortArrows::State::Off && command != Name("Sort", i)) continue;
		sort = arrow == SortArrows::State::Off ? table::ByTitle(sort, columns_[i]) : table::ByArrow(sort, columns_[i], arrow == SortArrows::State::Down);
		return true;
	}
	return false;
}

}
