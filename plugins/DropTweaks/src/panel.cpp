#include "panel.hpp"

#include "app.hpp"
#include "catalog.hpp"
#include "clutter.hpp"
#include "hooks.hpp"
#include "rarity.hpp"
#include "report.hpp"
#include "settings.hpp"

#include <d2rl_ui/button_art.hpp>
#include <d2rl_ui/card_build.hpp>
#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/panel_group.hpp>
#include <d2rl_ui/scroll_area.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace drop_panel {

namespace {

using app::Gui;
namespace form = d2rl_ui::form;

constexpr char Id[]   = "DropTweaks";
constexpr char Name[] = "shimizoki-drop-tweaks/DropTweaks";
constexpr char Path[] = "data/global/ui/layouts/shimizoki-drop-tweaks/DropTweakshd.json";

// D2RLoader refuses the panel if these do not have the plugin ID.
static_assert(std::string_view(Name) == "shimizoki-drop-tweaks/DropTweaks" && std::string_view(Name).starts_with(app::PluginId) && std::string_view(Path).substr(std::string_view("data/global/ui/layouts/").size()).starts_with(app::PluginId));

constexpr auto WindowSpec = ui::shell::Side();
constexpr auto PageBox    = ui::shell::PlacesOf(WindowSpec, true).body; // the positions in a page are relative to this
constexpr int  InnerWidth = PageBox.width;
constexpr int     ButtonsY = PageBox.height - ui::SmallButton.height; // where the footer of the shell is in a page
constexpr int     StatusY  = ButtonsY - 65;
// The body of a form page, above the status line. It scrolls if the rows do not fit.
constexpr ui::Box FormView { 0, 0, InnerWidth, StatusY - 10 };

ui::PanelShell  Shell { Name, WindowSpec, { .title = app::Text.Ref("Title"), .tabs = true, .footer = ui::SmallButton.height } };
ui::Label       Status { "Status" };
ui::Mouse       Mouse;

// The buttons of one page, in the footer of the shell. A page is at PageBox, so its positions are relative to that.
auto PageFooter(std::vector<ui::FooterButton> buttons) -> ui::Footer {
	const ui::Box room = Shell.FooterBox();
	return ui::Footer({ room.x - PageBox.x, room.y - PageBox.y, room.width, room.height }, ui::SmallButton, std::move(buttons));
}

enum class Page { Drops, Rarity, Types, Declutter, Log };
bool Unsaved = false;

// The tabs, in the order of Page.
constexpr std::array<const char*, 5> TabKeys { "TabDrops", "TabRarity", "TabTypes", "TabDeclutter", "TabLog" };
ui::TabList    Tabs { "Tabs", { app::Text.Ref(TabKeys[0]), app::Text.Ref(TabKeys[1]), app::Text.Ref(TabKeys[2]), app::Text.Ref(TabKeys[3]), app::Text.Ref(TabKeys[4]) }, Shell.TabRow().x, Shell.TabRow().y, Shell.TabRow().width };
ui::TabSprites TabPictures;
ui::Bumpers    Shoulders; // of a controller

// Changes the settings. They are written to the file when the mouse button is up.
template <class Change> void Edit(Change change) {
	auto cfg = app::ReadSettings();
	change(cfg);
	app::WriteSettings(cfg);
	Unsaved = true;
}

auto Flag(bool settings::Values::* member) -> form::Bool {
	return { [member] { return app::ReadSettings().*member; }, [member](bool value) { Edit([=](settings::Values& cfg) { cfg.*member = value; }); } };
}

// As rarity::Text(), with its words in the language of the game.
auto OddsText(rarity::Kind kind, int value) -> std::string {
	if (!rarity::IsPercent(kind) && value >= rarity::Always) return app::Text.Get("Always");
	if (!rarity::IsPercent(kind) && value <= rarity::MinTenths) return app::Text.Get("Never");
	return rarity::Text(kind, value);
}

// A group has its id as the key of its name. An item has the name that the game gives to its code.
auto ChoiceRef(const clutter::Choice& choice) -> std::string { return choice.members.empty() ? "@d2r:" + std::string(choice.id) : app::Text.Ref(choice.id); }

// The same for text that the code sets. An id that the panel does not offer stays as it is.
auto ChoiceName(std::string_view id) -> std::string {
	const auto* choice = clutter::Find(id);
	if (choice == nullptr) return std::string(id);
	return choice->members.empty() ? app::Text.Game("d2r:" + std::string(id), choice->name) : app::Text.Get(id);
}

// Page 1: the multiplier
ui::ScrollArea DropArea { "DropArea", FormView };
form::Form Drops { "Drops", { 0, 0, InnerWidth, ButtonsY - 80 }, {
    form::Section("TabDrops", {
        form::Slider("Multiplier", "Multiplier", { settings::MinExtraTenths, settings::MaxExtraTenths },
            [](int value) { return settings::FormatMultiplier(value); },
            { [] { return app::ReadSettings().extraTenths; }, [](int value) { Edit([=](settings::Values& cfg) { cfg.extraTenths = value; }); } })
            .Tooltip("MultiplierTooltip")
            .Layout(ui::flex::Variant::Inline),
    }),
    form::Section("AppliesTo", {
        form::Group(2, {
            form::Toggle("Monsters", "Monsters", Flag(&settings::Values::monsters)),
            form::Toggle("Chests", "ChestsObjects", Flag(&settings::Values::chests)),
            form::Toggle("FindItem", "FindItem", Flag(&settings::Values::findItem)),
            form::Toggle("Quests", "QuestDrops", Flag(&settings::Values::quests)),
            form::Toggle("PluginRolls", "PluginRewards", Flag(&settings::Values::pluginRolls)),
        }),
    }),
} };
ui::Footer DropsFooter = PageFooter({ { "Reset", "@d2r:CfgDefault" } });

// Page 2: the odds. One row for each roll, with a heading above each group. The rows are low, so that all of them fit.
auto OddsRow(rarity::Kind kind, const char* text) -> form::Node {
	return form::Slider(rarity::Keys[kind], text, { 0, rarity::LastStop(kind) }, [kind](int stop) { return OddsText(kind, rarity::ValueAt(kind, stop)); },
	    { [kind] { return rarity::StopOf(kind, app::ReadSettings().odds[kind]); },
	        [kind](int stop) { Edit([=](settings::Values& cfg) { cfg.odds[kind] = rarity::ValueAt(kind, stop); }); } })
	    .Layout(ui::flex::Variant::Inline);
}

ui::ScrollArea OddsArea { "OddsArea", FormView };
form::Form Odds { "Odds", { 0, 0, InnerWidth, StatusY }, {
    form::Section("Rarity", { OddsRow(rarity::Unique, "Unique"), OddsRow(rarity::Set, "Set"), OddsRow(rarity::Rare, "Rare"), OddsRow(rarity::Magic, "Magic") }),
    form::Section("Quality", { OddsRow(rarity::Superior, "Superior"), OddsRow(rarity::Broken, "Broken") }),
    form::Section("EtherealSockets", { OddsRow(rarity::Ethereal, "Ethereal"), OddsRow(rarity::Sockets, "Sockets") }),
}, { 70, 16 } };
ui::Footer OddsFooter = PageFooter({ { "ResetOdds", "@d2r:CfgDefault" } });

// Page 3: the weight of each item type. The form is higher than the page, so it scrolls.
ui::ScrollArea TypeArea { "TypeArea", FormView };

// The keys of the row names, in the order of types::Kind.
constexpr std::array<const char*, types::Count> TypeNames {
	"type_helms", "type_body_armor", "type_shields", "type_gloves", "type_boots", "type_belts",
	"type_swords", "type_daggers", "type_axes", "type_maces", "type_spears", "type_polearms", "type_throwing", "type_javelins", "type_bows", "type_crossbows",
	"type_staves", "type_wands", "type_scepters", "type_claws", "type_orbs",
	"type_rings", "type_amulets", "type_charms", "type_jewels", "type_runes", "type_gems", "type_gold",
};

auto TypeRow(types::Kind kind) -> form::Node {
	return form::Slider(types::Keys[kind], TypeNames[kind], { 0, types::LastStop() },
	    [](int stop) { return OddsText(rarity::Unique, rarity::ValueAt(stop)); }, // the same scale
	    { [kind] { return rarity::StopOf(app::ReadSettings().types[kind]); },
	        [kind](int stop) { Edit([=](settings::Values& cfg) { cfg.types[kind] = rarity::ValueAt(stop); }); } })
	    .Layout(ui::flex::Variant::Inline);
}

auto TypeRows(types::Kind first, types::Kind last) -> std::vector<form::Node> {
	std::vector<form::Node> rows;
	for (size_t kind = first; kind <= last; ++kind) rows.push_back(TypeRow(static_cast<types::Kind>(kind)));
	return rows;
}

form::Form Kinds { "Kinds", FormView, {
    form::Section("TypeArmor", TypeRows(types::Helm, types::Belt)),
    form::Section("TypeWeapons", TypeRows(types::Sword, types::Orb)),
    form::Section("TypeOther", TypeRows(types::Ring, types::Gold)),
}, { 70, 16 } };
ui::Footer TypesFooter = PageFooter({ { "ResetTypes", "@d2r:CfgDefault" } });

// Page 4: the declutter list. It can have any length. The rows are a window on it.
constexpr int RowCount  = 10; // on the screen
constexpr int RowsY     = 120;
constexpr int RowHeight = 76;
constexpr int RowWidth  = InnerWidth - ui::List::Gutter - ui::scroll::Width;

ui::List        Clutter { "Clutter", { 0, RowsY, InnerWidth, RowCount * RowHeight - 6 }, { .rowHeight = RowHeight - 6, .gap = 6, .art = &ui::card::arts::LootFilter } };
ui::ScrollInput Scrolling;

ui::card_art::Source Art; // for the built remove button

// What a row of the list shows. Its positions are relative to the row.
struct Row {
	explicit Row(int index)
	    : number(std::to_string(index)), name("RowName" + number),
	      keep("RowKeep" + number, { RowWidth - 355, 20, 0.45F }, { 0, clutter::Normal }, [](int value) { return std::to_string(value) + "%"; }, {}, 100) {}

