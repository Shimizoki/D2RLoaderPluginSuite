#include "panel.hpp"

#include "editor.hpp"
#include "prefs.hpp"
#include "rewards.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/window.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <vector>

namespace panel {

namespace {

using app::Gui;
using app::Lock;
using app::Now;
using app::Text;

constexpr ui::Box               Frame { -750, -830, 1'500, 1'500 };
constexpr const ui::FrameStyle& Style = ui::frames::ModalXlOneSlot;
constexpr int                   Left  = Frame.x + 110;
constexpr int                   Width = Frame.width - 220;
constexpr int                   Right = Left + Width;

// The tabs stand on the box that has the content of the view, and share its width. Their last row is its top edge.
constexpr ui::Box Content { Frame.x + 70, Frame.y + 224, Frame.width - 140, 1'208 };
constexpr int     TabHeight  = 91;
constexpr int     TabY       = Content.y - (TabHeight - 1);
constexpr size_t  RewardsTab = 1, SettingsTab = 2; // the monsters are tab 0

constexpr const char* ContentEdge = "[0.36,0.30,0.19,0.9]";

constexpr int ScrollX     = Right - ui::scroll::Width;
constexpr int ListRight   = ScrollX - 28; // the rows end here
constexpr int MonsterRows = 15;
constexpr int MonsterRowY = Frame.y + 565;
constexpr int MonsterRow  = 56;
constexpr int RewardRows  = 8;
constexpr int RewardRowY  = Frame.y + 365; // the last row ends where the last monster does
constexpr int RewardRow   = 130;
constexpr int ActCount    = 5;

constexpr int FilterY   = Frame.y + 415;
constexpr int TypeWidth = 340;
constexpr int ActWidth  = 300;
constexpr int Gap       = 16;
constexpr int ZoneX     = Left + TypeWidth + ActWidth + 2 * Gap;
constexpr int ZoneWidth = Right - ZoneX;
constexpr int ColumnY   = Frame.y + 495;

// The settings are in two groups. A heading and a row have these heights.
constexpr int SettingHead = 48;
constexpr int SettingRow  = 90;
constexpr int SettingCard = SettingRow - 10;
constexpr int MonstersY   = Frame.y + 244;
constexpr int RewardsY    = MonstersY + SettingHead + 3 * SettingRow + 4;
constexpr int RewardMoreY = RewardsY + SettingHead + SettingRow; // hidden without rewards
constexpr int ButtonY     = Frame.y + 1'310; // the buttons at the bottom of the excludes

// The text of the excludes.
constexpr int    EditorRows    = 19;
constexpr int    EditorLine    = 46;
constexpr int    EditorY       = Frame.y + 356;
constexpr int    EditorWidth   = ListRight - Left - 40;
constexpr size_t EditorColumns = 72;
constexpr int    CharWidth     = 16; // about, to put the cursor at a click
constexpr int    ListWidth     = 440; // of the dropdowns of the settings

constexpr ui::TextStyle Heading { "$FontColorGoldYellow", "$MediumFontSize", "left" };
constexpr ui::TextStyle Number { "$FontColorLightGold", "$MediumFontSize", "right" };
constexpr ui::TextStyle Small { "$FontColorWhite", "$SmallFontSize", "left" };
constexpr ui::TextStyle Centered { "$FontColorWhite", "$SmallFontSize", "center" };

// A dark box with a thin edge. The top edge comes with the tabs, to be over the ones that are not chosen.
auto ContentTop() -> std::string { return ui::Element("RectangleWidget", "ContentTop", ui::Fields(ui::Box { Content.x, Content.y, Content.width, 3 }).Raw("color", ContentEdge)); }

void ContentBox(ui::PanelLayout& layout) {
	const auto box = [&](const std::string& name, const ui::Box& at, const char* color) { layout.Add(ui::Element("RectangleWidget", name, ui::Fields(at).Raw("color", color))); };
	box("ContentBack", Content, "[0.02,0.02,0.02,0.6]");
	box("ContentBottom", { Content.x, Content.y + Content.height - 3, Content.width, 3 }, ContentEdge);
	box("ContentLeft", { Content.x, Content.y, 3, Content.height }, ContentEdge);
	box("ContentRight", { Content.x + Content.width - 3, Content.y, 3, Content.height }, ContentEdge);
}

kc::Prefs Prefs; // UI thread only
bool      PrefsRead = false;

auto PrefsFile() -> std::filesystem::path {
	wchar_t    path[1024] {};
	uint32_t   size    = 0;
	const auto context = Gui.context;
	if (!D2RL::HasApi(context->api) || context->api->getStoragePath(context, D2RL::Storage::Kind::SaveFolder, path, static_cast<uint32_t>(std::size(path)), &size) != D2RL::Storage::Result::Success) return {};
	return std::filesystem::path(path) / L"shimizoki-kill-counter.prefs";
}

void ReadPrefs() {
	if (std::exchange(PrefsRead, true)) return;
	std::ifstream in(PrefsFile(), std::ios::binary);
	if (in) Prefs = kc::ParsePrefs(std::string(std::istreambuf_iterator<char>(in), {}));
}

void WritePrefs() {
	const auto file = PrefsFile();
	if (file.empty()) return;
	std::ofstream out(file, std::ios::binary | std::ios::trunc);
	out << kc::Format(Prefs);
	if (!out) Gui.context->LogWarn("Could not save the panel settings.");
}

// A dark box with a thin edge and a gold strip at the left, for one entry of a list. For a container of this size.
auto Card(int width, int height) -> std::vector<std::string> {
	std::vector<std::string> parts;
	const auto box = [&](const char* name, const ui::Box& at, const char* color) { parts.push_back(ui::Element("RectangleWidget", name, ui::Fields(at).Raw("color", color))); };
	constexpr const char* Edge = "[0.30,0.29,0.27,0.8]";
	box("CardBack", { 0, 0, width, height }, "[0.11,0.11,0.13,0.9]");
	box("CardTop", { 0, 0, width, 2 }, Edge);
	box("CardBottom", { 0, height - 2, width, 2 }, Edge);
	box("CardRight", { width - 2, 0, 2, height }, Edge);
	box("CardStrip", { 0, 0, 6, height }, "[0.45,0.36,0.18,0.95]");
	return parts;
}

auto RewardsOn() -> bool {
	const std::scoped_lock guard(Lock);
	return Now.settings.rewards;
}

ui::TabSprites TabPictures;
ui::Bumpers    Shoulders; // of a controller

// The same window and controls for all views. The widgets belong to one view each.
struct Chrome {
	// `tab` is the one of this view, which stays chosen.
	Chrome(size_t tab, uint32_t seed, int scrollY, int scrollHeight)
	    : window("Frame", Frame, Style, seed), close("Close", ui::SlotButton(Frame, Style, Frame.width - Style.mount.x)),
	      scroll("Scroll", ScrollX, scrollY, scrollHeight), own(tab) {
		tabs.Choose({}, own);
	}

	// The layout takes the references. Text that the code sets on a tab does not, so Bind sets the words.
	static constexpr const char* TabKeys[] { "TabMonsters", "TabRewards", "TabSettings" };

	// The window, the title and the tabs. The controls of the view go on top.
	void Json(ui::PanelLayout& layout) const {
		layout.Add(window.Json());
		layout.Add(ui::TextBox("Heading", { Frame.x + 150, Frame.y + 33, Frame.width - 300, 64 }, Text.Ref("Title"), ui::TitleStyle));
		layout.Add(close.Json());
		ContentBox(layout);
		layout.Add(tabs.Json(TabPictures, { ContentTop() }));
	}

	void Bind(ui::WidgetHandle panel) {
		window.Bind(Gui, panel);
		close.Bind(Gui, panel);
		(void)TabPictures.Make(); // only if it did not happen at startup
		tabs.Bind(Gui, panel);
		for (size_t i = 0; i < std::size(TabKeys); ++i) tabs.SetText(Gui, i, Text.Get(TabKeys[i]));
		ShowTabs();
		scroll.Bind(Gui, panel);
		mouse.Reset();
	}

	// The Rewards tab is only there with rewards.
	void ShowTabs() {
		tabs.SetShown(Gui, RewardsTab, RewardsOn());
		tabs.Choose(Gui, own);
	}

	// The tab of a click. Nothing if the command is not from a tab.
	auto PickTab(std::string_view command) -> std::optional<size_t> {
		const auto picked = tabs.OnCommand(Gui, command);
		if (picked) tabs.Choose(Gui, own); // the view of that tab shows it as chosen
		return picked;
	}

	// The tab that is one to the left (-1) or right (+1) of the one of this view.
	auto NextTab(int direction) -> std::optional<size_t> {
		if (!tabs.Step(Gui, direction)) return std::nullopt;
		const auto next = tabs.Chosen();
		tabs.Choose(Gui, own);
		return next;
	}

	// True if the player dragged the handle of the scrollbar.
	auto Drag() -> bool {
		mouse.Update();
		return scroll.Drag(Gui, mouse);
	}

	ui::WindowImage window;
	ui::CloseButton close;
	size_t          own;
	ui::TabList     tabs { "Tabs", { Text.Ref("TabMonsters"), Text.Ref("TabRewards"), Text.Ref("TabSettings") }, Content.x, TabY, Content.width, TabHeight };
	ui::ScrollBar   scroll;
	ui::Mouse       mouse;
};

// ------------------------------------------------------------ monsters

struct MonsterLine {
	explicit MonsterLine(int i) : name("Name" + std::to_string(i)), kills("Kills" + std::to_string(i)) {}
	ui::Label name, kills;
};

// A dropdown of zones for one act, or for all. Only one is on the screen.
struct ZoneList {
	explicit ZoneList(int act)
	    : place("ZonePlace" + std::to_string(act), { ZoneX, FilterY, ZoneWidth, ui::Dropdown::Height }), list("Zone" + std::to_string(act), 0, 0, { Text.Ref("AllZones") }, ZoneWidth) {}
	ui::Placeable            place;
	ui::Dropdown             list;
	std::vector<std::string> zones; // without the entry for all zones
};

struct MonsterView {
	Chrome                   chrome { 0, 3, MonsterRowY, MonsterRows * MonsterRow };
	ui::Dropdown             type { "Type", Left, FilterY, { Text.Ref("AllTypes"), Text.Ref("TypeNormal"), Text.Ref("SuperUnique"), Text.Ref("Boss") }, TypeWidth };
	ui::Dropdown             act { "Act", Left + TypeWidth + Gap, FilterY, { Text.Ref("AllActs"), Text.Ref("Act1"), Text.Ref("Act2"), Text.Ref("Act3"), Text.Ref("Act4"), Text.Ref("Act5") }, ActWidth };
	std::vector<ZoneList>    zones;
	ui::SortArrows           sortName { "SortName", { Left + 180, ColumnY } };
	ui::SortArrows           sortKills { "SortKills", { ListRight - ui::SortArrows::Width, ColumnY } };
	ui::Label                totalAll { "TotalAll" }, total { "Total" }, deathsAll { "DeathsAll" }, deaths { "Deaths" };
	ui::Label                totalName { "TotalName" }, deathsName { "DeathsName" };
	std::vector<MonsterLine> lines;
	ui::WidgetHandle         search = ui::NoItem;
	kc::View                 view;

	MonsterView() {
		for (int i = 0; i <= ActCount; ++i) zones.emplace_back(i);
		for (int i = 0; i < MonsterRows; ++i) lines.emplace_back(i);
	}

	auto Labels() -> std::vector<ui::Label*> { return { &totalAll, &total, &deathsAll, &deaths, &totalName, &deathsName }; }
};

// ------------------------------------------------------------ rewards

struct RewardLine {
	explicit RewardLine(int i)
	    : number(std::to_string(i)), y(RewardRowY + i * RewardRow), name("RewardName" + number), items("RewardItems" + number), progress("RewardProgress" + number),
	      place("RewardPlace" + number, { ListRight - 236, y + 48, 220, 60 }), card("RewardCard" + number, { Left, y + 4, ListRight - Left, RewardRow - 8 }),
	      claim("Claim" + number, Text.Ref("Claim"), { 0, 0, 0.6F }, ui::SmallButton) {}
	std::string   number;
	int           y;
	ui::Label     name, items, progress;
	ui::Placeable place;
	ui::Placeable card;
	ui::Button    claim;
	uint64_t      reward = 0;
};

struct RewardView {
	Chrome                  chrome { RewardsTab, 4, RewardRowY, RewardRows * RewardRow };
	ui::Dropdown            filter { "Filter", -240, Frame.y + 260, { Text.Ref("FilterAll"), Text.Ref("FilterIncomplete"), Text.Ref("FilterComplete") }, 480 };
	std::vector<RewardLine> lines;
	ui::Label               status { "Status" };
	int                     show = 0;

	RewardView() {
		for (int i = 0; i < RewardRows; ++i) lines.emplace_back(i);
	}
};

std::unique_ptr<MonsterView>     Monsters;
std::unique_ptr<RewardView>      Rewards;
std::unique_ptr<ui::PanelGroup>  Group;

auto MonsterLayout() -> std::string {
	auto& v = *Monsters;
	for (int i = 0; i <= ActCount; ++i) {
		auto& zone = v.zones[static_cast<size_t>(i)];
		{
			const std::scoped_lock guard(Lock);
			zone.zones = kc::ZoneNames(Now.catalog, i);
		}
		std::vector<std::string> items { Text.Ref("AllZones") };
		items.insert(items.end(), zone.zones.begin(), zone.zones.end());
		zone.list.SetItems(std::move(items));
	}

	ui::PanelLayout layout("shimizoki-kill-counter/Monsters", "Close", Frame);
	v.chrome.Json(layout);

	const auto pair = [&](const char* name, const char* value, int x, int y) {
		layout.Add(ui::TextBox(name, { x, y, 420, 40 }, "", Heading));
		layout.Add(ui::TextBox(value, { x + 400, y, 200, 40 }, "", Number));
	};
	layout.Add(ui::TextBox("AllKills", { Left, Frame.y + 248, 420, 40 }, Text.Ref("AllKills"), Heading));
	layout.Add(ui::TextBox("TotalAll", { Left + 400, Frame.y + 248, 200, 40 }, "", Number));
	layout.Add(ui::TextBox("AllDeaths", { Left, Frame.y + 292, 420, 40 }, Text.Ref("AllDeaths"), Heading));
	layout.Add(ui::TextBox("DeathsAll", { Left + 400, Frame.y + 292, 200, 40 }, "", Number));
	pair("TotalName", "Total", Right - 600, Frame.y + 248);
	pair("DeathsName", "Deaths", Right - 600, Frame.y + 292);

	layout.Add(ui::TextBox("SearchLabel", { Left, Frame.y + 345, 160, 50 }, Text.Ref("Search"), Heading));
	layout.Add(ui::Element("RectangleWidget", "SearchBack", ui::Fields(ui::Box { Left + 170, Frame.y + 345, Width - 170, 50 }).Raw("color", "[0.03,0.03,0.03,0.85]")));
	layout.Add(ui::Element("InputTextBoxWidget", "Search",
	    ui::Fields(ui::Box { Left + 185, Frame.y + 345, Width - 200, 50 })
	        .Int("maxStringLength", 80)
	        .Bool("canInsertNewlines", false)
	        .Text("backgroundColor", "$FontColorTransparent")
	        .Text("fontType", "12ptF")
	        .Raw("fontStyle", R"({"fontFace":"BlizzardGlobal","fontColor":"$FontColorWhite","pointSize":"$SmallFontSize"})")
	        .Raw("hint", R"({"text":)" + ui::Quote(Text.Ref("SearchHint")) + R"(,"style":"$StyleModalDialogDescription"})")));

	layout.Add(ui::TextBox("ColumnName", { Left, ColumnY, 180, ui::SortArrows::Height }, Text.Ref("ColumnMonster"), Heading));
	layout.Add(ui::TextBox("ColumnKills", { ListRight - 400, ColumnY, 400 - ui::SortArrows::Width - 8, ui::SortArrows::Height }, Text.Ref("ColumnKills"), { "$FontColorGoldYellow", "$MediumFontSize", "right" }));
	layout.Add(v.sortName.Json());
	layout.Add(v.sortKills.Json());
	for (int i = 0; i < MonsterRows; ++i) {
		const int y = MonsterRowY + i * MonsterRow;
		layout.Add(ui::TextBox("Name" + std::to_string(i), { Left, y, 900, MonsterRow }, ""));
		layout.Add(ui::TextBox("Kills" + std::to_string(i), { ListRight - 300, y, 300, MonsterRow }, "", Number));
	}
	layout.Add(v.chrome.scroll.Json());

	// The dropdowns are last, so their boxes are above the rest.
	for (auto& zone : v.zones) layout.Add(zone.place.Json({ zone.list.Json() }, &zone == &v.zones.front()));
	layout.Add(v.type.Json());
	layout.Add(v.act.Json());
	return layout.Json();
}

auto CurrentZones() -> ZoneList& { return Monsters->zones[static_cast<size_t>(Monsters->view.act)]; }

// Puts the dropdown of the selected act on the screen, with the selected zone.
void ShowZones() {
	auto& v = *Monsters;
	auto& current = CurrentZones();
	for (auto& zone : v.zones) zone.place.Show(Gui, &zone == &current);
	std::string name;
	{
		const std::scoped_lock guard(Lock);
		name = kc::ZoneName(Now.catalog, v.view.zone);
	}
	const auto found = std::find(current.zones.begin(), current.zones.end(), name);
	if (found == current.zones.end()) v.view.zone.clear();
	(void)current.list.Select(Gui, found == current.zones.end() ? 0 : static_cast<int>(found - current.zones.begin()) + 1);
}

auto DifficultyKey(int difficulty) -> const char* { return difficulty == 2 ? "DifficultyHell" : difficulty == 1 ? "DifficultyNightmare" : "DifficultyNormal"; }

void RefreshMonsters() {
	auto& v = *Monsters;
	std::vector<kc::Row> rows;
	std::string          totalAll, total, deathsAll, deaths;
	int                  difficulty = 0;
	bool                 noData     = false;
	{
		const std::scoped_lock guard(Lock);
		rows       = kc::BuildRows(Now.catalog, Now.progress, Now.difficulty, v.view);
		totalAll   = std::to_string(Now.progress.Sum(kc::AllDifficulties, false));
		total      = std::to_string(Now.progress.Sum(Now.difficulty, false));
		deathsAll  = std::to_string(Now.progress.Sum(kc::AllDifficulties, true));
		deaths     = std::to_string(Now.progress.Sum(Now.difficulty, true));
		difficulty = Now.difficulty;
		noData     = Now.catalog.monsters.empty();
	}
	v.totalAll.Set(Gui, totalAll);
	v.total.Set(Gui, total);
	v.deathsAll.Set(Gui, deathsAll);
	v.deaths.Set(Gui, deaths);
	const auto difficultyName = Text.Get(DifficultyKey(difficulty));
	v.totalName.Set(Gui, Text.Get("DifficultyKills", { difficultyName }));
	v.deathsName.Set(Gui, Text.Get("DifficultyDeaths", { difficultyName }));

	const auto arrows = [&](kc::SortBy by) {
		using State = ui::SortArrows::State;
		return v.view.sort != by ? State::Off : v.view.descending ? State::Down : State::Up;
	};
	v.sortName.Set(Gui, arrows(kc::SortBy::Name));
	v.sortKills.Set(Gui, arrows(kc::SortBy::Kills));

	v.chrome.scroll.SetContent(Gui, static_cast<int>(rows.size()), MonsterRows);
	for (int i = 0; i < MonsterRows; ++i) {
		const size_t at    = static_cast<size_t>(v.chrome.scroll.First() + i);
		auto&        line  = v.lines[static_cast<size_t>(i)];
		const bool   shown = at < rows.size();
		line.name.Set(Gui, shown ? rows[at].name : i == 0 ? Text.Get(noData ? "NoData" : "NoMatches") : "");
		line.kills.Set(Gui, shown ? std::to_string(rows[at].kills) : "");
	}
}

auto PlayerLevel() -> int {
	D2RL::UnitHandle        unit {};
	D2RL::Units::UnitInfo   info { .structSize = D2RL::Units::UnitInfoSize };
	constexpr auto          Found = D2RL::Units::Result::Success;
	if (app::Units->getLocalPlayer(Gui.context, &unit) != Found || app::Units->getUnitInfo(Gui.context, unit, &info) != Found) return 0;
	return static_cast<int>(info.levelId);
}

// `kept` is true when the player comes from another tab.
void BindMonsters(ui::WidgetHandle panel, bool kept) {
	auto& v = *Monsters;
	if (!kept) {
		ReadPrefs();
		const int                level = PlayerLevel();
		const std::scoped_lock   guard(Lock);
		v.view = kc::OpeningView(Prefs, Now.catalog, level);
		v.chrome.scroll.Reset();
	}
	v.chrome.Bind(panel);
	v.type.Bind(Gui, panel);
	v.act.Bind(Gui, panel);
	for (auto& zone : v.zones) {
		zone.place.Bind(Gui, panel);
		zone.list.Bind(Gui, panel);
	}
	v.sortName.Bind(Gui, panel);
	v.sortKills.Bind(Gui, panel);
	for (auto* label : v.Labels()) label->Bind(Gui, panel);
	for (auto& line : v.lines) {
		line.name.Bind(Gui, panel);
		line.kills.Bind(Gui, panel);
	}
	v.search = Gui.Find(panel, "Search");
	(void)Gui.widgets->setInputText(Gui.context, v.search, v.view.search.c_str());
	(void)v.type.Select(Gui, static_cast<int>(v.view.type));
	(void)v.act.Select(Gui, v.view.act);
	ShowZones();
	RefreshMonsters();
}

// Every UI update: the search text has no event for each letter, and D2R needs help with a long list.
void MonsterFrame() {
	auto& v = *Monsters;
	CurrentZones().list.Update(Gui);
	if (v.chrome.Drag()) RefreshMonsters();
	// A click on the search box gives it the keyboard.
	if (v.chrome.mouse.Pressed()) {
		D2RL::Widgets::ScreenRect box {};
		const auto                point = v.chrome.mouse.Position(Gui);
		if (point && Gui.widgets->getWidgetScreenRect(Gui.context, v.search, &box) == ui::Ok && point->x >= box.x && point->x < box.x + box.width && point->y >= box.y
		    && point->y < box.y + box.height && Gui.widgets->serviceSize >= D2RL::WidgetServiceFocusWidgetFieldEnd) {
			(void)Gui.widgets->focusWidget(Gui.context, v.search);
		}
	}
	char     text[256] {};
	uint32_t size = 0;
	if (Gui.widgets->getInputText(Gui.context, v.search, text, sizeof(text), &size) != ui::Ok || v.view.search == text) return;
	v.view.search = text;
	v.chrome.scroll.Reset();
	RefreshMonsters();
}

auto MonsterCommand(std::string_view command) -> bool {
	auto& v = *Monsters;
	if (command == "Type") {
		v.view.type = static_cast<kc::TypeFilter>(v.type.Selected(Gui).value_or(0));
	} else if (command == "Act") {
		const int act = v.act.Selected(Gui).value_or(0);
		if (act == v.view.act) return true;
		CurrentZones().list.Closed(Gui);
		v.view.act = std::clamp(act, 0, ActCount);
		ShowZones();
	} else if (command.starts_with("Zone")) {
		auto&     current = CurrentZones();
		const int index   = current.list.Selected(Gui).value_or(0) - 1;
		const std::scoped_lock guard(Lock);
		v.view.zone = index >= 0 && index < static_cast<int>(current.zones.size()) ? kc::ZoneKey(Now.catalog, current.zones[static_cast<size_t>(index)]) : std::string {};
	} else if (const bool byName = v.sortName.Clicked(command) != ui::SortArrows::State::Off; byName || v.sortKills.Clicked(command) != ui::SortArrows::State::Off) {
		// The arrow that was clicked gives the order. A click on the order that is set removes it.
		const auto by   = byName ? kc::SortBy::Name : kc::SortBy::Kills;
		const bool down = (byName ? v.sortName : v.sortKills).Clicked(command) == ui::SortArrows::State::Down;
		if (v.view.sort == by && v.view.descending == down) v.view.sort = kc::SortBy::None, v.view.descending = false;
		else v.view.sort = by, v.view.descending = down;
	} else {
		return v.chrome.scroll.OnCommand(command);
	}
	v.chrome.scroll.Reset();
	return true;
}

// ------------------------------------------------------------ rewards view

auto RewardLayout() -> std::string {
	auto& v = *Rewards;
	ui::PanelLayout layout("shimizoki-kill-counter/Rewards", "Close", Frame);
	v.chrome.Json(layout);
	for (const auto& line : v.lines) {
		layout.Add(line.card.Json(Card(ListRight - Left, RewardRow - 8))); // hidden with its row
		layout.Add(ui::TextBox("RewardName" + line.number, { Left + 28, line.y + 14, 760, 50 }, "", Heading));
		layout.Add(ui::TextBox("RewardItems" + line.number, { Left + 28, line.y + 64, ListRight - Left - 270, 44 }, "", Small));
		layout.Add(ui::TextBox("RewardProgress" + line.number, { ListRight - 516, line.y + 45, 260, 60 }, "", Number));
		layout.Add(line.place.Json({ line.claim.Json() }));
	}
	layout.Add(v.chrome.scroll.Json());
	layout.Add(ui::TextBox("Status", { Left, Frame.y + 318, Width, 44 }, "", Centered));
	layout.Add(v.filter.Json());
	return layout.Json();
}

// One item of a reward, with the words of the current language.
auto DescribeItem(const std::string& output, const std::map<std::string, std::string, std::less<>>& itemNames) -> std::string {
	const auto request = kc::ParseOutput(output);
	if (!request) return output;
	if (!request->treasureClass.empty()) return Text.Get("DropsOf", { request->treasureClass });
	const auto name = itemNames.find(request->code);
	auto       one  = request->code == "gld" ? Text.Get("Gold") : name != itemNames.end() ? name->second : request->code;
	constexpr const char* Qualities[] { nullptr, "QualityLow", nullptr, "QualitySuperior", "QualityMagic", "QualitySet", "QualityRare", "QualityUnique", "QualityCrafted" };
	if (const char* quality = Qualities[std::clamp(request->quality, 0, 8)]; quality != nullptr) one = Text.Get(quality, { one });
	if (request->ethereal) one = Text.Get("Ethereal", { one });
	if (request->sockets > 0) one = Text.Get("Sockets", { one, std::to_string(request->sockets) });
	if (request->amount > 0) one = Text.Get("Amount", { one, std::to_string(request->amount) });
	if (request->copies > 1) one = Text.Get("Copies", { one, std::to_string(request->copies) });
	return one;
}

// A reward of the list before it has words.
struct Listed {
	kc::Reward      reward;
	std::string     monster; // shown name, can be empty
	kc::RewardState state;
	uint64_t        claims  = 0;
	bool            dynamic = false;
	bool            here    = true;
};

struct Shown {
	uint64_t    reward = 0;
	std::string name, items, progress;
	bool        ready = false;
};

auto Words(const Listed& listed, const std::map<std::string, std::string, std::less<>>& itemNames) -> Shown {
	const auto& reward = listed.reward;
	Shown       row;
	row.reward = reward.hash;
	row.ready  = listed.state.ready;
	row.name   = reward.target == kc::Target::TotalKills ? Text.Get("TotalKills") : reward.target == kc::Target::Deaths ? Text.Get("PlayerDeaths") : !listed.monster.empty() ? listed.monster : reward.id;
	if (reward.difficulty == kc::AllDifficulties) row.name = Text.Get("AllDifficultiesTag", { row.name });
	else if (!listed.here) row.name = Text.Get("DifficultyTag", { row.name, Text.Get(DifficultyKey(reward.difficulty)) });
	if (listed.dynamic) {
		row.items = Text.Get("TreasureDrop");
	} else {
		for (const auto& output : reward.outputs) {
			if (!output.item.empty()) row.items += (row.items.empty() ? "" : ", ") + DescribeItem(output.item, itemNames);
		}
	}
	row.progress = listed.state.claimed ? Text.Get("Claimed") : std::to_string(listed.state.have) + " / " + std::to_string(reward.required);
	if (reward.repeatable) row.items = listed.claims != 0 ? Text.Get("RepeatableClaimed", { row.items, std::to_string(listed.claims) }) : Text.Get("Repeatable", { row.items });
	return row;
}

void RefreshRewards() {
	auto& v = *Rewards;
	std::vector<Listed>                             listed;
	std::map<std::string, std::string, std::less<>> itemNames;
	std::string                                     message;
	bool                                            none = false;
	{
		const std::scoped_lock guard(Lock);
		message   = Now.message;
		itemNames = Now.itemNames;
		none      = Now.Rewards().rewards.empty();
		const auto add = [&](const kc::Reward& reward, bool dynamic) {
			const bool here = reward.difficulty == kc::AllDifficulties || reward.difficulty == Now.difficulty;
			if (!here && !Prefs.otherClaimable) return;
			const auto* monster = dynamic ? Now.catalog.Find(reward.monsters.front()) : reward.target == kc::Target::Monster ? Now.catalog.Resolve(reward.id) : nullptr;
			const auto  state   = kc::StateOf(Now.progress, reward, monster ? std::optional(monster->key) : std::nullopt);
			if (!here && !state.ready) return; // of another difficulty, only what can be claimed
			if (dynamic && (monster == nullptr || !Prefs.dynamic[static_cast<size_t>(monster->kind)])) return;
			// There is a dynamic reward for every monster, so only those with a kill are listed.
			if (dynamic && state.have == 0 && kc::Claims(Now.progress, reward) == 0) return;
			const bool done = state.claimed || state.ready;
			if ((v.show == 1 && done) || (v.show == 2 && !done)) return;
			listed.push_back({ reward, monster ? monster->name : std::string {}, state, reward.repeatable ? kc::Claims(Now.progress, reward) : 0, dynamic, here });
		};
		for (const auto& reward : Now.Rewards().rewards) add(reward, false);
		if (std::find(Prefs.dynamic.begin(), Prefs.dynamic.end(), true) != Prefs.dynamic.end()) {
			for (const auto& reward : Now.dynamic) add(reward, true);
		}
	}

	// The words come after the lock, because they ask D2RLoader.
	std::vector<Shown> rows;
	for (const auto& one : listed) rows.push_back(Words(one, itemNames));
	kc::SortRewards(rows, Prefs.rewardSort, Prefs.claimableFirst);
	const auto status = !message.empty() ? Text.Get(message) : none ? Text.Get("NoRewards") : std::string {};

	v.chrome.scroll.SetContent(Gui, static_cast<int>(rows.size()), RewardRows);
	v.status.Set(Gui, status);
	for (int i = 0; i < RewardRows; ++i) {
		const size_t at    = static_cast<size_t>(v.chrome.scroll.First() + i);
		auto&        line  = v.lines[static_cast<size_t>(i)];
		const bool   shown = at < rows.size();
		line.reward        = shown ? rows[at].reward : 0;
		line.name.Set(Gui, shown ? rows[at].name : "");
		line.items.Set(Gui, shown ? rows[at].items : "");
		line.progress.Set(Gui, shown ? rows[at].progress : "");
		line.place.Show(Gui, shown);
		line.card.Show(Gui, shown);
		line.claim.SetEnabled(Gui, shown && rows[at].ready);
	}
}

void BindRewards(ui::WidgetHandle panel) {
	auto& v = *Rewards;
	v.chrome.Bind(panel);
	v.filter.Bind(Gui, panel);
	v.status.Bind(Gui, panel);
	for (auto& line : v.lines) {
		line.name.Bind(Gui, panel);
		line.items.Bind(Gui, panel);
		line.progress.Bind(Gui, panel);
		line.place.Bind(Gui, panel);
		line.card.Bind(Gui, panel);
		line.claim.Bind(Gui, panel);
	}
	(void)v.filter.Select(Gui, v.show);
	RefreshRewards();
}

auto RewardCommand(const D2RL::PluginContext* context, std::string_view command) -> bool {
	auto& v = *Rewards;
	if (command == "Filter") {
		const int show = v.filter.Selected(Gui).value_or(0);
		if (show != v.show) v.chrome.scroll.Reset();
		v.show = show;
	} else if (command.starts_with("Claim") && command.size() == 6) {
		const int row = command[5] - '0';
		if (row >= 0 && row < RewardRows && v.lines[static_cast<size_t>(row)].reward != 0) rewards::Claim(context, v.lines[static_cast<size_t>(row)].reward);
	} else {
		return v.chrome.scroll.OnCommand(command);
	}
	return true;
}

void RewardFrame() {
	if (Rewards->chrome.Drag()) RefreshRewards();
}

// ------------------------------------------------------------ settings view

struct DynamicRow {
	kc::Kind    kind;
	const char* command;
	const char* text; // string key
};
constexpr DynamicRow DynamicRows[] { { kc::Kind::Boss, "DynamicBoss", "Bosses" }, { kc::Kind::SuperUnique, "DynamicSuperUnique", "SuperUniques" }, { kc::Kind::Normal, "DynamicNormal", "Regular" } };

// The controls at the right of a row, for a row at `y`.
constexpr int  CheckX    = Right - 24 - ui::Checkbox::Size;
constexpr int  ListX     = Right - 24 - ListWidth;
constexpr auto CheckY(int y) -> int { return y + (SettingCard - ui::Checkbox::Size) / 2; }
constexpr auto ListY(int y) -> int { return y + (SettingCard - ui::Dropdown::Height) / 2; }
auto           EditAt(int y) -> ui::Position { return { Right - 24 - ui::Scaled(ui::SmallButton.width, 0.6F), y + (SettingCard - ui::Scaled(ui::SmallButton.height, 0.6F)) / 2, 0.6F }; }

// The rows below "Enable Rewards", from the top of their container.
constexpr int MoreRewardSort = 0;
constexpr int MoreFirst      = SettingRow;
constexpr int MoreOthers     = 2 * SettingRow;
constexpr int MoreHead       = 3 * SettingRow;
constexpr int MoreDynamic    = MoreHead + SettingHead;
constexpr int MoreNoRepeat   = MoreDynamic + 3 * SettingRow;
constexpr int MoreHeight     = MoreNoRepeat + SettingRow;

// The same place in the container as on the panel: its left edge is at x = 0.
constexpr auto InMore(int x) -> int { return x - Left; }

auto DynamicBox(int row) -> ui::Checkbox { return { DynamicRows[row].command, InMore(CheckX), CheckY(MoreDynamic + row * SettingRow) }; }

struct SettingsView {
	Chrome        chrome { SettingsTab, 5, MonstersY, SettingRow };
	ui::Placeable more { "MoreRewards", { Left, RewardMoreY, Width, MoreHeight } };

	ui::Dropdown open { "OpenStyle", ListX, ListY(MonstersY + SettingHead), { Text.Ref("Default"), Text.Ref("KeepState"), Text.Ref("CurrentLocation") }, ListWidth };
	ui::Dropdown killSort { "KillSort", ListX, ListY(MonstersY + SettingHead + SettingRow), { Text.Ref("Default"), Text.Ref("KeepState"), Text.Ref("NameAsc"), Text.Ref("NameDsc"), Text.Ref("CountAsc"), Text.Ref("CountDsc") }, ListWidth };
	ui::Button   excluded { "EditExcluded", Text.Ref("Edit"), EditAt(MonstersY + SettingHead + 2 * SettingRow), ui::SmallButton };
	ui::Checkbox rewards { "RewardsOn", CheckX, CheckY(RewardsY + SettingHead) };
	ui::Dropdown rewardSort { "RewardSort", InMore(ListX), ListY(MoreRewardSort), { Text.Ref("Default"), Text.Ref("NameAsc"), Text.Ref("NameDsc") }, ListWidth };
	ui::Checkbox first { "ClaimFirst", InMore(CheckX), CheckY(MoreFirst) };
	ui::Checkbox others { "Others", InMore(CheckX), CheckY(MoreOthers) };
	std::array<ui::Checkbox, 3> dynamic { DynamicBox(0), DynamicBox(1), DynamicBox(2) }; // in the order of DynamicRows
	ui::Button   noRepeat { "EditNoRepeat", Text.Ref("Edit"), { InMore(EditAt(0).x), EditAt(MoreNoRepeat).y, 0.6F }, ui::SmallButton };
};

std::unique_ptr<SettingsView> Settings;

// One list of the excludes at a time.
struct ExcludesView {
	ExcludesView() {
		for (int i = 0; i < EditorRows; ++i) lines.emplace_back("Line" + std::to_string(i));
	}

	Chrome                  chrome { SettingsTab, 6, EditorY, EditorRows * EditorLine };
	ui::Button              save { "SaveExcludes", Text.Ref("Save"), { -ui::SmallButton.width - 20, ButtonY }, ui::SmallButton };
	ui::Button              back { "Back", Text.Ref("Back"), { 20, ButtonY }, ui::SmallButton };
	ui::Label               title { "ExcludeTitle" }, status { "ExcludeStatus" };
	std::vector<ui::Label>  lines;
	kc::Editor              editor { EditorColumns };
	bool                    noRepeat = false; // which list
	std::string             result;           // string key for the result of the last save
	D2RL::Input::TextSessionHandle session = D2RL::Input::InvalidTextSessionHandle;
};

std::unique_ptr<ExcludesView> Excludes;

constexpr size_t SettingsIndex = 2;
constexpr size_t ExcludesIndex = 3;

auto SettingsLayout() -> std::string {
	auto&           v = *Settings;
	ui::PanelLayout layout("shimizoki-kill-counter/Settings", "Close", Frame);
	v.chrome.Json(layout);

	// A row is a card with its name. `left` and `top` are of the parent.
	const auto row = [](std::vector<std::string>& to, const std::string& name, int left, int top, const char* key) {
		to.push_back(ui::Container(name + "Card", { left, top, Width, SettingCard }, Card(Width, SettingCard)));
		to.push_back(ui::TextBox(name, { left + 28, top, Width - ListWidth - 80, SettingCard }, Text.Ref(key)));
	};

	std::vector<std::string> fixed;
	fixed.push_back(ui::TextBox("MonstersHeading", { Left, MonstersY, Width, SettingHead }, Text.Ref("TabMonsters"), Heading));
	row(fixed, "OpenRow", Left, MonstersY + SettingHead, "OpenStyle");
	row(fixed, "KillSortRow", Left, MonstersY + SettingHead + SettingRow, "SortOrder");
	row(fixed, "ExcludedRow", Left, MonstersY + SettingHead + 2 * SettingRow, "ExcludedMonsters");
	fixed.push_back(ui::TextBox("RewardsHeading", { Left, RewardsY, Width, SettingHead }, Text.Ref("TabRewards"), Heading));
	row(fixed, "EnableRow", Left, RewardsY + SettingHead, "EnableRewards");
	for (auto& element : fixed) layout.Add(std::move(element));
	layout.Add(v.excluded.Json());
	layout.Add(v.rewards.Json());

	std::vector<std::string> more;
	row(more, "RewardSortRow", 0, MoreRewardSort, "SortOrder");
	row(more, "FirstRow", 0, MoreFirst, "ClaimablesTop");
	row(more, "OthersRow", 0, MoreOthers, "ShowOthers");
	more.push_back(ui::TextBox("DynamicHeading", { 0, MoreHead, Width, SettingHead }, Text.Ref("DynamicHeading"), Heading));
	for (int i = 0; i < 3; ++i) {
		row(more, "DynamicRow" + std::to_string(i), 0, MoreDynamic + i * SettingRow, DynamicRows[i].text);
		more.push_back(v.dynamic[static_cast<size_t>(i)].Json());
	}
	row(more, "NoRepeatRow", 0, MoreNoRepeat, "NoRepeatableReward");
	more.push_back(v.noRepeat.Json());
	more.push_back(v.first.Json());
	more.push_back(v.others.Json());
	more.push_back(v.rewardSort.Json()); // its list opens over the rows below
	layout.Add(v.more.Json(more, RewardsOn()));

	// The lists open downwards, so the upper dropdown is the last.
	layout.Add(v.killSort.Json());
	layout.Add(v.open.Json());
	return layout.Json();
}

void RefreshSettings() {
	auto&      v  = *Settings;
	const bool on = RewardsOn();
	v.chrome.ShowTabs();
	v.more.Show(Gui, on);
	v.rewards.Set(Gui, on);
	v.others.Set(Gui, Prefs.otherClaimable);
	v.first.Set(Gui, Prefs.claimableFirst);
	for (size_t i = 0; i < 3; ++i) v.dynamic[i].Set(Gui, Prefs.dynamic[static_cast<size_t>(DynamicRows[i].kind)]);
}

void BindSettings(ui::WidgetHandle panel) {
	auto& v = *Settings;
	ReadPrefs();
	v.chrome.Bind(panel);
	v.more.Bind(Gui, panel);
	v.open.Bind(Gui, panel);
	v.killSort.Bind(Gui, panel);
	v.rewardSort.Bind(Gui, panel);
	v.others.Bind(Gui, panel);
	v.first.Bind(Gui, panel);
	v.rewards.Bind(Gui, panel);
	v.excluded.Bind(Gui, panel);
	v.excluded.SetEnabled(Gui, true);
	v.noRepeat.Bind(Gui, panel);
	v.noRepeat.SetEnabled(Gui, true);
	for (auto& box : v.dynamic) box.Bind(Gui, panel);
	(void)v.open.Select(Gui, static_cast<int>(Prefs.open));
	(void)v.killSort.Select(Gui, static_cast<int>(Prefs.killSort));
	(void)v.rewardSort.Select(Gui, static_cast<int>(Prefs.rewardSort));
	RefreshSettings();
}

// Changes the config file. Returns false if it could not be written.
auto SaveSettings(const D2RL::PluginContext* context, const std::function<void(kc::Settings&)>& change) -> bool {
	kc::Settings settings;
	{
		const std::scoped_lock guard(Lock);
		settings = Now.settings;
	}
	change(settings);
	if (!context->WriteConfig(kc::FormatSettings(settings).c_str())) {
		context->LogWarn("Could not write the config file.");
		return false;
	}
	const std::scoped_lock guard(Lock);
	Now.settings = std::move(settings);
	return true;
}

void SettingsCommand(std::string_view command) {
	auto&      v        = *Settings;
	const auto selected = [](const ui::Dropdown& list, auto value) { return static_cast<decltype(value)>(list.Selected(Gui).value_or(static_cast<int>(value))); };
	if (command == "EditExcluded" || command == "EditNoRepeat") {
		Excludes->noRepeat = command == "EditNoRepeat";
		Group->Show(ExcludesIndex);
		return;
	}
	if (command == "RewardsOn") {
		const bool on     = RewardsOn();
		const bool wanted = v.rewards.Checked(Gui, on);
		if (wanted != on) (void)SaveSettings(Gui.context, [&](kc::Settings& settings) { settings.rewards = wanted; });
		return;
	}
	// The values are read from the controls, so a message that a bind causes changes nothing.
	const auto before = kc::Format(Prefs);
	if (command == "OpenStyle") Prefs.open = selected(v.open, Prefs.open);
	else if (command == "KillSort") Prefs.killSort = selected(v.killSort, Prefs.killSort);
	else if (command == "RewardSort") Prefs.rewardSort = selected(v.rewardSort, Prefs.rewardSort);
	else if (command == "Others") Prefs.otherClaimable = v.others.Checked(Gui, Prefs.otherClaimable);
	else if (command == "ClaimFirst") Prefs.claimableFirst = v.first.Checked(Gui, Prefs.claimableFirst);
	else {
		size_t row = 0;
		while (row < 3 && command != DynamicRows[row].command) ++row;
		if (row == 3) return;
		auto& on = Prefs.dynamic[static_cast<size_t>(DynamicRows[row].kind)];
		on       = v.dynamic[row].Checked(Gui, on);
	}
	if (kc::Format(Prefs) == before) return;
	// A new sort order counts for the view that is already made.
	if (command == "KillSort" && Prefs.killSort != kc::KillSort::KeepState) {
		const std::scoped_lock guard(Lock);
		const auto             order = kc::OpeningView(Prefs, Now.catalog, 0);
		Monsters->view.sort          = order.sort;
		Monsters->view.descending    = order.descending;
	}
	WritePrefs();
}

// ------------------------------------------------------------ excludes view

auto ExcludesLayout() -> std::string {
	auto&           v = *Excludes;
	ui::PanelLayout layout("shimizoki-kill-counter/Excludes", "Close", Frame);
	v.chrome.Json(layout);
	layout.Add(ui::TextBox("ExcludeTitle", { Left, Frame.y + 244, Width, 50 }, "", Heading));
	layout.Add(ui::TextBox("ExcludeHint", { Left, Frame.y + 296, Width, 44 }, Text.Ref("ExcludeHint"), Small));
	layout.Add(ui::Element("RectangleWidget", "EditorBack", ui::Fields(ui::Box { Left, EditorY - 8, ListRight - Left, EditorRows * EditorLine + 16 }).Raw("color", "[0.03,0.03,0.03,0.85]")));
	for (int i = 0; i < EditorRows; ++i) layout.Add(ui::TextBox("Line" + std::to_string(i), { Left + 20, EditorY + i * EditorLine, EditorWidth, EditorLine }, "", Small));
	layout.Add(v.chrome.scroll.Json());
	layout.Add(ui::TextBox("ExcludeStatus", { Left, ButtonY - 2, Width / 2 - ui::SmallButton.width, 90 }, "", Small));
	layout.Add(v.save.Json());
	layout.Add(v.back.Json());
	return layout.Json();
}

void RefreshExcludes() {
	auto& v = *Excludes;
	v.chrome.scroll.SetContent(Gui, static_cast<int>(v.editor.Lines()), EditorRows);
	for (int i = 0; i < EditorRows; ++i) v.lines[static_cast<size_t>(i)].Set(Gui, v.editor.Line(static_cast<size_t>(v.chrome.scroll.First() + i)));
	v.status.Set(Gui, v.session == D2RL::Input::InvalidTextSessionHandle ? Text.Get("ClickToType") : v.result.empty() ? std::string {} : Text.Get(v.result));
}

// Scrolls to the line of the cursor.
void FollowCursor() {
	auto& v = *Excludes;
	v.chrome.scroll.SetContent(Gui, static_cast<int>(v.editor.Lines()), EditorRows);
	const int line  = static_cast<int>(v.editor.CursorLine());
	const int first = v.chrome.scroll.First();
	if (line < first) (void)v.chrome.scroll.Scroll(line - first);
	else if (line >= first + EditorRows) (void)v.chrome.scroll.Scroll(line - EditorRows + 1 - first);
}

void StopTyping() {
	auto& v = *Excludes;
	if (v.session != D2RL::Input::InvalidTextSessionHandle) (void)app::Input->endTextSession(Gui.context, v.session);
	v.session = D2RL::Input::InvalidTextSessionHandle;
}

// The characters and the edit keys. While the session is open the game gets no key.
void __cdecl OnText(const D2RL::PluginContext*, const D2RL::Input::TextEvent* event, void*) noexcept {
	using Kind = D2RL::Input::TextEventKind;
	auto& v    = *Excludes;
	if (event->kind == Kind::Ended) {
		v.session = D2RL::Input::InvalidTextSessionHandle;
	} else if (!Group->IsOpen(ExcludesIndex)) {
		StopTyping(); // never keep the keyboard without the text on the screen
		return;
	} else if (event->kind == Kind::EditKey && event->virtualKey == 0x1B) { // Escape
		Group->Show(SettingsIndex);
		return;
	} else {
		const bool used = event->kind == Kind::Character ? v.editor.Type(static_cast<char32_t>(event->codePoint))
		                                                 : event->kind == Kind::EditKey && v.editor.Press(event->virtualKey);
		if (!used) return;
		v.result.clear();
		FollowCursor();
	}
	Group->Update();
}

void StartTyping() {
	auto& v = *Excludes;
	if (v.session != D2RL::Input::InvalidTextSessionHandle) return;
	const D2RL::Input::TextSessionRegistration registration {
		.structSize = D2RL::Input::TextSessionRegistrationSize,
		.callback   = OnText,
	};
	if (app::Input->beginTextSession(Gui.context, &registration, &v.session) != D2RL::Input::Result::Success) {
		v.session = D2RL::Input::InvalidTextSessionHandle;
		Gui.context->LogWarn("Could not take the keyboard for the text.");
	}
}

void BindExcludes(ui::WidgetHandle panel) {
	auto& v = *Excludes;
	v.chrome.Bind(panel);
	v.save.Bind(Gui, panel);
	v.back.Bind(Gui, panel);
	v.title.Bind(Gui, panel);
	v.status.Bind(Gui, panel);
	for (auto& line : v.lines) line.Bind(Gui, panel);
	{
		const std::scoped_lock guard(Lock);
		v.editor.Set(kc::JoinNames(v.noRepeat ? Now.settings.noRepeat : Now.settings.excluded));
	}
	v.result.clear();
	v.chrome.scroll.Reset();
	v.save.SetEnabled(Gui, true);
	v.back.SetEnabled(Gui, true);
	v.title.Set(Gui, Text.Get(v.noRepeat ? "NoRepeatableReward" : "ExcludedMonsters"));
	StartTyping();
	RefreshExcludes();
}

// A click on a line puts the cursor there, about at the character below the mouse.
void ExcludesFrame() {
	auto& v = *Excludes;
	if (v.chrome.Drag()) RefreshExcludes();
	if (!v.chrome.mouse.Pressed()) return;
	const auto point = v.chrome.mouse.Position(Gui);
	ui::WidgetHandle panel = ui::NoItem;
	if (!point || Gui.widgets->findPanel(Gui.context, "shimizoki-kill-counter/Excludes", &panel) != ui::Ok) return;
	for (int i = 0; i < EditorRows; ++i) {
		D2RL::Widgets::ScreenRect box {};
		if (Gui.widgets->getWidgetScreenRect(Gui.context, Gui.Find(panel, "Line" + std::to_string(i)), &box) != ui::Ok || box.width <= 0 || point->x < box.x
		    || point->x >= box.x + box.width || point->y < box.y || point->y >= box.y + box.height) {
			continue;
		}
		const float character = static_cast<float>(box.width) * CharWidth / EditorWidth;
		v.editor.Click(static_cast<size_t>(v.chrome.scroll.First() + i), static_cast<size_t>((point->x - box.x) / character));
		StartTyping(); // again, if the game took the keyboard
		RefreshExcludes();
		return;
	}
}

void SaveExcludes(const D2RL::PluginContext* context) {
	auto&      v     = *Excludes;
	const auto names = kc::ParseNames(v.editor.Text());
	const bool saved = SaveSettings(context, [&](kc::Settings& settings) { (v.noRepeat ? settings.noRepeat : settings.excluded) = names; });
	if (saved && app::Rebuild != nullptr) app::Rebuild(context);
	v.result = saved ? "Saved" : "NotSaved";
}

// Keeps the view for the next time.
void KeepView() {
	Prefs.last = Monsters->view;
	WritePrefs();
}

// The list that is on the screen, or null.
auto OpenView() -> Chrome* {
	if (!Group) return nullptr;
	if (Group->IsOpen(0)) return &Monsters->chrome;
	if (Group->IsOpen(ExcludesIndex)) return &Excludes->chrome;
	return Rewards && Group->IsOpen(1) ? &Rewards->chrome : nullptr;
}

// The same, and the settings, which have tabs but no list.
auto OpenChrome() -> Chrome* {
	if (Group && Group->IsOpen(SettingsIndex)) return &Settings->chrome;
	return OpenView();
}

// A click on the tab of the open view does nothing.
void ShowTab(size_t tab) {
	const size_t view = tab == SettingsTab ? SettingsIndex : tab;
	if ((tab != RewardsTab || RewardsOn()) && !Group->IsOpen(view)) Group->Show(view);
}

}

auto Register(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) -> bool {
	(void)TabPictures.Load(context, resources, app::PluginId); // without it the tabs have no art, and it logs why
	Excludes = std::make_unique<ExcludesView>();
	Excludes->chrome.tabs.AddSprites(TabPictures); // all views have tabs of the same sizes
	(void)Excludes->chrome.window.Load(context, resources, app::PluginId);
	Monsters = std::make_unique<MonsterView>();
	(void)Monsters->chrome.window.Load(context, resources, app::PluginId);

	std::vector<ui::PanelView> views { {
		.id      = "Monsters",
		.name    = "shimizoki-kill-counter/Monsters",
		.path    = "data/global/ui/layouts/shimizoki-kill-counter/Monstershd.json",
		.layout  = MonsterLayout,
		.bind    = [](ui::WidgetHandle panel, bool kept) { BindMonsters(panel, kept); },
		.refresh = RefreshMonsters,
		.frame   = MonsterFrame,
		.closed =
		    [] {
			    CurrentZones().list.Closed(Gui);
			    KeepView();
		    },
		.textEntry = true,
	} };
	{ // also without rewards, so the views keep their places
		Rewards = std::make_unique<RewardView>();
		(void)Rewards->chrome.window.Load(context, resources, app::PluginId);
		views.push_back({
		    .id      = "Rewards",
		    .name    = "shimizoki-kill-counter/Rewards",
		    .path    = "data/global/ui/layouts/shimizoki-kill-counter/Rewardshd.json",
		    .layout  = RewardLayout,
		    .bind    = [](ui::WidgetHandle panel, bool) { BindRewards(panel); },
		    .refresh = RefreshRewards,
		    .frame   = RewardFrame,
		    .closed  = {},
		});
	}
	Settings = std::make_unique<SettingsView>();
	(void)Settings->chrome.window.Load(context, resources, app::PluginId);
	views.push_back({
	    .id      = "Settings",
	    .name    = "shimizoki-kill-counter/Settings",
	    .path    = "data/global/ui/layouts/shimizoki-kill-counter/Settingshd.json",
	    .layout  = SettingsLayout,
	    .bind    = [](ui::WidgetHandle panel, bool) { BindSettings(panel); },
	    .refresh = RefreshSettings,
	    .frame   = {},
	    .closed  = {},
	});
	views.push_back({
	    .id        = "Excludes",
	    .name      = "shimizoki-kill-counter/Excludes",
	    .path      = "data/global/ui/layouts/shimizoki-kill-counter/Excludeshd.json",
	    .layout    = ExcludesLayout,
	    .bind      = [](ui::WidgetHandle panel, bool) { BindExcludes(panel); },
	    .refresh   = RefreshExcludes,
	    .frame     = ExcludesFrame,
	    .closed    = StopTyping,
	});
	// Nothing needs Apply.
	Group = std::make_unique<ui::PanelGroup>(std::move(views), ui::PanelChanges { .has = [](bool) { return false; }, .apply = [] {}, .discard = [](bool) {}, .ask = [](bool) {} }, app::Dirty);
	const bool listening = Shoulders.Listen(context, app::Input, [](int direction) {
		// Not from the excludes, where the player types.
		Chrome* chrome = OpenChrome();
		if (chrome == nullptr || Group->IsOpen(ExcludesIndex)) return false;
		const auto tab = chrome->NextTab(direction);
		if (!tab) return false;
		ShowTab(*tab);
		Group->Update();
		return true;
	});
	if (!listening) context->LogInfo("This D2RLoader cannot switch tabs with a controller.");
	return Group->Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = nullptr, .inGame = app::IsInGame });
}

