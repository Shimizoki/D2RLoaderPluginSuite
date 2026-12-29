#include "panel.hpp"

#include "app.hpp"
#include "clutter.hpp"
#include "hooks.hpp"
#include "rarity.hpp"
#include "report.hpp"
#include "settings.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/panel_group.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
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

constexpr ui::Box Frame { -581, -874, 1'162, 1'507 };
constexpr int     InnerWidth = 815;

// Everything below the tabs. The positions in a page are relative to this.
constexpr ui::Box PageBox { Frame.x + 175, Frame.y + 290, InnerWidth, 1'070 };
constexpr int     ButtonsY = 950;
constexpr int     StatusY  = 885;

constexpr ui::TextStyle Section { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" };
constexpr ui::TextStyle Small { "$FontColorWhite", "$SmallFontSize", "left" };
constexpr ui::TextStyle SmallCenter { "$FontColorWhite", "$SmallFontSize", "center" };

ui::CloseButton Close { "Close", { Frame.x + Frame.width - 87, Frame.y + 9 } };
ui::Label       Status { "Status" };
ui::Mouse       Mouse;

enum class Page { Drops, Rarity, Declutter, Log };
bool Unsaved = false;

// The tabs, in the order of Page. They share the width inside of the gold border that the waypoint art has.
constexpr int     TabY = Frame.y + 201;
constexpr ui::Box TabBorder { Frame.x + 150, TabY + ui::TabArt::Height - 1, 862, 1'112 }; // the painted one
constexpr std::array<const char*, 4> TabKeys { "TabDrops", "TabRarity", "TabDeclutter", "TabLog" };
ui::TabList       Tabs { "Tabs", { app::Text.Ref(TabKeys[0]), app::Text.Ref(TabKeys[1]), app::Text.Ref(TabKeys[2]), app::Text.Ref(TabKeys[3]) }, Frame.x + 148, TabY, 865 };
ui::TabSprites    TabPictures;
ui::BorderSprites Borders;
ui::Bumpers       Shoulders; // of a controller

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
ui::Button Reset { "Reset", "@d2r:CfgDefault", { 0, ButtonsY }, ui::SmallButton };

// Page 2: the odds. One row for each roll, with a heading above each group. The rows are low, so that all of them fit.
auto OddsRow(rarity::Kind kind, const char* text) -> form::Node {
	return form::Slider(rarity::Keys[kind], text, { 0, rarity::LastStop(kind) }, [kind](int stop) { return OddsText(kind, rarity::ValueAt(kind, stop)); },
	    { [kind] { return rarity::StopOf(kind, app::ReadSettings().odds[kind]); },
	        [kind](int stop) { Edit([=](settings::Values& cfg) { cfg.odds[kind] = rarity::ValueAt(kind, stop); }); } })
	    .Layout(ui::flex::Variant::Inline);
}

form::Form Odds { "Odds", { 0, 0, InnerWidth, StatusY }, {
    form::Section("Rarity", { OddsRow(rarity::Unique, "Unique"), OddsRow(rarity::Set, "Set"), OddsRow(rarity::Rare, "Rare"), OddsRow(rarity::Magic, "Magic") }),
    form::Section("Quality", { OddsRow(rarity::Superior, "Superior"), OddsRow(rarity::Broken, "Broken") }),
    form::Section("EtherealSockets", { OddsRow(rarity::Ethereal, "Ethereal"), OddsRow(rarity::Sockets, "Sockets") }),
}, { 70, 60, 16 } };
ui::Button ResetOdds { "ResetOdds", "@d2r:CfgDefault", { 0, ButtonsY }, ui::SmallButton };

// Page 3: the declutter list. It can have any length. The rows are a window on it that starts at line First.
constexpr int RowCount  = 9;
constexpr int RowsY     = 120;
constexpr int RowHeight = 76;

struct Row {
	explicit Row(int index)
	    : number(std::to_string(index)), place("Row" + number, { 0, RowsY + index * RowHeight, InnerWidth, RowHeight - 6 }), name("RowName" + number),
	      keep("RowKeep" + number, { InnerWidth - 345, 20, 0.45F }, { 0, clutter::Normal }, [](int value) { return std::to_string(value) + "%"; }) {}

	auto Json() const -> std::string {
		return place.Json({
		                      ui::Element("RectangleWidget", "RowBack" + number, ui::Fields(ui::Box { 0, 0, InnerWidth, RowHeight - 6 }).Raw("color", "[0.13,0.13,0.15,0.85]")),
		                      ui::TextBox("RowName" + number, { 16, 0, 345, RowHeight - 6 }, "", { "$FontColorLightGold", "$SmallFontSize", "left", true }),
		                      keep.Json(),
		                      ui::Element("ButtonWidget", "Remove" + number,
		                          ui::Fields(ui::Position { InnerWidth - 58, 12, 0.55F }).Text("filename", R"(PANEL\closebtn_4x)").Int("hoveredFrame", 3).Text("tooltipString", app::Text.Ref("RemoveTooltip")).Text("sound", "cursor_menu_select_hd")),
		                  },
		    false);
	}

	std::string   number;
	ui::Placeable place;
	ui::Label     name;
	ui::Slider    keep;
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
ui::Placeable    Pager { "Pager", { 0, RowsY + RowCount * RowHeight, InnerWidth, 60 } };
ui::Label        PagerText { "PagerText" };
ui::Button       AddCommon { "AddCommon", app::Text.Ref("Common"), { 0, ButtonsY }, ui::SmallButton };
ui::Button       ClearList { "ClearList", "@d2r:CfgDefault", { InnerWidth - 366, ButtonsY }, ui::SmallButton };

// Page 4: diagnostics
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

int  First    = 0;
bool ListOpen = false; // the list of the dropdown covers the rows, so they are away while it is open

auto Shown() -> Page { return static_cast<Page>(Tabs.Chosen().value_or(0)); }

void KeepInList(size_t size) { First = std::clamp(First, 0, std::max(0, static_cast<int>(size) - RowCount)); }

// Moves the rows so that this line is one of them.
void ScrollTo(int line) {
	if (line < First) First = line;
	else if (line >= First + RowCount) First = line - RowCount + 1;
}

auto BuildLayout() -> std::string {
	ui::PanelLayout layout(Name, "Close", Frame);
	layout.Add(ui::Image("Frame", { Frame.x, Frame.y }, R"(PANEL\Waypoints\Waypoints_Base)"));
	layout.Add(ui::TextBox("Heading", { Frame.x + 91, Frame.y + 64, 972, 71 }, app::Text.Ref("Title"), ui::TitleStyle));
	layout.Add(Close.Json());

	layout.Add(Tabs.Json(TabPictures, { Borders.Image(ui::BorderStyle::Gold, "TabBorder", TabBorder) }));

	for (form::Form* form : { &Drops, &Odds, &Log }) form->Localize(app::Text);
	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Drops), { Drops.Json(), Reset.Json() }));
	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Rarity), { Odds.Json(), ResetOdds.Json() }));

	std::vector<std::string> list;
	list.push_back(ui::TextBox("ClutterHint", { 0, 68, InnerWidth, 44 }, "", Small));
	for (const auto& row : Rows) list.push_back(row.Json());
	const auto arrow = [](const char* name, int x, const char* filename) {
		return ui::Element("ButtonWidget", name, ui::Fields(ui::Position { x, 8 }).Text("filename", filename).Int("hoveredFrame", 3).Int("pressedFrame", 1).Text("sound", "cursor_menu_select_hd"));
	};
	list.push_back(Pager.Json(
	    {
	        arrow("PageBack", 220, R"(PauseMenu\LeftArrow)"),
	        ui::TextBox("PagerText", { 280, 0, InnerWidth - 560, 60 }, "", SmallCenter),
	        arrow("PageNext", InnerWidth - 270, R"(PauseMenu\RightArrow)"),
	    },
	    false));
	list.push_back(AddCommon.Json());
	list.push_back(ClearList.Json());
	list.push_back(Add.Json()); // last, so it is above the rest
	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Declutter), list));

	layout.Add(Tabs.PageJson(static_cast<size_t>(Page::Log), { Log.Json() }));

	layout.Add(ui::TextBox("Status", { PageBox.x, PageBox.y + StatusY, InnerWidth, 50 }, "", Small));
	return layout.Json();
}

