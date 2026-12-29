// A row of tabs that share a width in equal parts, with art of any size (tab_art.hpp). Tabs can be switched, disabled,
// hidden and renamed while the panel is open. A hidden tab leaves its room to the others. The row does not draw a border
// around the panel below it (border_sprites.hpp), whose top line closes the inactive tabs. It can show a page of
// widgets for the chosen tab, see SetPanel().
//
// Use it like the other controls, and call AddSprites() before TabSprites::Load():
//   tabs.AddSprites(sprites);            // when the plugin loads
//   layout.Add(tabs.Json(sprites));      // in the layout, with the border of the panel below as the second argument
//   tabs.Bind(ui, panel);                // after every open
//   tabs.OnCommand(ui, command);         // for every click
// It keeps its state while the panel is closed. Before the first Bind() the setters change only the state, so their `ui`
// can be empty.
#pragma once

#include "layout.hpp"
#include "placeable.hpp"
#include "tab_sprites.hpp"
#include "ui.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace d2rl_ui {

class TabList {
public:
	// `name` must be unique in the panel. The row starts at `x`, `y` and is `width` wide.
	TabList(std::string name, std::vector<std::string> texts, int x, int y, int width, int height = TabArt::Height);

	void AddSprites(TabSprites& sprites) const;

	// Of the labels, a size of the game such as "$MediumLargeFontSize". Before Json().
	void SetTextSize(const char* size) { textSize_ = size; }

	// For pages below the tabs: the panel that they share, before the layout is built. Put PageJson() of every tab in the
	// layout, and only the page of the chosen tab is on the screen. The positions of the children are relative to the panel.
	void SetPanel(const Box& panel);
	auto PageJson(size_t tab, const std::vector<std::string>& children) const -> std::string;
	// `panel` is the border of the panel below the row. It goes over the unchosen tabs, so that its top line closes them,
	// and under the chosen one and its marker.
	auto Json(const TabSprites& sprites, const std::vector<std::string>& panel = {}) const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);

	// The index of the clicked tab, which is now chosen. Nothing if the command is not from a tab of this row.
	auto OnCommand(const Ui& ui, std::string_view command) -> std::optional<size_t>;

	// Nothing only while no tab is both shown and enabled. Hiding or disabling the chosen tab chooses a neighbor.
	auto Chosen() const -> std::optional<size_t> { return chosen_; }
	void Choose(const Ui& ui, size_t tab);

	// The next tab to the left (-1) or right (+1) that can be chosen, around the ends. For the shoulder buttons of a
	// controller (bumpers.hpp). False if there is no other.
	auto Step(const Ui& ui, int direction) -> bool;

	void SetShown(const Ui& ui, size_t tab, bool shown);
	void SetEnabled(const Ui& ui, size_t tab, bool enabled);
	void SetText(const Ui& ui, size_t tab, std::string text);

private:
	// A button cannot change its art, so each tab has its widgets once for each width that it can get.
	struct Variant {
		int          width;
		std::string  command;
		Placeable    idle, gray, active; // one at most is on the screen
		WidgetHandle labels[3] { NoItem, NoItem, NoItem };
	};
	struct Item {
		std::string          text;
		bool                 shown = true, enabled = true;
		std::vector<Variant> variants;
		std::optional<Placeable> page {};
	};

	auto Usable(size_t tab) const -> bool { return tab < items_.size() && items_[tab].shown && items_[tab].enabled; }
	auto Height() const -> int { return height_ + TabArt::Shadow; } // of a picture
	void Arrange(); // moves the containers to where the state puts them
	void Apply(const Ui& ui);

	std::string           name_;
	std::vector<Item>     items_;
	std::optional<size_t> chosen_;
	int                   x_, y_, width_, height_;
	const char*           textSize_ = "$SmallFontSize";
	bool                  bound_ = false; // there are widgets to move
};

}