	// Before Json(): the art of the button needs the plugin to be loaded.
	void MakeRemove() { remove.emplace("Remove" + number, ui::Position { RowWidth - 58, (RowHeight - 6 - 46) / 2 }, app::Text.Ref("RemoveTooltip"), ui::button_art::SmallReject(Art)); }

	auto Json() const -> std::vector<std::string> {
		return {
			ui::TextBox("RowName" + number, { 36, 0, 280, RowHeight - 6 }, "", ui::text_style::LineLabel),
			keep.Json(),
			remove->Json(),
		};
	}

	std::string number;
	ui::Label   name;
	ui::Slider  keep;
	std::optional<ui::RemoveButton> remove;
};

auto MakeRows() -> std::vector<Row> {
	std::vector<Row> rows;
	for (int i = 0; i < RowCount; ++i) rows.emplace_back(i);
	return rows;
}

auto AddItems() -> std::vector<std::string> {
	std::vector<std::string> items { app::Text.Ref("AddItem") };
	for (const auto& choice : clutter::Catalog) items.push_back(ChoiceRef(choice));
	return items;
}

ui::Dropdown     Add { "AddItem", 0, 4, AddItems() };
std::vector<Row> Rows = MakeRows();
ui::Label        Hint { "ClutterHint" };
ui::Footer       ClutterFooter = PageFooter({ { "AddCommon", app::Text.Ref("Common") }, { "ClearList", "@d2r:CfgDefault" } });

// Page 5: diagnostics
std::string LastSnapshot; // the result of the last click

void SaveSnapshot() {
	const auto name = report::Snapshot("# Drop Tweaks snapshot\n" + settings::Format(app::ReadSettings()));
	LastSnapshot    = name.empty() ? app::Text.Get("SnapshotFailed") : app::Text.Get("SnapshotSaved", { name });
	app::Dirty.store(true, std::memory_order_relaxed);
}

form::Form Log { "Log", { 0, 0, InnerWidth, StatusY }, {
    form::Section("Diagnostics", {
        form::Toggle("LogRolls", "WriteLog", Flag(&settings::Values::logRolls)),
        form::Action("Snapshot", "SnapshotLabel", "Save", SaveSnapshot),
    }),
} };

int  Reveal   = -1;    // the line to scroll to at the next refresh
bool ListOpen = false; // the list of the dropdown is over the rows, so they take no mouse

auto Shown() -> Page { return static_cast<Page>(Tabs.Chosen().value_or(0)); }

auto BuildLayout() -> std::string {
	ui::PanelLayout layout = Shell.Layout();
	layout.Add(Tabs.Json(TabPictures, Shell.Border()));

	for (form::Form* form : { &Drops, &Odds, &Kinds, &Log }) form->Localize(app::Text);
	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Drops), { DropArea.Json(Drops), DropsFooter.Json() }));
	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Rarity), { OddsArea.Json(Odds), OddsFooter.Json() }));

	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Types), { TypeArea.Json(Kinds), TypesFooter.Json() }));

	std::vector<std::string> list;
	list.push_back(ui::TextBox("ClutterHint", { 0, 68, InnerWidth, 44 }, "", ui::text_style::Hint));
	for (auto& row : Rows) row.MakeRemove();
	list.push_back(Clutter.Json([](int slot, const ui::Box&) { return Rows[static_cast<size_t>(slot)].Json(); }));
	list.push_back(ClutterFooter.Json());
	list.push_back(Add.Json()); // last, so it is above the rest
	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Declutter), list));

	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Log), { Log.Json() }));

	layout.Add(ui::TextBox("Status", { PageBox.x, PageBox.y + StatusY, InnerWidth, 50 }, "", ui::text_style::Status));
	return layout.Json();
}