void RefreshDrops(const settings::Values& cfg, const app::Stats& stats) {
	Drops.Refresh(Gui);
	const auto def = settings::Defaults();
	Reset.SetEnabled(Gui, cfg.extraTenths != def.extraTenths || cfg.monsters != def.monsters || cfg.chests != def.chests || cfg.findItem != def.findItem || cfg.quests != def.quests || cfg.pluginRolls != def.pluginRolls);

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
	ResetOdds.SetEnabled(Gui, cfg.odds != rarity::Vanilla);
	Status.Set(Gui, hooks::CanChangeRarity() ? std::string {} : app::Text.Get("SomeOddsFail"));
}

void RefreshClutter(const settings::Values& cfg, const app::Stats& stats) {
	const auto& rules = cfg.clutter;
	const int   count = static_cast<int>(rules.size());
	KeepInList(rules.size());
	if (!ListOpen) (void)Add.Select(Gui, 0);
	Hint.Set(Gui, app::Text.Get(rules.empty() ? "ListEmpty" : "KeepHint"));
	for (int i = 0; i < RowCount; ++i) {
		auto&      row  = Rows[static_cast<size_t>(i)];
		const int  line = First + i;
		const bool on   = line < count && !ListOpen;
		if (on) {
			const auto& rule = rules[static_cast<size_t>(line)];
			row.name.Set(Gui, ChoiceName(rule.id));
			row.keep.Set(Gui, rule.percent);
		}
		row.place.Show(Gui, on);
	}
	Pager.Show(Gui, count > RowCount && !ListOpen);
	PagerText.Set(Gui, app::Text.Get("PageOf", { std::to_string(First + 1), std::to_string(std::min(First + RowCount, count)), std::to_string(count) }));
	AddCommon.SetEnabled(Gui, std::ranges::any_of(clutter::Catalog, [&](const auto& choice) { return choice.common && !clutter::Has(rules, choice.id); }));
	ClearList.SetEnabled(Gui, !rules.empty());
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
	else if (Shown() == Page::Declutter) RefreshClutter(cfg, stats);
	else RefreshLog();
}

