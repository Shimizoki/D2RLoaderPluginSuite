#pragma once

#include "dropdown_scrollbar.hpp"
#include "label.hpp"
#include "layout.hpp"
#include "mouse.hpp"
#include "ui.hpp"

#include <optional>
#include <string>
#include <vector>

namespace d2rl_ui {

// The dropdown of the Options menu. A new selection sends the name of the dropdown as the command.
//
// D2R draws the open list itself. It is 600 units high and has no scale, so there is no scale here. More than 15 items
// need its scrollbar, which D2R puts in the wrong place. DropdownScrollbar corrects that.
//
// The closed box of D2R wraps a long text onto a second line. So its own text is invisible, and a text box over it shows
// the selection on one line, cut with "...". Selected and Select keep that text box up to date.
class Dropdown {
public:
	static constexpr int Width      = 625;
	static constexpr int Height     = 56;
	static constexpr int ListHeight = 600;

	// The closed box can be narrower than the one of the Options menu, which is the default.
	Dropdown(std::string name, int x, int y, std::vector<std::string> items, int width = Width);

	void SetItems(std::vector<std::string> items); // before Json()
	void SetTooltip(std::string tooltip);          // before Json()
	void SetEnabled(const Ui& ui, bool enabled) const;
	auto Json() const -> std::string; // two widgets: the dropdown and its text
	void Bind(const Ui& ui, WidgetHandle panel);
	auto Selected(const Ui& ui) const -> std::optional<int>;
	auto Select(const Ui& ui, int index) const -> bool;

	// Call Update in every UI update while the panel is open, and Closed when the panel closes. They correct the scrollbar.
	void Update(const Ui& ui);
	void Closed(const Ui& ui);

	// True while the list is open. It covers the 600 units below the dropdown.
	auto IsOpen(const Ui& ui) const -> bool;

	// True if the mouse is on the open list. Buttons below the list would take the mouse wheel from it.
	auto MouseOnList(const Ui& ui, const Mouse& mouse) const -> bool;

	// The open list of any dropdown, or NoItem. D2R has one list for all of them, and a press on it must not count for
	// what is under it.
	static auto OpenList(const Ui& ui) -> WidgetHandle;

private:
	static constexpr int RowHeight = 40;

	auto TextName() const -> std::string { return name_ + "Text"; }
	void Show(const Ui& ui, int index) const; // the item in the text box

	std::string              name_;
	Box                      box_;
	std::vector<std::string> items_;
	std::string              tooltip_;
	WidgetHandle             widget_ = NoItem;
	WidgetHandle             shade_  = NoItem; // over a disabled dropdown
	DropdownScrollbar        scrollbar_;
	mutable Label            text_;
};

}
