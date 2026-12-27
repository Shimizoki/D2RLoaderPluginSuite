#include "panel.hpp"

#include "app.hpp"
#include "clutter.hpp"
#include "hooks.hpp"
#include "rarity.hpp"
#include "report.hpp"
#include "settings.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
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
Page Shown   = Page::Drops;
bool Unsaved = false;

// The tabs. Two buttons share the place of a tab, and Refresh shows one of them.
struct Tab {
	Page             page;
	const char*      command;
	const char*      text;
	ui::WidgetHandle idle   = ui::NoItem;
	ui::WidgetHandle active = ui::NoItem;
};
std::array Tabs { Tab { Page::Drops, "TabDrops", "Drops" }, Tab { Page::Rarity, "TabRarity", "Rarity" }, Tab { Page::Declutter, "TabDeclutter", "Declutter" }, Tab { Page::Log, "TabLog", "Log" } };

// Page 1: the multiplier
constexpr int TextX  = 85;
constexpr int Column = 410;

ui::Placeable DropsPage { "DropsPage", PageBox };
ui::Slider    Multiplier {
	"Multiplier",
	{ InnerWidth - 433, 20, 0.7F },
	{ settings::MinExtraTenths, settings::MaxExtraTenths },
	[](int value) { return settings::FormatMultiplier(value); },
	"How many times each treasure class rolls.\nFractions roll by chance (1.5x = +50% chance, 0x = no drops).",
};
ui::Checkbox Monsters { "Monsters", 0, 170 };
ui::Checkbox Chests { "Chests", Column, 170 };
ui::Checkbox FindItem { "FindItem", 0, 250 };
ui::Checkbox Quests { "Quests", Column, 250 };
ui::Checkbox PluginRolls { "PluginRolls", 0, 330 };
ui::Button   Reset { "Reset", "@d2r:CfgDefault", { 0, ButtonsY }, ui::SmallButton };

// Page 2: the odds. One row for each roll, with a heading above each group.
struct OddsRow {
	rarity::Kind kind;
	const char*  text;
	int          y;
};
constexpr std::array<OddsRow, rarity::Count> OddsRows { {
	{ rarity::Unique, "Unique", 80 },
	{ rarity::Set, "Set", 150 },
	{ rarity::Rare, "Rare", 220 },
	{ rarity::Magic, "Magic", 290 },
	{ rarity::Superior, "Superior", 430 },
	{ rarity::Broken, "Broken", 500 },
	{ rarity::Ethereal, "Ethereal", 640 },
	{ rarity::Sockets, "Sockets", 710 },
} };

auto OddsName(rarity::Kind kind) -> std::string { return std::string("Odds_") + rarity::Keys[kind]; }

auto MakeOddsSliders() -> std::vector<ui::Slider> {
	std::vector<ui::Slider> sliders;
	for (const auto& row : OddsRows) {
		const auto kind = row.kind;
		sliders.emplace_back(OddsName(kind), ui::Position { InnerWidth - 380, row.y + 8, 0.5F }, ui::Range { 0, rarity::LastStop(kind) },
		    [kind](int stop) { return rarity::Text(kind, rarity::ValueAt(kind, stop)); });
	}
	return sliders;
}

ui::Placeable           RarityPage { "RarityPage", PageBox };
std::vector<ui::Slider> OddsSliders = MakeOddsSliders(); // in the order of OddsRows
ui::Button              ResetOdds { "ResetOdds", "@d2r:CfgDefault", { 0, ButtonsY }, ui::SmallButton };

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
		                      ui::TextBox("RowName" + number, { 16, 0, 345, RowHeight - 6 }, "", { "$FontColorLightGold", "$SmallFontSize", "left" }),
		                      keep.Json(),
		                      ui::Element("ButtonWidget", "Remove" + number,
		                          ui::Fields(ui::Position { InnerWidth - 58, 12, 0.55F }).Text("filename", R"(PANEL\closebtn_4x)").Int("hoveredFrame", 3).Text("tooltipString", "Remove from the list").Text("sound", "cursor_menu_select_hd")),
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
	std::vector<std::string> items { "Add an item..." };
	for (const auto& choice : clutter::Catalog) items.emplace_back(choice.name);
	return items;
}