void Bind(ui::WidgetHandle panel) {
	Close.Bind(Gui, panel);
	Status.Bind(Gui, panel);
	(void)TabPictures.Make(); // only if it did not happen at startup
	(void)Borders.Make();
	Tabs.Bind(Gui, panel); // and the pages
	// The row sets its labels itself, and that does not resolve a key.
	for (size_t i = 0; i < TabKeys.size(); ++i) Tabs.SetText(Gui, i, app::Text.Get(TabKeys[i]));

	for (auto* page : { &Drops, &Odds, &Log }) page->Bind(Gui, panel);
	Reset.Bind(Gui, panel);
	ResetOdds.Bind(Gui, panel);

	Add.Bind(Gui, panel);
	Hint.Bind(Gui, panel);
	for (auto& row : Rows) {
		row.place.Bind(Gui, panel);
		row.name.Bind(Gui, panel);
		row.keep.Bind(Gui, panel);
		(void)Gui.Connect(panel, "Remove" + row.number);
	}
	Pager.Bind(Gui, panel);
	PagerText.Bind(Gui, panel);
	(void)Gui.Connect(panel, "PageBack");
	(void)Gui.Connect(panel, "PageNext");
	AddCommon.Bind(Gui, panel);
	ClearList.Bind(Gui, panel);

	ListOpen = false;
	Mouse.Reset();
	Refresh();
}

void SaveChanges() {
	if (std::exchange(Unsaved, false)) app::SaveSettings(Gui.context);
}

void OnClosed() {
	Add.Closed(Gui);
	SaveChanges();
}

