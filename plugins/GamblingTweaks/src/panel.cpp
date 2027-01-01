#include "panel.hpp"

#include "app.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/panel_group.hpp>
#include <d2rl_ui/scroll_input.hpp>

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace gamble_panel {

namespace {

using app::Gui;
namespace form = d2rl_ui::form;

constexpr char Id[]   = "GamblingTweaks";
constexpr char Name[] = "shimizoki-gambling-tweaks/GamblingTweaks";
constexpr char Path[] = "data/global/ui/layouts/shimizoki-gambling-tweaks/GamblingTweakshd.json";

// D2RLoader refuses a panel if these do not have the plugin ID.
static_assert(std::string_view(Name).starts_with(app::PluginId) && std::string_view(Path).substr(std::string_view("data/global/ui/layouts/").size()).starts_with(app::PluginId));

constexpr auto Spec   = ui::shell::Side();
constexpr auto Places = ui::shell::PlacesOf(Spec, true);

// The pages, below the tabs. The positions in a page are relative to this.
constexpr ui::Box PageBox    = Places.body;
constexpr int     ButtonsY   = PageBox.height - ui::SmallButton.height;
constexpr int     ViewHeight = ButtonsY - ui::shell::FooterAbove;

enum Page : size_t { Odds, Price, Extras, Pool, PageCount };

ui::Mouse       Mouse;
ui::ScrollInput Scrolling; // for the wheel
bool            Unsaved = false;

// Changes the settings. They are written to the file when the mouse button is up.
template <class Change> void Edit(Change change) {
	auto       cfg    = app::ReadSettings();
	const auto before = cfg;
	change(cfg);
	if (cfg == before) return;
	app::WriteSettings(cfg);
	Unsaved = true;
}

auto Number(int settings::Values::* member) -> form::Int {
	return { [member] { return app::ReadSettings().*member; }, [member](int value) { Edit([=](settings::Values& cfg) { cfg.*member = value; }); } };
}

// The slider of a chance goes over its stops.
auto Chance(const char* id, const char* label, int odds::Chances::* member, const char* tooltip) -> form::Node {
	return form::Slider(id, label, { 0, odds::ChanceStops - 1 }, [](int stop) { return settings::FormatChance(odds::ChanceAt(stop)); },
	    { [member] { return odds::StopOf(app::ReadSettings().chances.*member); },
	        [member](int stop) { Edit([=](settings::Values& cfg) { cfg.chances.*member = odds::ChanceAt(stop); }); } })
	    .Tooltip(tooltip);
}

auto Percent(const char* id, const char* label, int settings::Values::* member, const char* tooltip) -> form::Node {
	return form::Slider(id, label, { 0, settings::MaxPrice / 5 }, [](int step) { return std::to_string(step * 5) + "%"; },
	    { [member] { return app::ReadSettings().*member / 5; }, [member](int step) { Edit([=](settings::Values& cfg) { cfg.*member = step * 5; }); } })
	    .Tooltip(tooltip);
}

auto Offset(const char* id, const char* label, int settings::Values::* member) -> form::Node {
	return form::Slider(id, label, { settings::MinOffset, settings::MaxOffset }, [](int v) { return settings::FormatOffset(v); }, Number(member))
	    .Tooltip("OffsetTip");
}

auto Times(const char* id, const char* label, int settings::Values::* member) -> form::Node {
	return form::Slider(id, label, { 0, odds::AlwaysStop() }, [](int stop) -> std::string {
		const int value = odds::TierValueAt(stop);
		if (value >= odds::Always) return app::Text.Get("Always");
		if (value <= odds::Never) return app::Text.Get("Never");
		return settings::FormatTimes(value);
	}, { [member] { return odds::TierStopOf(app::ReadSettings().*member); },
	       [member](int stop) { Edit([=](settings::Values& cfg) { cfg.*member = odds::TierValueAt(stop); }); } })
	    .Tooltip("UpgradeTip");
}

auto Group(const char* id, const char* label, size_t group) -> form::Node {
	return form::Toggle(id, label,
	    { [group] { return app::ReadSettings().groups[group]; }, [group](bool value) { Edit([=](settings::Values& cfg) { cfg.groups[group] = value; }); } });
}

form::Form OddsPage { "Odds", { 0, 0, PageBox.width, ViewHeight }, {
	form::Section("SectionRarity", {
		Chance("Unique", "Unique", &odds::Chances::unique, "UniqueTip"),
		Chance("Set", "SetItems", &odds::Chances::set, "SetTip"),
		Chance("Rare", "Rare", &odds::Chances::rare, "RareTip"),
		form::Toggle("MagicFind", "MagicFind", { [] { return app::ReadSettings().magicFind; }, [](bool value) { Edit([=](settings::Values& cfg) { cfg.magicFind = value; }); } })
		    .Tooltip("MagicFindTip"),
		form::Toggle("BoughtUniques", "BoughtUniques", { [] { return app::ReadSettings().boughtUniques; }, [](bool value) { Edit([=](settings::Values& cfg) { cfg.boughtUniques = value; }); } })
		    .Tooltip("BoughtUniquesTip"),
	}),
	form::Section("SectionItemLevel", {
		Offset("MinOffset", "Lowest", &settings::Values::minOffset),
		Offset("MaxOffset", "Highest", &settings::Values::maxOffset),
	}),
} };

form::Form PricePage { "Price", { 0, 0, PageBox.width, ViewHeight }, {
	form::Section("SectionPrice", {
		Percent("Equipment", "Equipment", &settings::Values::equipmentPrice, "PriceTip"),
		Percent("Jewelry", "Jewelry", &settings::Values::jewelryPrice, "PriceTip"),
	}),
	form::Section("SectionByLevel", {
		Percent("First", "AtLevel1", &settings::Values::firstPrice, "ByLevelTip"),
		Percent("Last", "AtLevel99", &settings::Values::lastPrice, "ByLevelTip"),
	}),
} };

form::Form ExtrasPage { "Extras", { 0, 0, PageBox.width, ViewHeight }, {
	form::Section("SectionUpgrade", {
		Times("Exceptional", "Exceptional", &settings::Values::exceptionalTenths),
		Times("Elite", "Elite", &settings::Values::eliteTenths),
	}),
	form::Section("SectionSockets", {
		form::Slider("SocketChance", "SocketChance", { 0, 100 }, [](int v) { return std::to_string(v) + "%"; }, Number(&settings::Values::socketChance))
		    .Tooltip("SocketTip"),
	}),
} };

form::Form PoolPage { "Pool", { 0, 0, PageBox.width, ViewHeight }, {
	form::Section("SectionPool", {
		form::Text("Hint", "PoolHint"),
		Group("Wands", "wands", 0),
		Group("Scepters", "scepters", 1),
		Group("Staves", "staves", 2),
		Group("Orbs", "orbs", 3),
		Group("Daggers", "daggers", 4),
		Group("Amazon", "amazon_weapons", 5),
		Group("Druid", "druid_helms", 6),
		Group("Barbarian", "barbarian_helms", 7),
		Group("Paladin", "paladin_shields", 8),
		Group("Necromancer", "necromancer_heads", 9),
		Group("Warlock", "warlock_grimoires", 10),
		Group("Jewels", "jewels", 11),
		Group("Charms", "charms", 12),
		form::Toggle("EventCharms", "EventCharms", { [] { return app::ReadSettings().eventCharms; }, [](bool value) { Edit([=](settings::Values& cfg) { cfg.eventCharms = value; }); } })
		    .Tooltip("EventCharmsTip"),
	}),
} };
static_assert(settings::Groups.size() == 13); // one row each above

std::array<form::Form*, PageCount> const Pages { &OddsPage, &PricePage, &ExtrasPage, &PoolPage };

ui::ScrollArea OddsArea { "OddsArea", { 0, 0, PageBox.width, ViewHeight } };
ui::ScrollArea PriceArea { "PriceArea", { 0, 0, PageBox.width, ViewHeight } };
ui::ScrollArea ExtrasArea { "ExtrasArea", { 0, 0, PageBox.width, ViewHeight } };
ui::ScrollArea PoolArea { "PoolArea", { 0, 0, PageBox.width, ViewHeight } };
std::array<ui::ScrollArea*, PageCount> const Areas { &OddsArea, &PriceArea, &ExtrasArea, &PoolArea };

ui::PanelShell Shell { Name, Spec, { .title = app::Text.Ref("Title"), .tabs = true, .footer = ui::SmallButton.height } };
ui::TabList    Tabs { "Tabs", { app::Text.Ref("TabOdds"), app::Text.Ref("TabPrice"), app::Text.Ref("TabExtras"), app::Text.Ref("TabPool") },
    Shell.TabRow().x, Shell.TabRow().y, Shell.TabRow().width };
ui::TabSprites TabPictures;
ui::Bumpers    Shoulders; // of a controller
ui::Footer     Reset { Shell.FooterBox(), ui::SmallButton, { { "Reset", "@d2r:CfgDefault" } } }; // of the shown tab

auto Shown() -> size_t { return Tabs.Chosen().value_or(0); }

// The settings of one tab, at their defaults.
auto WithDefaults(settings::Values cfg, size_t page) -> settings::Values {
	const settings::Values def;
	if (page == Odds) {
		cfg.chances   = def.chances;
		cfg.magicFind = def.magicFind;
		cfg.boughtUniques = def.boughtUniques;
		cfg.minOffset = def.minOffset;
		cfg.maxOffset = def.maxOffset;
	} else if (page == Price) {
		cfg.equipmentPrice = def.equipmentPrice;
		cfg.jewelryPrice   = def.jewelryPrice;
		cfg.firstPrice     = def.firstPrice;
		cfg.lastPrice      = def.lastPrice;
	} else if (page == Extras) {
		cfg.exceptionalTenths = def.exceptionalTenths;
		cfg.eliteTenths       = def.eliteTenths;
		cfg.socketChance      = def.socketChance;
	} else {
		cfg.groups      = def.groups; // the item codes of the file stay
		cfg.eventCharms = def.eventCharms;
	}
	return cfg;
}

void Refresh() {
	const auto cfg = app::ReadSettings();
	Pages[Shown()]->Refresh(Gui);
	Reset.SetEnabled(Gui, "Reset", cfg != WithDefaults(cfg, Shown()));
}

void Bind(ui::WidgetHandle panel) {
	Shell.Bind(Gui, panel);
	Mouse.Reset();
	(void)TabPictures.Make(); // only if it did not happen at startup
	Tabs.Bind(Gui, panel);    // and the pages
	constexpr const char* TabKeys[] { "TabOdds", "TabPrice", "TabExtras", "TabPool" };
	for (size_t i = 0; i < PageCount; ++i) Tabs.SetText(Gui, i, app::Text.Get(TabKeys[i]));
	Reset.Bind(Gui, panel);
	for (size_t i = 0; i < PageCount; ++i) {
		Areas[i]->Bind(Gui, panel);
		Pages[i]->Bind(Gui, panel);
	}
	Refresh();
}

auto Build() -> std::string {
	ui::PanelLayout layout = Shell.Layout();
	layout.Add(Tabs.Json(TabPictures, Shell.Border()));
	for (size_t i = 0; i < PageCount; ++i) {
		Pages[i]->Localize(app::Text);
		layout.Add(Tabs.PageJson(i, { Areas[i]->Json(*Pages[i]) }));
	}
	layout.Add(Reset.Json());
	return layout.Json();
}

void SaveChanges() {
	if (std::exchange(Unsaved, false)) app::SaveSettings(Gui.context);
}

void CloseLists() {
	for (auto* page : Pages) page->Closed(Gui);
}

void OnClosed() {
	Shell.Closed();
	for (auto* area : Areas) area->Closed();
	CloseLists();
	SaveChanges();
}

void OnFrame() {
	Mouse.Update();
	if (Pages[Shown()]->Frame(Gui, Areas[Shown()]->Clip(Gui, Mouse))) Refresh();
	if (!Mouse.Down()) SaveChanges();
}

void OnCommand(std::string_view command) {
	if (Tabs.OnCommand(Gui, command)) {
		Mouse.Reset();
		return;
	}
	if (!Pages[Shown()]->OnCommand(Gui, command)) {
		if (command != "Reset") return;
		Edit([](settings::Values& cfg) { cfg = WithDefaults(cfg, Shown()); });
	}
	SaveChanges();
}

ui::PanelGroup Panel {
	{ {
		.id      = Id,
		.name    = Name,
		.path    = Path,
		.layout  = Build,
		.bind    = [](ui::WidgetHandle panel, bool) { Bind(panel); },
		.refresh = Refresh,
		.frame   = OnFrame,
		.closed  = OnClosed,
		.command = OnCommand,
	} },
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
	Shell.Load(Gui.context, resources, app::PluginId, Scrolling);
	for (auto* area : Areas) Scrolling.Add(*area);
	if (!Scrolling.Listen(Gui.context, input, Gui.widgets)) Gui.context->LogInfo("This D2RLoader cannot keep the mouse wheel on the panel.");
	for (auto* page : Pages) page->Load(Gui.context, resources, app::PluginId);
	Tabs.SetPanel(PageBox);
	Tabs.AddSprites(TabPictures);
	// Without this the tabs have no art, and Load() logs why.
	(void)TabPictures.Load(Gui.context, resources, app::PluginId);
	const bool listening = Shoulders.Listen(Gui.context, input, [](int direction) {
		if (!Panel.IsOpen(0) || !Tabs.Step(Gui, direction)) return false;
		Mouse.Reset();
		Panel.Update();
		return true;
	});
	if (!listening) Gui.context->LogInfo("This D2RLoader cannot switch tabs with a controller.");
	return Panel.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame, .events = events });
}

auto Toggle() -> bool { return Panel.Toggle(); }
auto Reveal() -> bool { return Panel.Reveal(); }

}
