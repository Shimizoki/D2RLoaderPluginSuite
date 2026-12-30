// Setting rows: labelled controls in sections that look like the Options menu, and lay themselves out to the width.
// Components are controlled, as in React: a row reads its value with `get` and writes it with `set`.
//
//   namespace form = d2rl_ui::form;
//   form::Form page { "Drops", { x, y, 815, 1070 }, {
//       form::Section("Applies to", {
//           form::Toggle("Monsters", "Monsters", { getMonsters, setMonsters }),
//           form::Slider("Extra", "Multiplier", { 10, 40 }, Format, { getExtra, setExtra }).Tooltip("...").Visible(isShown),
//       }),
//   } };
//
// Labels, tooltips, buttons and dropdown items can be keys of the plugin's strings: call Localize before Json.
//
// Put Json() in the layout, and call Bind, Frame, OnCommand and Closed from the panel. The values are on the screen
// after Bind; call Refresh when they change from outside. The id of a row is unique in its form, and the id of a form
// in its panel.
#pragma once

#include "button.hpp"
#include "checkbox.hpp"
#include "dropdown.hpp"
#include "flex.hpp"
#include "heading.hpp"
#include "label.hpp"
#include "layout.hpp"
#include "mouse.hpp"
#include "placeable.hpp"
#include "slider.hpp"
#include "ui.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace d2rl_ui::form {

struct Bool {
	std::function<bool()>     get;
	std::function<void(bool)> set;
};

struct Int {
	std::function<int()>     get;
	std::function<void(int)> set;
};

using When = std::function<bool()>;

// A part of a form. Make one with the functions below.
struct Node {
	enum class Kind { Section, Group, Toggle, Slider, Select, Action, Value, Text };

	Kind                         kind = Kind::Toggle;
	std::string                  id;
	std::string                  label; // the title of a section
	std::string                  tooltip;
	When                         visible, enabled; // empty for always
	std::optional<flex::Variant> layout;
	bool                         card       = false;
	bool                         alternative = false;
	int                          labelLines = 0; // 0 to estimate
	int                          valueWidth = theme::SliderValue; // of a slider
	std::vector<Node>            children;
	int                          columns = 1;
	Bool                         flag;
	Int                          number;
	Range                        range;
	d2rl_ui::Slider::Format      format;
	std::vector<std::string>     items;
	std::string                  button;
	std::function<void()>        action;
	std::function<std::string()> text;
	std::function<std::string()> title;  // a label that changes
	std::function<Range()>       limits; // a slider range that changes

	auto Tooltip(std::string value) -> Node& { tooltip = std::move(value); return *this; } // of the control
	auto Visible(When when) -> Node& { visible = std::move(when); return *this; }          // a hidden row takes no room
	auto Enabled(When when) -> Node& { enabled = std::move(when); return *this; }
	// Only shows while the row before it does not, so it adds no height to the form before the first Refresh: a
	// ScrollArea then does not scroll for room that is never used. Give both rows a Visible().
	auto Alternative() -> Node& { alternative = true; return *this; }
	auto Layout(flex::Variant variant) -> Node& { layout = variant; return *this; } // Leading is for toggles only
	auto Card() -> Node& { card = true; return *this; }                             // on the list art, needs Form::Load
	auto LabelLines(int lines) -> Node& { labelLines = lines; return *this; }
	// The label is then this. The one given to the row is only used to estimate its lines.
	auto Title(std::function<std::string()> label_) -> Node& { title = std::move(label_); return *this; }
	auto ValueWidth(int width) -> Node& { valueWidth = width; return *this; }               // for long values of a slider
	auto Limits(std::function<Range()> now) -> Node& { limits = std::move(now); return *this; } // of a slider
};

auto Section(std::string title, std::vector<Node> rows) -> Node;
auto Group(int columns, std::vector<Node> rows) -> Node; // equal columns; its toggles have the text on the right
auto Toggle(std::string id, std::string label, Bool value) -> Node;
auto Slider(std::string id, std::string label, const Range& range, d2rl_ui::Slider::Format format, Int value) -> Node;
auto Select(std::string id, std::string label, std::vector<std::string> items, Int value) -> Node;
auto Action(std::string id, std::string label, std::string button, std::function<void()> action) -> Node;
auto Value(std::string id, std::string label, std::function<std::string()> text) -> Node; // read only
auto Text(std::string id, std::string text) -> Node; // small text across the form, for a hint