void DragClutter() {
	Add.Update(Gui);
	if (const bool open = Add.IsOpen(Gui); open != ListOpen) {
		ListOpen = open;
		Mouse.Reset(); // the click that chose an item must not also move the slider below it
		Refresh();
	}
	if (ListOpen) return;
	auto cfg = app::ReadSettings();
	for (int i = 0; i < RowCount && First + i < static_cast<int>(cfg.clutter.size()); ++i) {
		int&      percent = cfg.clutter[static_cast<size_t>(First + i)].percent;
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
		(void)Odds.Frame(Gui, Mouse);
	} else if (Shown() == Page::Drops) {
		(void)Drops.Frame(Gui, Mouse);
	}
	if (!Mouse.Down()) SaveChanges();
}

// Commands that only change what the panel shows.
auto OnView(std::string_view command) -> bool {
	if (Tabs.OnCommand(Gui, command)) {
		Mouse.Reset();
		return true;
	}
	if (command == "PageBack") First -= RowCount;
	else if (command == "PageNext") First += RowCount;
	else return false;
	KeepInList(app::ReadSettings().clutter.size());
	return true;
}

auto OnClutter(std::string_view command, std::vector<clutter::Rule>& rules) -> bool {
	if (command == "AddItem") {
		const int index = Add.Selected(Gui).value_or(0);
		if (index < 1 || index > static_cast<int>(clutter::Catalog.size())) return true;
		const auto id = clutter::Catalog[static_cast<size_t>(index - 1)].id;
		if (!clutter::Has(rules, id)) (void)clutter::Put(rules, id, clutter::DefaultKeep);
		ScrollTo(static_cast<int>(std::ranges::find(rules, id, &clutter::Rule::id) - rules.begin()));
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
	for (int i = 0; i < RowCount; ++i) {
		const auto& row  = Rows[static_cast<size_t>(i)];
		const auto  line = static_cast<size_t>(First + i);
		int         step = clutter::Normal / 2; // only to see which arrow it was
		if (command == "Remove" + row.number) {
			if (line < rules.size()) rules.erase(rules.begin() + static_cast<std::ptrdiff_t>(line));
			return true;
		}
		if (row.keep.OnCommand(command, step)) {
			if (line < rules.size()) rules[line].percent = step > clutter::Normal / 2 ? clutter::StepUp(rules[line].percent) : clutter::StepDown(rules[line].percent);
			return true;
		}
	}
	return false;
}

auto OnSetting(std::string_view command) -> bool {
	for (auto* page : { &Drops, &Odds, &Log }) {
		if (!page->OnCommand(Gui, command)) continue;
		SaveChanges();
		return true;
	}
	auto cfg = app::ReadSettings();
	if (command == "Reset") {
		auto       rules = std::move(cfg.clutter); // the other pages have their own buttons
		const auto odds  = cfg.odds;
		const bool log   = cfg.logRolls;
		cfg              = settings::Defaults();
		cfg.clutter      = std::move(rules);
		cfg.odds         = odds;
		cfg.logRolls     = log;
	} else if (command == "ResetOdds") {
		cfg.odds = rarity::Vanilla;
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

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input) -> bool {
	for (auto* page : { &Drops, &Odds, &Log }) page->Load(Gui.context, resources, app::PluginId);
	Tabs.SetPanel(PageBox);
	Tabs.AddSprites(TabPictures);
	Borders.Add(ui::BorderStyle::Gold, TabBorder);
	// Without these the tabs have no art, and Load() logs why.
	(void)TabPictures.Load(Gui.context, resources, app::PluginId);
	(void)Borders.Load(Gui.context, resources, app::PluginId);
	const bool listening = Shoulders.Listen(Gui.context, input, [](int direction) {
		if (!Group.IsOpen(0) || !Tabs.Step(Gui, direction)) return false;
		Mouse.Reset();
		Group.Update();
		return true;
	});
	if (!listening) Gui.context->LogInfo("This D2RLoader cannot switch tabs with a controller.");
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame });
}

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

auto __cdecl OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, app::PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	if (!Group.OnCommand(command) && !OnView(command)) (void)OnSetting(command);
	Group.Update();
	return UiMessageAction::Consume;
}

}
