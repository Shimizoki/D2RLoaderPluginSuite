// Lists, rows and tables. A code block in the guide is the lines between "//! name" and "//! end" here.
#include "pages.hpp"

#include <d2rl_ui/card_art.hpp>
#include <d2rl_ui/checkbox.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/label.hpp>
#include <d2rl_ui/list.hpp>
#include <d2rl_ui/picture.hpp>
#include <d2rl_ui/table.hpp>

#include <algorithm>
#include <array>
#include <memory>

namespace form  = d2rl_ui::form;
namespace table = d2rl_ui::table;
namespace card  = d2rl_ui::card;

namespace d2rlui {

namespace {

// ---- ui::List

//! list-make
ui::List Names { "Names", { 0, 0, 800, 330 }, { .rowHeight = 50, .gap = 6 } }; // id, box, style
std::vector<ui::Label> NameTexts;                                             // one for each slot, not for each item
//! end
//! tall
ui::List Tall { "Tall", { 0, 0, 800, 330 }, { .rowHeight = 100, .gap = 20 } };
//! end
//! card
ui::List CardList { "CardList", { 0, 0, 800, 390 }, { .rowHeight = ui::theme::CardHeight, .gap = 4, .card = true } };
//! end
//! empty
constexpr std::string_view NoItems = "This list is empty"; // the second argument of List::Json
ui::List Nothing { "Nothing", { 0, 0, 800, 120 }, { .rowHeight = 60 } };
//! end

// One text for each slot of a list. A list has as many slots as fit, however many items there are.
struct Texts {
	std::vector<ui::Label> labels;
	explicit Texts(const ui::List& list) {
		for (int slot = 0; slot < list.Slots(); ++slot) labels.emplace_back(list.Id() + "Text" + std::to_string(slot));
	}
};

struct Shown {
	ui::List& list;
	int       items;
	Texts     texts { list };
};
Shown TallShown { Tall, 200 }, CardShown { CardList, 8 }, NothingShown { Nothing, 0 };

auto Row(const std::string& list, int slot, const ui::Box& row) -> std::vector<std::string> {
	return { ui::TextBox(list + "Text" + std::to_string(slot), { 70, 0, row.width - 100, row.height }, "") };
}

auto ListDemo(Shown& shown, int height, std::string_view empty = {}) -> Demo {
	Demo demo;
	demo.height = height;
	demo.json   = [&shown, empty] {
		ui::List& list = shown.list;
		return std::vector<std::string> { list.Json([&list](int slot, const ui::Box& row) { return Row(list.Id(), slot, row); }, empty) };
	};
	demo.bind = [&shown](const ui::Ui& gui, ui::WidgetHandle panel) {
		for (ui::Label& label : shown.texts.labels) label.Bind(gui, panel);
		ui::List& list = shown.list;
		list.SetFill([&shown, gui](int slot, int item) { shown.texts.labels[static_cast<size_t>(slot)].Set(gui, "Item " + std::to_string(item + 1)); });
		list.Bind(gui, panel);
		list.SetCount(gui, shown.items);
	};
	demo.frame = [&shown](const ui::Ui& gui, const ui::Mouse& mouse) {
		(void)shown.list.Frame(gui, mouse); // in every UI update, for a drag of the scrollbar
	};
	demo.command = [&shown](const ui::Ui& gui, std::string_view command) {
		return shown.list.OnCommand(gui, command); // the arrows of the scrollbar
	};
	demo.closed = [&shown](const ui::Ui&) {
		shown.list.Closed();
	};
	return demo;
}

auto ListGuide(const Services& services) -> Page {
	//! card
	CardList.Load(services.context, services.resources, PluginId); // once: the art of the rows
	//! end
	ui::ScrollInput& scrolling = *services.scrolling;
	for (ui::List* list : { &Tall, &CardList, &Nothing }) scrolling.Add(*list);
	//! list-load
	for (int slot = 0; slot < Names.Slots(); ++slot) NameTexts.emplace_back("NameText" + std::to_string(slot));
	scrolling.Add(Names); // once, when the plugin loads: the mouse wheel
	//! end

	Guide guide { services, "List", "ui::List", L"SOURCE_LISTS" };
	guide.Text("A list of any length in a fixed place. Only the rows that fit are widgets; scrolling changes what they show.\nHeader: <d2rl_ui/list.hpp>. The panel needs a ui::WheelSurface.")
	    .Params({
	        { "id", "Unique on the panel. The widgets of the list start with it." },
	        { "box", "{ x, y, width, height }. The height decides how many rows fit." },
	        { "style.rowHeight, gap", "Of a row, and between rows. 76 and 6 by default." },
	        { "style.card", "The list art behind each row. Needs rowHeight ui::theme::CardHeight and List::Load." },
	        { "style.wheelRows", "Rows of one wheel notch. 0 (default) for the game's amount." },
	    });

	Demo names;
	names.height = 330;
	names.json   = [] {
		//! list-json
		// In the layout. The lambda gives the widgets of one slot, placed relative to its row.
		return std::vector<std::string> { Names.Json([](int slot, const ui::Box& row) -> std::vector<std::string> {
			return { ui::TextBox("NameText" + std::to_string(slot), { 0, 0, row.width, row.height }, "") };
		}) };
		//! end
	};
	names.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! list-bind
		// After every open: how to fill a slot with an item, then the number of items.
		for (ui::Label& label : NameTexts) label.Bind(gui, panel);
		Names.SetFill([gui](int slot, int item) { NameTexts[static_cast<size_t>(slot)].Set(gui, "Item " + std::to_string(item + 1)); });
		Names.Bind(gui, panel);
		Names.SetCount(gui, 200);
		//! end
	};
	names.frame = [](const ui::Ui& gui, const ui::Mouse& mouse) {
		//! list-frame
		(void)Names.Frame(gui, mouse); // in every UI update, for a drag of the scrollbar
		//! end
	};
	names.command = [](const ui::Ui& gui, std::string_view command) {
		//! list-command
		return Names.OnCommand(gui, command); // the arrows of the scrollbar
		//! end
	};
	names.closed = [](const ui::Ui&) {
		//! list-closed
		Names.Closed();
		//! end
	};
	guide.Section("Use");
	guide.Text("Declare:").Code("list-make").Text("Once, when the plugin loads:").Code("list-load").Text("Layout:").Code("list-json");
	guide.Text("After every open:").Code("list-bind").Text("In every update, on a click, and on close:").Code("list-frame").Code("list-command").Code("list-closed");
	guide.Run(std::move(names));