// A text as a layout wants it, and as it reads in the language of the game.
struct Words {
	std::string ref, text;
};

// The heights of a form. The defaults are those of the Options menu; lower them for a panel with many rows.
// The head of a section is not one of them: its title is centered in it, so another height moves the title
// against its divider, and headings no longer match between forms.
struct Metrics {
	int row  = theme::Row;
	int gap  = theme::SectionGap; // between sections
};

class Form {
public:
	// The rows fill the width of the box. Its height is not used to place them: see Height().
	Form(std::string id, const Box& box, std::vector<Node> nodes, const Metrics& metrics = {});

	// For the art that is cut to width: section dividers and Card(). Call once when the plugin loads.
	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);

	// Takes the texts of the form that are keys of these strings from them, and sizes the rows for the language of the
	// game. Call it in the function that builds the layout, before Json(). `from` must live as long as the form.
	template <class Strings> void Localize(const Strings& from) {
		SetTranslation([&from](const std::string& key) { return from.Has(key) ? Words { from.Ref(key), from.Get(key) } : Words { key, key }; });
	}
	void SetTranslation(std::function<Words(const std::string&)> translate);

	void SetItems(std::string_view row, std::vector<std::string> items); // of a select, before Json()
	// Lays the rows out again at another width, before Json(). `scrolls` if the form is in a view that scrolls, so
	// that it can be higher than its box. ScrollArea::Json(form) calls this.
	void SetWidth(int width, bool scrolls = false);
	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel); // call after every open
	void Refresh(const Ui& ui);                  // values, visibility, and enabled
	void Reformat();                             // the next Refresh writes the slider values again

	// While a dropdown list is open, or on it. Buttons of the panel below a list must not take the mouse then.
	auto ListOpen() const -> bool { return listOpen_; }
	auto MouseOnList(const Ui& ui, const Mouse& mouse) const -> bool;

	// Call in every UI update while the panel is open, after Mouse::Update(). True if a drag changed a value.
	auto Frame(const Ui& ui, const Mouse& mouse) -> bool;

	// Handles a click or a selection. False if the command is not from this form.
	auto OnCommand(const Ui& ui, std::string_view command) -> bool;

	void Closed(const Ui& ui);

	auto Height() const -> int { return height_; } // of the visible rows

private:
	struct Row {
		Node                             node;
		std::string                      name;
		flex::Variant                    variant = flex::Variant::Inline;
		int                              width = 0, height = 0; // of its cell
		std::optional<Placeable>         place;
		std::optional<d2rl_ui::Checkbox> checkbox;
		std::optional<d2rl_ui::Slider>   slider;
		std::optional<d2rl_ui::Dropdown> dropdown;
		std::optional<d2rl_ui::Button>   button;
		std::optional<d2rl_ui::Label>    value;
		std::optional<d2rl_ui::Label>    title, titleOff; // of a label that changes
		std::optional<Range>             range;           // of the slider now
		std::vector<std::string>         children; // of its layout
		WidgetHandle                     label = NoItem, labelOff = NoItem;
		std::optional<bool>              enabled; // as on the screen
		bool                             shown = true;
		std::string                      sprite; // of the card, once made
	};
	struct Entry { // one row, or the rows of a group
		int              columns = 1;
		std::vector<Row> rows;
		When             visible, enabled;
	};
	struct Block { // a section
		std::string              name, title;
		std::optional<Placeable> head;
		std::optional<Heading>   heading; // in the head
		int                      headHeight = 0; // higher for a title of two lines
		std::vector<Entry>       entries;
		When                     visible, enabled;
	};

	void Layout(); // makes the controls of all rows
	void Build(Row& row, int controlColumn);
	auto Translated(const std::string& key) const -> Words;
	// Places the rows that are shown. With `ask` off all of them are, and no function of the plugin is called.
	void Arrange(bool ask = true);
	void CutArt(const Ui& ui, WidgetHandle panel, const std::string& widget, const char* file, const Box& place, const std::string& name, std::string& sprite) const;

	std::function<Words(const std::string&)> translate_;

	std::string        id_;
	Box                box_;
	bool               scrolls_ = false;
	Metrics            metrics_;
	std::vector<Block> blocks_;
	int                height_   = 0;
	bool               listOpen_ = false;
	bool               held_     = false; // the button that chose from a list is still down

	const D2RL::PluginContext*   context_   = nullptr;
	const D2RL::ResourceService* resources_ = nullptr;
	std::string                  pluginId_;
};

}