ui::Placeable    ClutterPage { "ClutterPage", PageBox };
ui::Dropdown     Add { "AddItem", 0, 4, AddItems() };
std::vector<Row> Rows = MakeRows();
ui::Label        Hint { "ClutterHint" };
ui::Placeable    Pager { "Pager", { 0, RowsY + RowCount * RowHeight, InnerWidth, 60 } };
ui::Label        PagerText { "PagerText" };
ui::Button       AddCommon { "AddCommon", "Common", { 0, ButtonsY }, ui::SmallButton };
ui::Button       ClearList { "ClearList", "@d2r:CfgDefault", { InnerWidth - 366, ButtonsY }, ui::SmallButton };

// Page 4: diagnostics
ui::Placeable LogPage { "LogPage", PageBox };
ui::Checkbox  LogRolls { "LogRolls", 0, 85 };
ui::Button    Snapshot { "Snapshot", "Save Snapshot", { 0, 200 }, ui::SmallButton };
std::string   LastSnapshot; // the result of the last click

int  First    = 0;
bool ListOpen = false; // the list of the dropdown covers the rows, so they are away while it is open

void KeepInList(size_t size) { First = std::clamp(First, 0, std::max(0, static_cast<int>(size) - RowCount)); }

// Moves the rows so that this line is one of them.
void ScrollTo(int line) {
	if (line < First) First = line;
	else if (line >= First + RowCount) First = line - RowCount + 1;
}

auto BuildLayout() -> std::string {
	ui::PanelLayout layout(Name, "Close", Frame);
	layout.Add(ui::Image("Frame", { Frame.x, Frame.y }, R"(PANEL\Waypoints\Waypoints_Base)"));
	layout.Add(ui::TextBox("Heading", { Frame.x + 91, Frame.y + 64, 972, 71 }, "Drop Tweaks", ui::TitleStyle));
	layout.Add(Close.Json());

	for (size_t i = 0; i < Tabs.size(); ++i) {
		const auto tab = [&](const std::string& name, int frame, const char* color) {
			layout.Add(ui::Element("ButtonWidget", name,
			    ui::Fields(ui::Position { Frame.x + 148 + static_cast<int>(i) * 173, Frame.y + 201 })
			        .Text("filename", R"(PANEL\Waypoints\Waypoints_Tab)")
			        .Int("normalFrame", frame)
			        .Int("pressedFrame", 0)
			        .Int("hoveredFrame", frame)
			        .Text("textString", Tabs[i].text)
			        .Text("textColor", color)
			        .Text("pointSize", "$SmallFontSize")
			        .Text("sound", "cursor_menu_select_hd")));
		};
		tab(std::string(Tabs[i].command) + "Active", 0, "$TabsActiveTextColor");
		tab(Tabs[i].command, 1, "$TabsInactiveTextColor");
	}

	layout.Add(DropsPage.Json({
	    ui::TextBox("MultiplierName", { 0, 16, 250, 49 }, "Multiplier", Section),
	    Multiplier.Json(),
	    ui::TextBox("SourcesName", { 0, 105, InnerWidth, 56 }, "Applies to", Section),
	    Monsters.Json(),
	    ui::TextBox("MonstersText", { TextX, 170, 310, 66 }, "Monsters"),
	    Chests.Json(),
	    ui::TextBox("ChestsText", { Column + TextX, 170, 320, 66 }, "Chests & Objects"),
	    FindItem.Json(),
	    ui::TextBox("FindItemText", { TextX, 250, 310, 66 }, "Find Item"),
	    Quests.Json(),
	    ui::TextBox("QuestsText", { Column + TextX, 250, 320, 66 }, "Quest Drops"),
	    PluginRolls.Json(),
	    ui::TextBox("PluginRollsText", { TextX, 330, InnerWidth - TextX, 66 }, "Plugin Rewards"),
	    Reset.Json(),
	}));

	std::vector<std::string> odds {
		ui::TextBox("RarityName", { 0, 15, InnerWidth, 56 }, "Rarity", Section),
		ui::TextBox("QualityName", { 0, 365, InnerWidth, 56 }, "Quality", Section),
		ui::TextBox("ExtrasName", { 0, 575, InnerWidth, 56 }, "Ethereal & Sockets", Section),
		ResetOdds.Json(),
	};
	for (size_t i = 0; i < OddsRows.size(); ++i) {
		odds.push_back(ui::TextBox(OddsName(OddsRows[i].kind) + "Name", { 16, OddsRows[i].y, 160, 50 }, OddsRows[i].text));
		odds.push_back(OddsSliders[i].Json());
	}
	layout.Add(RarityPage.Json(odds, false));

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
	layout.Add(ClutterPage.Json(list, false));

	layout.Add(LogPage.Json(
	    {
	        ui::TextBox("DiagnosticsName", { 0, 15, InnerWidth, 56 }, "Diagnostics", Section),
	        LogRolls.Json(),
	        ui::TextBox("LogRollsText", { TextX, 85, InnerWidth - TextX, 66 }, "Write drop-log.tsv"),
	        Snapshot.Json(),
	    },
	    false));

	layout.Add(ui::TextBox("Status", { PageBox.x, PageBox.y + StatusY, InnerWidth, 50 }, "", Small));
	return layout.Json();
}