	guide.Section("Change the style");
	guide.Example("rowHeight and gap", "tall", ListDemo(TallShown, 330));
	guide.Example("card", "card", ListDemo(CardShown, 390));
	guide.Example("No items", "empty", ListDemo(NothingShown, 120, NoItems));
	guide.Section("Also").Text("SetCount(gui, n) keeps the position where it can. Refresh(gui) fills the slots again.\nItemOf(slot) is the item in a slot: use it for a click on a control of a row.\nEnsureVisible(gui, item) and ScrollToTop(gui) move the list. SetCovered(true) while a dropdown list is over it.");
	return guide.Page();
}

// ---- ui::ScrollArea: this guide is one, so its code is that of the guide (guide.cpp)

auto ScrollAreaGuide(const Services& services) -> Page {
	Guide guide { services, "ScrollArea", "ui::ScrollArea", L"SOURCE_GUIDE" };
	guide.Text("The body of a panel, which scrolls if its content is higher, with the scroll view of the Options menu.\nContent that fits has no scroll widgets. All of the content is widgets, so use ui::List for a long list.\nThis page is a ScrollArea: the code below is what makes it scroll. Header: <d2rl_ui/scroll_area.hpp>.")
	    .Params({
	        { "name", "Unique on the panel." },
	        { "box", "The view. The content is ContentWidth() wide: the box less the scrollbar." },
	        { "contentHeight", "Of Json(content, contentHeight). There is no scrollbar if the content fits." },
	        { "form", "Json(form): the form keeps the width of the box, and narrows only if it has to scroll." },
	    });
	guide.Text("Make it:").Code("area-make").Text("Once, so that the wheel over it goes to the game:").Code("area-wheel");
	guide.Text("In the layout. Positions of the content are relative to the area:").Code("area-json");
	guide.Text("After every open:").Code("area-bind");
	guide.Text("The sliders and scrollbars of the library do not know the view. Give them the mouse of Clip():").Code("area-frame");
	guide.Text("On close:").Code("area-closed");
	guide.Text("A form in the body of a panel, as most panels need it, is in the fourth sample of the Panel shell page.");
	return guide.Page();
}

// ---- ui::form

//! form-toggle
bool On = true;

form::Form Toggles { "Toggles", { 0, 0, 900, 200 }, {
	form::Toggle("Flag", "A setting", { [] { return On; }, [](bool value) { On = value; } }).Tooltip("A tooltip."),
} };
//! end

//! form-slider
int Amount = 40;

form::Form Sliders { "Sliders", { 0, 0, 900, 200 }, {
	form::Slider("Amount", "Amount", { 0, 100 }, [](int v) { return std::to_string(v) + "%"; }, { [] { return Amount; }, [](int v) { Amount = v; } }),
} };
//! end

//! form-select
int Choice = 0;

form::Form Selects { "Selects", { 0, 0, 900, 200 }, {
	form::Select("Pick", "Start in", { "Default", "Keep State", "Current Location" }, { [] { return Choice; }, [](int v) { Choice = v; } }),
} };
//! end

//! form-action
int Presses = 0;

form::Form Actions { "Actions", { 0, 0, 900, 300 }, {
	form::Action("Edit", "Rules", "Edit", [] { ++Presses; }),
	form::Value("Count", "Times edited", [] { return std::to_string(Presses); }), // read only
} };
//! end

//! form-when
bool Master = false, Child = false;

form::Form Depends { "Depends", { 0, 0, 900, 300 }, {
	form::Toggle("Master", "Enable the row below", { [] { return Master; }, [](bool v) { Master = v; } }),
	form::Toggle("Child", "Needs the row above", { [] { return Child; }, [](bool v) { Child = v; } })
	    .Enabled([] { return Master; }), // .Visible(...) hides it, and it takes no room
} };
//! end

//! form-section
bool Left = false, Right = false, Framed = false;

form::Form Sections { "Sections", { 0, 0, 900, 400 }, {
	form::Section("Section title", {
	    form::Group(2, { // two equal columns
	        form::Toggle("Left", "Left", { [] { return Left; }, [](bool v) { Left = v; } }),
	        form::Toggle("Right", "Right", { [] { return Right; }, [](bool v) { Right = v; } }),
	    }),
	    form::Toggle("Framed", "A card row", { [] { return Framed; }, [](bool v) { Framed = v; } }).Card(), // needs Load
	}),
} };
//! end

//! form-width
int Wide = 0, Thin = 0;

form::Form WideForm { "WideForm", { 0, 0, 1300, 140 }, {
	form::Select("WidePick", "The same row", { "One", "Two" }, { [] { return Wide; }, [](int v) { Wide = v; } }),
} };
form::Form ThinForm { "ThinForm", { 0, 140, 620, 200 }, {
	form::Select("ThinPick", "The same row", { "One", "Two" }, { [] { return Thin; }, [](int v) { Thin = v; } }),
} };
//! end

//! form-strings
bool Translated = false;

form::Form Strings { "Strings", { 0, 0, 900, 300 }, {
	form::Section("RowsSection", { // keys of strings.json
	    form::Toggle("Translated", "RowsToggle", { [] { return Translated; }, [](bool v) { Translated = v; } }).Tooltip("RowsTip"),
	}),
} };
//! end

auto FormDemo(int height, std::vector<form::Form*> forms) -> Demo {
	Demo demo;
	demo.height = height;
	demo.json   = [forms] {
		std::vector<std::string> json;
		for (const form::Form* each : forms) json.push_back(each->Json());
		return json;
	};
	demo.bind = [forms](const ui::Ui& gui, ui::WidgetHandle panel) {
		for (form::Form* each : forms) each->Bind(gui, panel);
	};
	demo.frame = [forms](const ui::Ui& gui, const ui::Mouse& mouse) {
		for (form::Form* each : forms) (void)each->Frame(gui, mouse);
	};
	demo.command = [forms](const ui::Ui& gui, std::string_view command) {
		for (form::Form* each : forms) {
			if (each->OnCommand(gui, command)) return true;
		}
		return false;
	};
	demo.closed = [forms](const ui::Ui& gui) {
		for (form::Form* each : forms) each->Closed(gui);
	};
	return demo;
}

auto FormGuide(const Services& services) -> Page {
	for (form::Form* each : { &Sliders, &Selects, &Actions, &Depends, &Sections, &WideForm, &ThinForm, &Strings }) {
		each->Load(services.context, services.resources, PluginId);
		each->Localize(*services.text);                            
	}

	Guide guide { services, "SettingRows", "ui::form", L"SOURCE_LISTS" };
	guide.Text("Setting rows as in the Options menu. A form is a list of rows that lay themselves out to its width.\nA row reads its value with get and writes it with set, so the plugin keeps the data. Header: <d2rl_ui/form.hpp>.")
	    .Params({
	        { "Form(id, box, rows)", "The width of the box decides whether a label and its control share a line." },
	        { "Bool, Int", "{ get, set }: how a row reads and writes its value." },
	        { "Tooltip, Visible, Enabled", "Chained on a row. Visible and Enabled take a function that returns a bool." },
	    });
	Demo toggle;
	toggle.height = 90;
	toggle.json   = [] {
		//! form-json
		return std::vector<std::string> { Toggles.Json() }; // in the layout
		//! end
	};
	toggle.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		//! form-bind
		Toggles.Bind(gui, panel); // after every open
		//! end
	};
	toggle.frame = [](const ui::Ui& gui, const ui::Mouse& mouse) {
		//! form-frame
		(void)Toggles.Frame(gui, mouse); // in every UI update
		//! end
	};
	toggle.command = [](const ui::Ui& gui, std::string_view command) {
		//! form-command
		return Toggles.OnCommand(gui, command); // on a click
		//! end
	};
	toggle.closed = [](const ui::Ui& gui) {
		//! form-closed
		Toggles.Closed(gui); // on close
		//! end
	};
	//! form-load
	Toggles.Load(services.context, services.resources, PluginId); // once: the art of the dividers and cards
	Toggles.Localize(*services.text);                             // once: labels that are keys of strings.json
	//! end
	guide.Section("Use").Code("form-toggle").Code("form-load").Code("form-json").Code("form-bind").Code("form-frame").Code("form-command").Code("form-closed");
	guide.Run(std::move(toggle));
	guide.Section("Rows");
	guide.Example("Slider", "form-slider", FormDemo(140, { &Sliders }));
	guide.Example("Select", "form-select", FormDemo(140, { &Selects }));
	guide.Example("Action and Value", "form-action", FormDemo(200, { &Actions }));
	guide.Section("Layout");
	guide.Example("A row that needs another", "form-when", FormDemo(190, { &Depends }));
	guide.Example("Section, Group and Card", "form-section", FormDemo(360, { &Sections }));
	guide.Text("The width of a form decides its layout. Wide: the label and its control share a line.\nNarrow: the control goes under its label. The two forms below have the same row.");
	guide.Example("The width of the box", "form-width", FormDemo(320, { &WideForm, &ThinForm }));
	guide.Example("Translated labels", "form-strings", FormDemo(220, { &Strings }));
	return guide.Page();
}