void RefreshDrops(const settings::Values& cfg, const app::Stats& stats) {
	Drops.Refresh(Gui);
	const auto def = settings::Defaults();
	DropsFooter.SetEnabled(Gui, "Reset", cfg.extraTenths != def.extraTenths || cfg.monsters != def.monsters || cfg.chests != def.chests || cfg.findItem != def.findItem || cfg.quests != def.quests || cfg.pluginRolls != def.pluginRolls);

	if (cfg.extraTenths < 0) {
		Status.Set(Gui, app::Text.Get("DropsBlocked", { std::to_string(stats.blocked) }));
		return;
	}
	if (cfg.extraTenths == 0) {
		Status.Set(Gui, app::Text.Get("NoExtraDrops"));
		return;
	}
	std::string text = app::Text.Get("ExtraStats", { std::to_string(stats.extraRolls), std::to_string(stats.extraItems) });
	if (stats.failed > 0) text += "  |  " + app::Text.Get("FailedRolls", { std::to_string(stats.failed) });
	Status.Set(Gui, text);
}

void RefreshRarity(const settings::Values& cfg) {
	Odds.Refresh(Gui);
	OddsFooter.SetEnabled(Gui, "ResetOdds", cfg.odds != rarity::Vanilla);
	Status.Set(Gui, hooks::CanChangeRarity() ? std::string {} : app::Text.Get("SomeOddsFail"));
}