void RefreshDrops(const settings::Values& cfg, const app::Stats& stats) {
	Multiplier.Set(Gui, cfg.extraTenths);
	Monsters.Set(Gui, cfg.monsters);
	Chests.Set(Gui, cfg.chests);
	FindItem.Set(Gui, cfg.findItem);
	Quests.Set(Gui, cfg.quests);
	PluginRolls.Set(Gui, cfg.pluginRolls);
	const auto def = settings::Defaults();
	Reset.SetEnabled(Gui, cfg.extraTenths != def.extraTenths || cfg.monsters != def.monsters || cfg.chests != def.chests || cfg.findItem != def.findItem || cfg.quests != def.quests || cfg.pluginRolls != def.pluginRolls);

	if (cfg.extraTenths < 0) {
		Status.Set(Gui, "Drops blocked: " + std::to_string(stats.blocked));
		return;
	}
	if (cfg.extraTenths == 0) {
		Status.Set(Gui, "Vanilla (1.0x) - no extra drops.");
		return;
	}
	std::string text = "Extra rolls: " + std::to_string(stats.extraRolls) + "  |  Extra items: " + std::to_string(stats.extraItems);
	if (stats.failed > 0) text += "  |  Failed: " + std::to_string(stats.failed);
	Status.Set(Gui, text);
}

void RefreshRarity(const settings::Values& cfg) {
	for (size_t i = 0; i < OddsRows.size(); ++i) OddsSliders[i].Set(Gui, rarity::StopOf(OddsRows[i].kind, cfg.odds[OddsRows[i].kind]));
	ResetOdds.SetEnabled(Gui, cfg.odds != rarity::Vanilla);
	Status.Set(Gui, hooks::CanChangeRarity() ? "" : "Some odds do not work on this game version.");
}

void RefreshClutter(const settings::Values& cfg, const app::Stats& stats) {
	const auto& rules = cfg.clutter;
	const int   count = static_cast<int>(rules.size());
	KeepInList(rules.size());
	if (!ListOpen) (void)Add.Select(Gui, 0);
	Hint.Set(Gui, rules.empty() ? "Empty list: every item drops as normal." : "Chance to keep a drop. 0% is never.");
	for (int i = 0; i < RowCount; ++i) {
		auto&      row  = Rows[static_cast<size_t>(i)];
		const int  line = First + i;
		const bool on   = line < count && !ListOpen;
		if (on) {
			const auto& rule = rules[static_cast<size_t>(line)];
			row.name.Set(Gui, clutter::NameOf(rule.id));
			row.keep.Set(Gui, rule.percent);
		}
		row.place.Show(Gui, on);
	}
	Pager.Show(Gui, count > RowCount && !ListOpen);
	PagerText.Set(Gui, std::to_string(First + 1) + " - " + std::to_string(std::min(First + RowCount, count)) + " of " + std::to_string(count));
	AddCommon.SetEnabled(Gui, std::ranges::any_of(clutter::Catalog, [&](const auto& choice) { return choice.common && !clutter::Has(rules, choice.id); }));
	ClearList.SetEnabled(Gui, !rules.empty());
	Status.Set(Gui, hooks::CanDeclutter() ? "Removed since the game started: " + std::to_string(stats.removed) : "Declutter does not work on this game version.");
}

void RefreshLog(const settings::Values& cfg) {
	LogRolls.Set(Gui, cfg.logRolls);
	Status.Set(Gui, LastSnapshot);
}

void Refresh() {
	const auto cfg   = app::ReadSettings();
	const auto stats = app::ReadStats();
	for (const auto& tab : Tabs) {
		(void)Gui.widgets->setWidgetVisible(Gui.context, tab.idle, tab.page != Shown);
		(void)Gui.widgets->setWidgetVisible(Gui.context, tab.active, tab.page == Shown);
	}
	DropsPage.Show(Gui, Shown == Page::Drops);
	RarityPage.Show(Gui, Shown == Page::Rarity);
	ClutterPage.Show(Gui, Shown == Page::Declutter);
	LogPage.Show(Gui, Shown == Page::Log);
	if (Shown == Page::Drops) RefreshDrops(cfg, stats);
	else if (Shown == Page::Rarity) RefreshRarity(cfg);
	else if (Shown == Page::Declutter) RefreshClutter(cfg, stats);
	else RefreshLog(cfg);
}