// ---- ui::Table

//! table-columns
auto Columns() -> std::vector<table::Column> {
	return {
		{ .key = "name", .title = "Monster", .least = 200, .sortable = true },
		{ .key = "kills", .title = "Kills", .width = 300, .align = table::Align::Right, .sortable = true, .firstDescending = true },
	};
}

ui::Table Kills { "Kills", { 0, 0, 1000, 340 }, Columns(), { .cellPadding = 0, .rows = { .rowHeight = 56, .gap = 0 } } };
//! end

//! table-data
struct Monster {
	std::string name;
	int         kills;
};
std::vector<Monster> Monsters { { "Andariel", 12 }, { "Blood Raven", 31 }, { "Corpsefire", 7 }, { "Fallen", 204 }, { "Rakanishu", 18 }, { "Zombie", 96 } };
std::optional<table::Sort> Order;
//! end

struct Cells {
	std::vector<ui::Label> names, kills;
	Cells() {
		for (int slot = 0; slot < Kills.Rows().Slots(); ++slot) names.emplace_back("KillName" + std::to_string(slot)), kills.emplace_back("KillCount" + std::to_string(slot));
	}
} KillCells;

void Sort(const ui::Ui& gui) {
	//! table-sort
	// The plugin sorts its data. The table shows the arrows, and the list is filled again.
	if (Order) {
		std::stable_sort(Monsters.begin(), Monsters.end(), [](const Monster& a, const Monster& b) {
			const Monster& low  = Order->descending ? b : a;
			const Monster& high = Order->descending ? a : b;
			return Order->column == "kills" ? low.kills < high.kills : low.name < high.name;
		});
	}
	Kills.SetSort(gui, Order);
	Kills.Rows().SetCount(gui, static_cast<int>(Monsters.size()));
	//! end
}