void RefreshTypes(const settings::Values& cfg) {
	Kinds.Refresh(Gui);
	TypesFooter.SetEnabled(Gui, "ResetTypes", cfg.types != types::Values {});
	Status.Set(Gui, hooks::CanChangeTypes() ? std::string {} : app::Text.Get(catalog::Ready() ? "TypesFail" : "TypesUnread"));
}

void RefreshClutter(const settings::Values& cfg, const app::Stats& stats) {
	const auto& rules = cfg.clutter;
	if (!ListOpen) (void)Add.Select(Gui, 0);
	Hint.Set(Gui, app::Text.Get(rules.empty() ? "ListEmpty" : "KeepHint"));
	Clutter.SetCount(Gui, static_cast<int>(rules.size())); // fills the rows
	if (const int line = std::exchange(Reveal, -1); line >= 0) Clutter.EnsureVisible(Gui, line);
	ClutterFooter.SetEnabled(Gui, "AddCommon", std::ranges::any_of(clutter::Catalog, [&](const auto& choice) { return choice.common && !clutter::Has(rules, choice.id); }));
	ClutterFooter.SetEnabled(Gui, "ClearList", !rules.empty());
	Status.Set(Gui, hooks::CanDeclutter() ? app::Text.Get("Removed", { std::to_string(stats.removed) }) : app::Text.Get("DeclutterFails"));
}

void RefreshLog() {
	Log.Refresh(Gui);
	Status.Set(Gui, LastSnapshot);
}

void Refresh() {
	const auto cfg   = app::ReadSettings();
	const auto stats = app::ReadStats();
	if (Shown() == Page::Drops) RefreshDrops(cfg, stats);
	else if (Shown() == Page::Rarity) RefreshRarity(cfg);
	else if (Shown() == Page::Types) RefreshTypes(cfg);
	else if (Shown() == Page::Declutter) RefreshClutter(cfg, stats);
	else RefreshLog();
}

