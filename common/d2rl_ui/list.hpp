// A list of any length in a fixed place (design/scroll-list). Only the rows that fit are widgets: scrolling changes
// what they show. The rows are called slots, and the things in the list are items.
//
//   ui::List list { "Rules", { x, y, 815, 690 }, { .rowHeight = 76, .gap = 6 } };
//   list.SetFill([](int slot, int item) { names[slot].Set(Gui, NameOf(item)); });
//   layout.Add(list.Json([](int slot, const ui::Box& row) -> std::vector<std::string> { ... })); // one time for each slot
//
// Call Bind after every open, then SetCount. In every UI update call Mouse::Update() and Frame(). Pass clicks to
// OnCommand, and Closed when the panel closes. A click on a control of a row must go through ItemOf(slot).
// The mouse wheel and a controller come from ScrollInput.
#pragma once

#include "layout.hpp"
#include "mouse.hpp"
#include "placeable.hpp"
#include "scroll_bar.hpp"
#include "ui.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace d2rl_ui {

// An invisible box over a whole panel. Add it to every layout with a list: the wheel then does not go on to the game
// anywhere on the panel.
auto WheelSurface(const Box& box) -> std::string;

// For a panel with a WheelSurface and no list: the wheel then does nothing on it (ScrollInput::Add). A closed dropdown
// lets the wheel through to the game otherwise.
class WheelBlock {
public:
	void Bind(const Ui& ui, WidgetHandle panel);
	void Closed() { ui_.reset(); }
	auto Contains(const D2RL::Widgets::Point& point) const -> bool;

private:
	std::optional<Ui> ui_; // while the panel is open
	WidgetHandle      surface_ = NoItem;
};

namespace card {
struct Art;
}

struct ListStyle {
	int  rowHeight = 76;
	int  gap       = 6;
	int  wheelRows = 0;     // of one wheel notch, 0 for the vanilla amount
	bool card      = false; // the list-item art behind each row. It needs rowHeight theme::CardHeight and List::Load
	// Or a card built from a row art (card_build.hpp), of any row height. It needs List::Load.
	const card::Art* art = nullptr;
};

class List {
public:
	static constexpr int Gutter = 8; // between the rows and the scrollbar

	using RowJson = std::function<std::vector<std::string>(int slot, const Box& row)>; // positions are relative to the row
	using Fill    = std::function<void(int slot, int item)>;

	List(std::string id, const Box& box, const ListStyle& style = {});

	auto Slots() const -> int { return static_cast<int>(rows_.size()); }
	auto RowWidth() const -> int { return box_.width - Gutter - scroll::Width; }
	auto Id() const -> const std::string& { return id_; }

	// For card art. Call once when the plugin loads.
	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);

	void SetFill(Fill fill) { fill_ = std::move(fill); }
	// `empty` is shown when there are no items. It can be a key of the strings.
	auto Json(const RowJson& row, std::string_view empty = {}) const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);

	void SetCount(const Ui& ui, int count); // keeps the position, as far as the new count allows, and refreshes
	void Refresh(const Ui& ui);             // fills the slots again
	auto Count() const -> int { return count_; }
	auto First() const -> int { return bar_.First(); }
	auto ItemOf(int slot) const -> std::optional<int>;
	void ScrollToTop(const Ui& ui);
	void EnsureVisible(const Ui& ui, int item);
	// While a dropdown list is open. The rows stay on the screen and the wheel still moves them, but the list takes no
	// mouse or controller. The controls of the rows are the caller's: ignore their clicks and drags, and keep buttons off
	// the mouse.
	void SetCovered(bool covered) { covered_ = covered; }
	auto Covered() const -> bool { return covered_; }

	// These return true if the list moved, and it is then filled again. Set the mouse aside with Mouse::Reset() after
	// that, so that a press on one item does not go on to the next one.
	auto Frame(const Ui& ui, const Mouse& mouse) -> bool;
	auto OnCommand(const Ui& ui, std::string_view command) -> bool; // true if the command is from its arrows
	auto Scroll(int rows) -> bool;                                 // with the Ui of the last Bind

	// A wheel turn at a point, in the coordinates of getWidgetScreenRect. True if the list takes it.
	auto Wheel(const D2RL::Widgets::Point& point, int steps) -> bool;
	auto OnPanel(const D2RL::Widgets::Point& point) const -> bool; // on the WheelSurface of its panel
	auto IsOpen() const -> bool { return ui_.has_value() && !covered_; }
	void Closed();

private:
	auto SlotName(int slot) const -> std::string { return id_ + "Row" + std::to_string(slot); }
	auto SlotBox(int slot) const -> Box;
	auto Contains(WidgetHandle widget, const D2RL::Widgets::Point& point) const -> bool;

	std::string            id_;
	Box                    box_;
	ListStyle              style_;
	ScrollBar              bar_;
	std::vector<Placeable> rows_;
	Placeable              empty_;
	Fill                   fill_;
	std::optional<Ui>      ui_; // while the panel is open
	WidgetHandle           area_    = NoItem;
	WidgetHandle           surface_ = NoItem; // of the panel
	int                    count_   = 0;
	bool                   covered_ = false;
	bool                   held_    = false; // the mouse button is down

	const D2RL::PluginContext*   context_   = nullptr;
	const D2RL::ResourceService* resources_ = nullptr;
	std::string                  pluginId_;
	std::string                  sprite_; // of the card
};

}