//! table-header
ui::Checkbox All { "AllRows", 0, 0 };

auto CheckColumns() -> std::vector<table::Column> {
	return {
		// A header of your own in place of the title: any widgets, in the box of the column.
		{ .key = "check", .width = 70, .header = [](const ui::Box&) { return std::vector<std::string> { All.Json() }; } },
		{ .key = "name", .title = "Monster", .least = 200 },
		{ .key = "kills", .title = "Kills", .width = 300, .align = table::Align::Right },
	};
}

ui::Table Checked { "Checked", { 0, 0, 1000, 250 }, CheckColumns(), { .headerHeight = 70, .cellPadding = 0, .rows = { .rowHeight = 56, .gap = 0 } } };
//! end

std::vector<ui::Label> CheckedNames, CheckedKills; // of the three rows

auto TableGuide(const Services& services) -> Page {
	Kills.Load(services.context, services.resources); // the letter widths of the game's font, for the arrows
	services.scrolling->Add(Kills.Rows());

	Demo demo;
	demo.height = 340;
	demo.json   = [] {
		//! table-json
		return std::vector<std::string> { Kills.Json([](int slot, const std::vector<ui::Box>& cells) -> std::vector<std::string> {
			const std::string number = std::to_string(slot);
			return { ui::TextBox("KillName" + number, { cells[0].x, 0, cells[0].width, cells[0].height }, ""),
				ui::TextBox("KillCount" + number, { cells[1].x, 0, cells[1].width, cells[1].height }, "", { "$FontColorLightGold", "$MediumFontSize", "right" }) };
		}, "This table is empty") };
		//! end
	};
	demo.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		for (auto* labels : { &KillCells.names, &KillCells.kills }) {
			for (ui::Label& label : *labels) label.Bind(gui, panel);
		}
		//! table-bind
		Kills.Bind(gui, panel);
		Kills.Rows().SetFill([gui](int slot, int item) { // Rows() is a ui::List
			KillCells.names[static_cast<size_t>(slot)].Set(gui, Monsters[static_cast<size_t>(item)].name);
			KillCells.kills[static_cast<size_t>(slot)].Set(gui, std::to_string(Monsters[static_cast<size_t>(item)].kills));
		});
		//! end
		Sort(gui);
	};
	demo.frame   = [](const ui::Ui& gui, const ui::Mouse& mouse) { (void)Kills.Rows().Frame(gui, mouse); };
	demo.closed  = [](const ui::Ui&) { Kills.Rows().Closed(); };
	demo.command = [](const ui::Ui& gui, std::string_view command) {
		//! table-command
		if (Kills.Rows().OnCommand(gui, command)) return true;
		if (!Kills.OnSort(command, Order)) return false; // a click on a title changes Order
		Sort(gui);
		return true;
		//! end
	};

	Guide guide { services, "Table", "ui::Table", L"SOURCE_LISTS" };
	guide.Text("A header with sortable columns over a list. The plugin keeps the data and its order.\nHeader: <d2rl_ui/table.hpp>.")
	    .Params({
	        { "Column key, title", "The name of the column, and the text above it (or a key of the strings)." },
	        { "Column width, least", "A fixed width, or 0 to share what is left, with at least `least`." },
	        { "Column align", "table::Align::Left (default) or Right." },
	        { "Column sortable", "A click on the title sorts. firstDescending: the first click is high to low." },
	        { "Column header", "Your own widgets in place of the title." },
	        { "TableStyle", "headerHeight, headerGap, cellPadding, columnGap, title, titlePoints, rows (a ui::ListStyle)." },
	    });
	guide.Code("table-columns").Code("table-data").Code("table-json").Code("table-bind").Code("table-command").Code("table-sort");
	guide.Run(std::move(demo));

	Checked.Load(services.context, services.resources);
	for (int slot = 0; slot < Checked.Rows().Slots(); ++slot) {
		CheckedNames.emplace_back("CheckedName" + std::to_string(slot));
		CheckedKills.emplace_back("CheckedCount" + std::to_string(slot));
	}
	Demo header;
	header.height = 250;
	header.json   = [] {
		//! table-header-rows
		return std::vector<std::string> { Checked.Json([](int slot, const std::vector<ui::Box>& cells) -> std::vector<std::string> {
			const std::string number = std::to_string(slot);
			return { ui::TextBox("CheckedName" + number, { cells[1].x, 0, cells[1].width, cells[1].height }, ""),
				ui::TextBox("CheckedCount" + number, { cells[2].x, 0, cells[2].width, cells[2].height }, "", { "$FontColorLightGold", "$MediumFontSize", "right" }) };
		}) };
		//! end
	};
	header.bind = [](const ui::Ui& gui, ui::WidgetHandle panel) {
		for (auto* labels : { &CheckedNames, &CheckedKills }) {
			for (ui::Label& label : *labels) label.Bind(gui, panel);
		}
		//! table-header-rows
		Checked.Bind(gui, panel);
		All.Bind(gui, panel); // the widgets of your header are yours to bind
		Checked.Rows().SetFill([gui](int slot, int item) { // the same Monsters as above
			CheckedNames[static_cast<size_t>(slot)].Set(gui, Monsters[static_cast<size_t>(item)].name);
			CheckedKills[static_cast<size_t>(slot)].Set(gui, std::to_string(Monsters[static_cast<size_t>(item)].kills));
		});
		Checked.Rows().SetCount(gui, 3);
		//! end
	};
	header.command = [](const ui::Ui&, std::string_view command) { return command == "AllRows"; };
	header.closed  = [](const ui::Ui&) { Checked.Rows().Closed(); };
	guide.Example("A header of your own", "table-header", { .height = 0 });
	guide.Code("table-header-rows").Run(std::move(header));
	return guide.Page();
}