void Bind(ui::WidgetHandle panel) {
	Shell.Bind(Gui, panel);
	Status.Bind(Gui, panel);
	(void)TabPictures.Make(); // only if it did not happen at startup
	Tabs.Bind(Gui, panel); // and the pages
	// The row sets its labels itself, and that does not resolve a key.
	for (size_t i = 0; i < TabKeys.size(); ++i) Tabs.SetText(Gui, i, app::Text.Get(TabKeys[i]));

	for (auto* page : { &Drops, &Odds, &Kinds, &Log }) page->Bind(Gui, panel);
	for (auto* footer : { &DropsFooter, &OddsFooter, &TypesFooter, &ClutterFooter }) footer->Bind(Gui, panel);
	for (auto* area : { &DropArea, &OddsArea, &TypeArea }) area->Bind(Gui, panel);

	Add.Bind(Gui, panel);
	Hint.Bind(Gui, panel);
	for (auto& row : Rows) {
		row.name.Bind(Gui, panel);
		row.keep.Bind(Gui, panel);
		row.remove->Bind(Gui, panel);
	}
	Clutter.SetFill([](int slot, int item) {
		const auto cfg = app::ReadSettings();
		if (item >= static_cast<int>(cfg.clutter.size())) return;
		const auto& rule = cfg.clutter[static_cast<size_t>(item)];
		Row&        row  = Rows[static_cast<size_t>(slot)];
		row.name.Set(Gui, ChoiceName(rule.id));
		row.keep.Set(Gui, rule.percent);
	});
	Clutter.Bind(Gui, panel);

	ListOpen = false;
	Clutter.SetCovered(false);
	Mouse.Reset();
	Refresh();
}

void SaveChanges() {
	if (std::exchange(Unsaved, false)) app::SaveSettings(Gui.context);
}

void OnClosed() {
	Add.Closed(Gui);
	Clutter.Closed();
	for (auto* area : { &DropArea, &OddsArea, &TypeArea }) area->Closed();
	Shell.Closed();
	SaveChanges();
}

void DragClutter() {
	Add.Update(Gui);
	if (const bool open = Add.IsOpen(Gui); open != ListOpen) {
		ListOpen = open;
		Clutter.SetCovered(open);
		Mouse.Reset(); // the click that chose an item must not also move the slider below it
		Refresh();
	}
	Scrolling.Frame();
	if (ListOpen) return;
	if (Clutter.Frame(Gui, Mouse)) {
		Mouse.Reset(); // a press that moved the list must not go on to a row
		return;
	}
	auto cfg = app::ReadSettings();
	for (int i = 0; i < Clutter.Slots(); ++i) {
		const auto item = Clutter.ItemOf(i);
		if (!item || *item >= static_cast<int>(cfg.clutter.size())) continue;
		int&      percent = cfg.clutter[static_cast<size_t>(*item)].percent;
		const int before  = percent;
		if (!Rows[static_cast<size_t>(i)].keep.Drag(Gui, Mouse, percent)) continue;
		percent = clutter::Snap(percent);
		if (percent == before) continue;
		app::WriteSettings(cfg);
		Unsaved = true;
	}
}

void OnFrame() {
	Mouse.Update();
	if (Shown() == Page::Declutter) {
		DragClutter();
	} else if (Shown() == Page::Rarity) {
		(void)Odds.Frame(Gui, OddsArea.Clip(Gui, Mouse));
	} else if (Shown() == Page::Types) {
		(void)Kinds.Frame(Gui, TypeArea.Clip(Gui, Mouse));
	} else if (Shown() == Page::Drops) {
		(void)Drops.Frame(Gui, DropArea.Clip(Gui, Mouse));
	}
	if (!Mouse.Down()) SaveChanges();
}

// Commands that only change what the panel shows.
auto OnView(std::string_view command) -> bool {
	if (Tabs.OnCommand(Gui, command)) {
		Mouse.Reset();
		return true;
	}
	return Clutter.OnCommand(Gui, command); // the arrows of the list
}