auto UpdateLayouts() -> bool { return Group && Group->UpdateLayouts(); }

auto Toggle() -> bool { return Group && app::IsInGame() && Group->Toggle(); }
auto Reveal() -> bool { return Group && app::IsInGame() && Group->Reveal(); }

auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (!Group || event->target == nullptr || event->command == nullptr || std::strcmp(event->target, app::PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	Chrome* chrome = OpenChrome();
	if (const auto tab = chrome != nullptr ? chrome->PickTab(command) : std::nullopt) {
		ShowTab(*tab);
	} else if (!Group->OnCommand(command)) {
		// The monsters and the rewards have a scrollbar.
		if (Group->IsOpen(ExcludesIndex)) {
			if (command == "SaveExcludes") SaveExcludes(context);
			else if (command == "Back") Group->Show(SettingsIndex);
		} else if (Group->IsOpen(SettingsIndex)) SettingsCommand(command);
		else if (Rewards && Group->IsOpen(1)) (void)RewardCommand(context, command);
		else (void)MonsterCommand(command);
	}
	Group->Update();
	return UiMessageAction::Consume;
}

// The mouse wheel moves the list while the mouse is on the panel, and the game does not get it. An open dropdown list
// keeps the wheel.
auto __cdecl OnWheel(const D2RL::PluginContext* context, D2RL::Input::InputEvent* event, void*) noexcept -> D2RL::Input::InputEventResult {
	using D2RL::Input::InputEventResult;
	Chrome* chrome = OpenView();
	if (chrome == nullptr || event->kind != D2RL::Input::InputEventKind::Wheel || Monsters->type.IsOpen(Gui)) return InputEventResult::Native;

	const D2RL::Widgets::Point pixel { static_cast<float>(event->pointerX), static_cast<float>(event->pointerY) };
	D2RL::Widgets::Point       point {};
	D2RL::Widgets::ScreenRect  box {};
	ui::WidgetHandle           panel = ui::NoItem;
	const char*                name  = Group->IsOpen(0)              ? "shimizoki-kill-counter/Monsters"
	                                 : Group->IsOpen(ExcludesIndex) ? "shimizoki-kill-counter/Excludes"
	                                                                : "shimizoki-kill-counter/Rewards";
	if (Gui.widgets->findPanel(context, name, &panel) != ui::Ok || Gui.widgets->getWidgetScreenRect(context, Gui.Find(panel, "Frame"), &box) != ui::Ok
	    || Gui.widgets->overlayToUiPoint(context, &pixel, &point) != ui::Ok) {
		return InputEventResult::Native;
	}
	if (point.x < box.x || point.x >= box.x + box.width || point.y < box.y || point.y >= box.y + box.height) return InputEventResult::Native;

	// Three monsters or one reward for each notch. Up is positive.
	if (chrome->scroll.Scroll(-event->wheelSteps * (chrome == &Monsters->chrome ? 3 : 1))) Group->Update();
	return InputEventResult::Consume;
}

}