void Bind(ui::WidgetHandle panel) {
	Close.Bind(Gui, panel);
	Status.Bind(Gui, panel);
	for (auto& tab : Tabs) {
		tab.idle   = Gui.Connect(panel, tab.command);
		tab.active = Gui.Find(panel, std::string(tab.command) + "Active");
	}

	DropsPage.Bind(Gui, panel);
	Multiplier.Bind(Gui, panel);
	for (auto* box : { &Monsters, &Chests, &FindItem, &Quests, &PluginRolls }) box->Bind(Gui, panel);
	Reset.Bind(Gui, panel);

	RarityPage.Bind(Gui, panel);
	for (auto& slider : OddsSliders) slider.Bind(Gui, panel);
	ResetOdds.Bind(Gui, panel);

	ClutterPage.Bind(Gui, panel);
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

	LogPage.Bind(Gui, panel);
	LogRolls.Bind(Gui, panel);
	Snapshot.Bind(Gui, panel);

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

void DragOdds() {
	auto cfg = app::ReadSettings();
	for (size_t i = 0; i < OddsRows.size(); ++i) {
		int stop = rarity::StopOf(OddsRows[i].kind, cfg.odds[OddsRows[i].kind]);
		if (!OddsSliders[i].Drag(Gui, Mouse, stop)) continue;
		cfg.odds[OddsRows[i].kind] = rarity::ValueAt(OddsRows[i].kind, stop);
		app::WriteSettings(cfg);
		Unsaved = true;
	}
}

void OnFrame() {
	Mouse.Update();
	if (Shown == Page::Declutter) {
		DragClutter();
	} else if (Shown == Page::Rarity) {
		DragOdds();
	} else if (Shown != Page::Drops) {
		// no sliders
	} else if (auto cfg = app::ReadSettings(); Multiplier.Drag(Gui, Mouse, cfg.extraTenths)) {
		app::WriteSettings(cfg);
		Unsaved = true;
	}
	if (!Mouse.Down()) SaveChanges();
}

// Commands that only change what the panel shows.
auto OnView(std::string_view command) -> bool {
	for (const auto& tab : Tabs) {
		if (command != tab.command) continue;
		Shown = tab.page;
		Mouse.Reset();
		return true;
	}
	if (command == "Snapshot") {
		const auto name = report::Snapshot("# Drop Tweaks snapshot\n" + settings::Format(app::ReadSettings()));
		LastSnapshot    = name.empty() ? "Could not write the snapshot." : "Saved " + name;
		app::Dirty.store(true, std::memory_order_relaxed);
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

auto OnOdds(std::string_view command, rarity::Odds& odds) -> bool {
	if (command == "ResetOdds") {
		odds = rarity::Vanilla;
		return true;
	}
	for (size_t i = 0; i < OddsRows.size(); ++i) {
		int stop = rarity::StopOf(OddsRows[i].kind, odds[OddsRows[i].kind]);
		if (!OddsSliders[i].OnCommand(command, stop)) continue;
		odds[OddsRows[i].kind] = rarity::ValueAt(OddsRows[i].kind, stop);
		return true;
	}
	return false;
}

auto OnSetting(std::string_view command) -> bool {
	auto cfg = app::ReadSettings();
	if (command == "Monsters") cfg.monsters = !cfg.monsters;
	else if (command == "Chests") cfg.chests = !cfg.chests;
	else if (command == "FindItem") cfg.findItem = !cfg.findItem;
	else if (command == "Quests") cfg.quests = !cfg.quests;
	else if (command == "PluginRolls") cfg.pluginRolls = !cfg.pluginRolls;
	else if (command == "LogRolls") cfg.logRolls = !cfg.logRolls;
	else if (command == "Reset") {
		auto       rules = std::move(cfg.clutter); // the other pages have their own buttons
		const auto odds  = cfg.odds;
		const bool log   = cfg.logRolls;
		cfg              = settings::Defaults();
		cfg.clutter      = std::move(rules);
		cfg.odds         = odds;
		cfg.logRolls     = log;
	} else if (!Multiplier.OnCommand(command, cfg.extraTenths) && !OnOdds(command, cfg.odds) && !OnClutter(command, cfg.clutter)) return false;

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

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings) -> bool {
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