auto OnClutter(std::string_view command, std::vector<clutter::Rule>& rules) -> bool {
	if (command == "AddItem") {
		const int index = Add.Selected(Gui).value_or(0);
		if (index < 1 || index > static_cast<int>(clutter::Catalog.size())) return true;
		const auto id = clutter::Catalog[static_cast<size_t>(index - 1)].id;
		if (!clutter::Has(rules, id)) (void)clutter::Put(rules, id, clutter::DefaultKeep);
		Reveal = static_cast<int>(std::ranges::find(rules, id, &clutter::Rule::id) - rules.begin());
		return true;
	}
	if (command == "AddCommon") {
		for (const auto& choice : clutter::Catalog) {
			if (choice.common && !clutter::Has(rules, choice.id)) (void)clutter::Put(rules, choice.id, clutter::DefaultKeep);
		}
		return true;
	}
	if (command == "ClearList") {
		rules.clear();
		return true;
	}
	for (int i = 0; i < Clutter.Slots(); ++i) {
		const auto item = Clutter.ItemOf(i);
		if (!item) continue;
		const auto& row  = Rows[static_cast<size_t>(i)];
		const auto  line = static_cast<size_t>(*item);
		int         step = clutter::Normal / 2; // only to see which arrow it was
		if (command == "Remove" + row.number) {
			if (ListOpen) return true; // a click on the dropdown list can reach the button below it
			if (line < rules.size()) rules.erase(rules.begin() + static_cast<std::ptrdiff_t>(line));
			return true;
		}
		if (row.keep.OnCommand(command, step)) {
			if (ListOpen) return true;
			if (line < rules.size()) rules[line].percent = step > clutter::Normal / 2 ? clutter::StepUp(rules[line].percent) : clutter::StepDown(rules[line].percent);
			return true;
		}
	}
	return false;
}

auto OnSetting(std::string_view command) -> bool {
	for (auto* page : { &Drops, &Odds, &Kinds, &Log }) {
		if (!page->OnCommand(Gui, command)) continue;
		SaveChanges();
		return true;
	}
	auto cfg = app::ReadSettings();
	if (command == "Reset") {
		auto       rules = std::move(cfg.clutter); // the other pages have their own buttons
		const auto odds  = cfg.odds;
		const bool log   = cfg.logRolls;
		const auto kinds = cfg.types;
		cfg              = settings::Defaults();
		cfg.clutter      = std::move(rules);
		cfg.odds         = odds;
		cfg.logRolls     = log;
		cfg.types        = kinds;
	} else if (command == "ResetOdds") {
		cfg.odds = rarity::Vanilla;
	} else if (command == "ResetTypes") {
		cfg.types = {};
	} else if (!OnClutter(command, cfg.clutter)) return false;

	app::WriteSettings(cfg);
	Unsaved = true;
	SaveChanges();
	return true;
}

ui::PanelGroup Group {
	{
	    {
	        .id      = Id,
	        .name    = Name,
	        .path    = Path,
	        .layout  = BuildLayout,
	        .bind    = [](ui::WidgetHandle panel, bool) { Bind(panel); },
	        .refresh = Refresh,
	        .frame   = OnFrame,
	        .closed  = OnClosed,
	        .command = [](std::string_view command) { if (!OnView(command)) (void)OnSetting(command); },
	    },
	},
	{
	    .has     = [](bool) { return false; },
	    .apply   = [] {},
	    .discard = [](bool) {},
	    .ask     = [](bool) {},
	},
	app::Dirty,
};

}

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool {
	Scrolling.Add(Clutter);
	for (auto* area : { &DropArea, &OddsArea, &TypeArea }) Scrolling.Add(*area);
	Clutter.Load(Gui.context, resources, app::PluginId);
	Art = { Gui.context, resources, app::PluginId };
	Shell.Load(Gui.context, resources, app::PluginId, Scrolling);
	if (!Scrolling.Listen(Gui.context, input, Gui.widgets)) Gui.context->LogInfo("This D2RLoader cannot scroll the declutter list with the mouse wheel.");
	for (auto* page : { &Drops, &Odds, &Kinds, &Log }) page->Load(Gui.context, resources, app::PluginId);
	Tabs.SetPanel(PageBox);
	Tabs.AddSprites(TabPictures);
	// Without this the tabs have no art, and Load() logs why.
	(void)TabPictures.Load(Gui.context, resources, app::PluginId);
	const bool listening = Shoulders.Listen(Gui.context, input, [](int direction) {
		if (!Group.IsOpen(0) || !Tabs.Step(Gui, direction)) return false;
		Mouse.Reset();
		Group.Update();
		return true;
	});
	if (!listening) Gui.context->LogInfo("This D2RLoader cannot switch tabs with a controller.");
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame, .events = events });
}

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

}