// ---- ui::card_art

//! card-source
ui::card_art::Source Source; // { context, resources, pluginId }: set once, when the plugin loads
//! end

constexpr char StandIn[] = R"(PANEL\Loot_Filter\Slot_Large_List)"; // what a Picture names until Set

//! card-default
ui::Picture CardA { "CardA", { 0, 0, 900, 126 }, StandIn };
//! end
//! card-other
ui::Picture CardB { "CardB", { 0, 0, 900, 126 }, StandIn };
//! end
//! card-size
ui::Picture CardC { "CardC", { 0, 0, 500, 220 }, StandIn };
//! end
ui::Picture CardD { "CardD", { 0, 0, 900, 126 }, StandIn };
ui::Picture CardE { "CardE", { 0, 0, 900, 126 }, StandIn };

auto CardDemo(ui::Picture& picture, int height, std::function<void(const ui::Ui&)> show) -> Demo {
	Demo demo;
	demo.height = height;
	demo.json   = [&picture] { return std::vector<std::string> { picture.Json() }; };
	demo.bind   = [&picture, show](const ui::Ui& gui, ui::WidgetHandle panel) {
		picture.Bind(gui, panel);
		show(gui);
	};
	return demo;
}

auto CardGuide(const Services& services) -> Page {
	Source = { services.context, services.resources, PluginId };
	Guide guide { services, "Cards", "ui::card_art", L"SOURCE_LISTS" };
	guide.Text("The row art of the game at any size, shown in a ui::Picture. ui::List (style.art) and ui::form use it too.\nHeader: <d2rl_ui/card_art.hpp>. D2RLoader allows a plugin 256 MiB of built files.")
	    .Params({
	        { "art", "One of card::arts, such as LootFilter, ChronicleItem, Friends, Waypoint, CharacterTile." },
	        { "frame", "From 0. card_art::Frames(source, art) is how many the art has." },
	        { "width, height", "Of the sprite." },
	        { "options.seed", "Of the wear on the stone." },
	        { "options.wellWidth", "Of the black box: 0 square (default), below 0 none." },
	        { "options.title", "From the top to the ledge: 0 as in the art (default), below 0 none." },
	    });
	guide.Code("card-source");
	guide.Example("Default", "card-default", CardDemo(CardA, 126, [](const ui::Ui& gui) {
		//! card-default
		// After Bind. Sprite(source, art, frame, width, height): builds it once.
		CardA.Set(gui, ui::card_art::Sprite(Source, ui::card::arts::LootFilter, 0, 900, 126), { 0, 0, 900, 126 });
		//! end
	}));
	guide.Example("Another art", "card-other", CardDemo(CardB, 126, [](const ui::Ui& gui) {
		//! card-other
		CardB.Set(gui, ui::card_art::Sprite(Source, ui::card::arts::Waypoint, 0, 900, 126), { 0, 0, 900, 126 });
		//! end
	}));
	guide.Example("Another size", "card-size", CardDemo(CardC, 220, [](const ui::Ui& gui) {
		//! card-size
		CardC.Set(gui, ui::card_art::Sprite(Source, ui::card::arts::LootFilter, 0, 500, 220), { 0, 0, 500, 220 });
		//! end
	}));
	guide.Example("No black box", "card-well", CardDemo(CardD, 126, [](const ui::Ui& gui) {
		//! card-well
		const std::string sprite = ui::card_art::Sprite(Source, ui::card::arts::LootFilter, 0, 900, 126, { .wellWidth = -1 });
		CardD.Set(gui, sprite, { 0, 0, 900, 126 });
		//! end
	}));
	guide.Example("Other wear", "card-seed", CardDemo(CardE, 126, [](const ui::Ui& gui) {
		//! card-seed
		const std::string sprite = ui::card_art::Sprite(Source, ui::card::arts::LootFilter, 0, 900, 126, { .seed = 7 });
		CardE.Set(gui, sprite, { 0, 0, 900, 126 });
		//! end
	}));
	return guide.Page();
}

}

auto ListPages(const Services& services) -> std::vector<Page> {
	std::vector<Page> pages;
	pages.push_back(ListGuide(services));
	pages.push_back(ScrollAreaGuide(services));
	pages.push_back(FormGuide(services));
	pages.push_back(TableGuide(services));
	pages.push_back(CardGuide(services));
	return pages;
}

}
