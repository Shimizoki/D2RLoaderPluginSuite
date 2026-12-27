#include "panel.hpp"

#include "prefs.hpp"
#include "rewards.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/window.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>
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

constexpr ui::Box               Frame { -750, -830, 1'500, 1'500 };
constexpr const ui::FrameStyle& Style = ui::frames::ModalXlOneSlot;
constexpr int                   Left  = Frame.x + 110;
constexpr int                   Width = Frame.width - 220;
constexpr int                   Right = Left + Width;

// The tabs stand on the box that has the content of the view.
constexpr ui::Box Content { Frame.x + 70, Frame.y + 224, Frame.width - 140, 1'208 };
constexpr float   TabScale = 1.4F;
constexpr int     TabY     = Content.y - ui::Scaled(ui::TabStrip::Height, TabScale);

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

constexpr int SettingRows = 5;
constexpr int SettingY    = Frame.y + 260;
constexpr int SettingRow  = 112;
constexpr int SectionY    = SettingY + SettingRows * SettingRow + 30; // the heading of the dynamic rewards
constexpr int ListWidth   = 440; // of the dropdowns of the settings

constexpr ui::TextStyle Heading { "$FontColorGoldYellow", "$MediumFontSize", "left" };
constexpr ui::TextStyle Number { "$FontColorLightGold", "$MediumFontSize", "right" };
constexpr ui::TextStyle Small { "$FontColorWhite", "$SmallFontSize", "left" };
constexpr ui::TextStyle Centered { "$FontColorWhite", "$SmallFontSize", "center" };

// A dark box with a thin edge. The marker of the active tab is on its top edge.
void ContentBox(ui::PanelLayout& layout) {
	const auto box = [&](const std::string& name, const ui::Box& at, const char* color) { layout.Add(ui::Element("RectangleWidget", name, ui::Fields(at).Raw("color", color))); };
	constexpr const char* Edge = "[0.36,0.30,0.19,0.9]";
	box("ContentBack", Content, "[0.02,0.02,0.02,0.6]");
	box("ContentTop", { Content.x, Content.y, Content.width, 3 }, Edge);
	box("ContentBottom", { Content.x, Content.y + Content.height - 3, Content.width, 3 }, Edge);
	box("ContentLeft", { Content.x, Content.y, 3, Content.height }, Edge);
	box("ContentRight", { Content.x + Content.width - 3, Content.y, 3, Content.height }, Edge);
}

bool      HasRewards = true;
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

auto TabList() -> std::vector<ui::Tab> {
	std::vector<ui::Tab> tabs { { "TabMonsters", "Monsters" } };
	if (HasRewards) tabs.push_back({ "TabRewards", "Rewards" });
	tabs.push_back({ "TabSettings", "Settings" });
	return tabs;
}

// The same window and controls for all views. The widgets belong to one view each.
struct Chrome {
	Chrome(uint32_t seed, int scrollY, int scrollHeight)
	    : window("Frame", Frame, Style, seed), close("Close", ui::SlotButton(Frame, Style, Frame.width - Style.mount.x)),
	      tabs(TabList(), { -static_cast<int>(TabList().size()) * ui::Scaled(ui::TabStrip::Width, TabScale) / 2, TabY, TabScale }), scroll("Scroll", ScrollX, scrollY, scrollHeight) {}

	// The window, the title and the tabs. The controls of the view go on top.
	void Json(ui::PanelLayout& layout, size_t tab) const {
		layout.Add(window.Json());
		layout.Add(ui::TextBox("Heading", { Frame.x + 150, Frame.y + 33, Frame.width - 300, 64 }, "Monster Kill Counter", ui::TitleStyle));
		layout.Add(close.Json());
		ContentBox(layout);
		layout.Add(tabs.Json(tab));
	}

	void Bind(ui::WidgetHandle panel, bool scrolls = true) {
		window.Bind(Gui, panel);
		close.Bind(Gui, panel);
		tabs.Bind(Gui, panel);
		if (scrolls) scroll.Bind(Gui, panel);
		mouse.Reset();
	}

	// True if the player dragged the handle of the scrollbar.
	auto Drag() -> bool {
		mouse.Update();
		return scroll.Drag(Gui, mouse);
	}

	ui::WindowImage window;
	ui::CloseButton close;
	ui::TabStrip    tabs;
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
	    : place("ZonePlace" + std::to_string(act), { ZoneX, FilterY, ZoneWidth, ui::Dropdown::Height }), list("Zone" + std::to_string(act), 0, 0, { "All zones" }, ZoneWidth) {}
	ui::Placeable            place;
	ui::Dropdown             list;
	std::vector<std::string> zones; // without "All zones"
};

struct MonsterView {
	Chrome                   chrome { 3, MonsterRowY, MonsterRows * MonsterRow };
	ui::Dropdown             type { "Type", Left, FilterY, { "All types", "Normal", "Super Unique", "Boss" }, TypeWidth };
	ui::Dropdown             act { "Act", Left + TypeWidth + Gap, FilterY, { "All acts", "Act I", "Act II", "Act III", "Act IV", "Act V" }, ActWidth };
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
	      claim("Claim" + number, "Claim", { 0, 0, 0.6F }, ui::SmallButton) {}
	std::string   number;
	int           y;
	ui::Label     name, items, progress;
	ui::Placeable place;
	ui::Placeable card;
	ui::Button    claim;
	uint64_t      reward = 0;
};

struct RewardView {
	Chrome                  chrome { 4, RewardRowY, RewardRows * RewardRow };
	ui::Dropdown            filter { "Filter", -240, Frame.y + 260, { "All rewards", "Incomplete", "Complete" }, 480 };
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
		std::vector<std::string> items { "All zones" };
		items.insert(items.end(), zone.zones.begin(), zone.zones.end());
		zone.list.SetItems(std::move(items));
	}

	ui::PanelLayout layout("shimizoki-kill-counter/Monsters", "Close", Frame);
	v.chrome.Json(layout, 0);

	const auto pair = [&](const char* name, const char* value, int x, int y) {
		layout.Add(ui::TextBox(name, { x, y, 420, 40 }, "", Heading));
		layout.Add(ui::TextBox(value, { x + 400, y, 200, 40 }, "", Number));
	};
	layout.Add(ui::TextBox("AllKills", { Left, Frame.y + 248, 420, 40 }, "All difficulties: kills", Heading));
	layout.Add(ui::TextBox("TotalAll", { Left + 400, Frame.y + 248, 200, 40 }, "", Number));
	layout.Add(ui::TextBox("AllDeaths", { Left, Frame.y + 292, 420, 40 }, "All difficulties: deaths", Heading));
	layout.Add(ui::TextBox("DeathsAll", { Left + 400, Frame.y + 292, 200, 40 }, "", Number));
	pair("TotalName", "Total", Right - 600, Frame.y + 248);
	pair("DeathsName", "Deaths", Right - 600, Frame.y + 292);

	layout.Add(ui::TextBox("SearchLabel", { Left, Frame.y + 345, 160, 50 }, "Search", Heading));
	layout.Add(ui::Element("RectangleWidget", "SearchBack", ui::Fields(ui::Box { Left + 170, Frame.y + 345, Width - 170, 50 }).Raw("color", "[0.03,0.03,0.03,0.85]")));
	layout.Add(ui::Element("InputTextBoxWidget", "Search",
	    ui::Fields(ui::Box { Left + 185, Frame.y + 345, Width - 200, 50 })
	        .Int("maxStringLength", 80)
	        .Bool("canInsertNewlines", false)
	        .Text("backgroundColor", "$FontColorTransparent")
	        .Text("fontType", "12ptF")
	        .Raw("fontStyle", R"({"fontFace":"BlizzardGlobal","fontColor":"$FontColorWhite","pointSize":"$SmallFontSize"})")
	        .Raw("hint", R"({"text":"Name. Or act:2; zone:cold plains; id:zombie","style":"$StyleModalDialogDescription"})")));

	layout.Add(ui::TextBox("ColumnName", { Left, ColumnY, 180, ui::SortArrows::Height }, "Monster", Heading));
	layout.Add(ui::TextBox("ColumnKills", { ListRight - 400, ColumnY, 400 - ui::SortArrows::Width - 8, ui::SortArrows::Height }, "Kills", { "$FontColorGoldYellow", "$MediumFontSize", "right" }));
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
	const auto found = std::find(current.zones.begin(), current.zones.end(), v.view.zone);
	if (found == current.zones.end()) v.view.zone.clear();
	(void)current.list.Select(Gui, found == current.zones.end() ? 0 : static_cast<int>(found - current.zones.begin()) + 1);
}

void RefreshMonsters() {
	auto& v = *Monsters;
	std::vector<kc::Row> rows;
	std::string          totalAll, total, deathsAll, deaths, difficultyName, problem;
	{
		const std::scoped_lock guard(Lock);
		rows       = kc::BuildRows(Now.catalog, Now.progress, Now.difficulty, v.view);
		totalAll   = std::to_string(Now.progress.Sum(kc::AllDifficulties, false));
		total      = std::to_string(Now.progress.Sum(Now.difficulty, false));
		deathsAll  = std::to_string(Now.progress.Sum(kc::AllDifficulties, true));
		deaths     = std::to_string(Now.progress.Sum(Now.difficulty, true));
		difficultyName = Now.difficulty == 2 ? "Hell" : Now.difficulty == 1 ? "Nightmare" : "Normal";
		if (Now.catalog.monsters.empty()) problem = "No monster data yet. See the log if this does not change.";
	}
	v.totalAll.Set(Gui, totalAll);
	v.total.Set(Gui, total);
	v.deathsAll.Set(Gui, deathsAll);
	v.deaths.Set(Gui, deaths);
	v.totalName.Set(Gui, difficultyName + ": kills");
	v.deathsName.Set(Gui, difficultyName + ": deaths");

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
		line.name.Set(Gui, shown ? rows[at].name : i == 0 ? (problem.empty() ? "No monsters match." : problem) : "");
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
		v.view.zone       = index >= 0 && index < static_cast<int>(current.zones.size()) ? current.zones[static_cast<size_t>(index)] : std::string {};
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
	v.chrome.Json(layout, 1);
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

// The caller holds Lock.
auto Describe(const kc::Reward& reward) -> std::string {
	std::string text;
	for (const auto& output : reward.outputs) {
		if (output.item.empty()) continue;
		const auto  request = kc::ParseOutput(output.item);
		std::string one     = output.item;
		if (request && !request->treasureClass.empty()) {
			one = "Drops of " + request->treasureClass;
		} else if (request) {
			const auto name = Now.itemNames.find(request->code);
			one             = request->code == "gld" ? "Gold" : name != Now.itemNames.end() ? name->second : request->code;
			constexpr const char* Qualities[] { "", "Low quality", "", "Superior", "Magic", "Set", "Rare", "Unique", "Crafted" };
			if (request->quality != 2) one = std::string(Qualities[std::clamp(request->quality, 0, 8)]) + " " + one;
			if (request->ethereal) one = "Ethereal " + one;
			if (request->sockets > 0) one += " (" + std::to_string(request->sockets) + " sockets)";
			if (request->amount > 0) one = std::to_string(request->amount) + " " + one;
			if (request->copies > 1) one = std::to_string(request->copies) + " x " + one;
		}
		text += (text.empty() ? "" : ", ") + one;
	}
	return text;
}

auto DifficultyName(int difficulty) -> const char* { return difficulty == 2 ? "Hell" : difficulty == 1 ? "Nightmare" : "Normal"; }

struct Shown {
	uint64_t    reward = 0;
	std::string name, items, progress;
	bool        ready = false;
};

void RefreshRewards() {
	auto& v = *Rewards;
	std::vector<Shown> rows;
	std::string        status;
	{
		const std::scoped_lock guard(Lock);
		status = Now.message;
		const auto add = [&](const kc::Reward& reward, bool dynamic) {
			const bool here = reward.difficulty == kc::AllDifficulties || reward.difficulty == Now.difficulty;
			if (!here && !Prefs.otherClaimable) return;
			const auto* monster = dynamic ? Now.catalog.Find(reward.monsters.front()) : reward.target == kc::Target::Monster ? Now.catalog.Resolve(reward.id) : nullptr;
			const auto  state   = kc::StateOf(Now.progress, reward, monster ? std::optional(monster->key) : std::nullopt);
			if (!here && !state.ready) return; // of another difficulty, only what can be claimed
			if (dynamic && (monster == nullptr || !Prefs.dynamic[static_cast<size_t>(monster->kind)])) return;
			// There is a dynamic reward for every monster, so only those with a kill are listed.
			if (dynamic && state.have == 0 && kc::Claims(Now.progress, reward) == 0) return;
			const bool  done    = state.claimed || state.ready;
			if ((v.show == 1 && done) || (v.show == 2 && !done)) return;

			Shown row;
			row.reward = reward.hash;
			row.name   = reward.target == kc::Target::TotalKills ? "Total kills" : reward.target == kc::Target::Deaths ? "Player deaths" : monster ? monster->name : reward.id;
			if (reward.difficulty == kc::AllDifficulties) row.name += " (all difficulties)";
			else if (!here) row.name += std::string(" (") + DifficultyName(reward.difficulty) + ")";
			row.items    = dynamic ? "Treasure drop" : Describe(reward);
			row.progress = state.claimed ? "Claimed" : std::to_string(state.have) + " / " + std::to_string(reward.required);
			if (reward.repeatable) {
				const auto claims = kc::Claims(Now.progress, reward);
				row.items += "  -  repeatable" + (claims ? ", claimed " + std::to_string(claims) + " times" : std::string {});
			}
			row.ready = state.ready;
			rows.push_back(std::move(row));
		};
		for (const auto& reward : Now.Rewards().rewards) add(reward, false);
		if (std::find(Prefs.dynamic.begin(), Prefs.dynamic.end(), true) != Prefs.dynamic.end()) {
			for (const auto& reward : Now.dynamic) add(reward, true);
		}
		kc::SortRewards(rows, Prefs.rewardSort, Prefs.claimableFirst);
		if (status.empty() && Now.Rewards().rewards.empty()) status = "There are no rewards. See the log.";
	}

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
	const char* text;
};
constexpr DynamicRow DynamicRows[] { { kc::Kind::Boss, "DynamicBoss", "Bosses (10)" }, { kc::Kind::SuperUnique, "DynamicSuperUnique", "Super Uniques (20)" }, { kc::Kind::Normal, "DynamicNormal", "Regular (100)" } };

constexpr auto DynamicRowY(int row) -> int { return SectionY + 70 + row * SettingRow; }
auto DynamicBox(int row) -> ui::Checkbox { return { DynamicRows[row].command, Right - 24 - ui::Checkbox::Size, DynamicRowY(row) + (SettingRow - 12 - ui::Checkbox::Size) / 2 }; }

struct SettingsView {
	Chrome       chrome { 5, SettingY, SettingRows * SettingRow };
	ui::Dropdown open { "OpenStyle", Right - 24 - ListWidth, RowY(0), { "Default", "Keep State", "Current Location" }, ListWidth };
	ui::Checkbox others { "Others", Right - 24 - ui::Checkbox::Size, RowY(1) - 7 };
	ui::Dropdown killSort { "KillSort", Right - 24 - ListWidth, RowY(2), { "Default", "Keep State", "Name Asc", "Name Dsc", "Count Asc", "Count Dsc" }, ListWidth };
	ui::Dropdown rewardSort { "RewardSort", Right - 24 - ListWidth, RowY(3), { "Default", "Name Asc", "Name Dsc" }, ListWidth };
	ui::Checkbox first { "ClaimFirst", Right - 24 - ui::Checkbox::Size, RowY(4) - 7 };
	std::array<ui::Checkbox, 3> dynamic { DynamicBox(0), DynamicBox(1), DynamicBox(2) }; // in the order of DynamicRows

	// The top of the dropdown of a row.
	static constexpr auto RowY(int row) -> int { return SettingY + row * SettingRow + (SettingRow - 12 - ui::Dropdown::Height) / 2; }
};

std::unique_ptr<SettingsView> Settings;

auto SettingsIndex() -> size_t { return HasRewards ? 2 : 1; }

auto SettingsLayout() -> std::string {
	auto&           v = *Settings;
	ui::PanelLayout layout("shimizoki-kill-counter/Settings", "Close", Frame);
	v.chrome.Json(layout, SettingsIndex());
	constexpr const char* Names[SettingRows] { "Open Style", "Show Claimable Rewards from other difficulties", "Kill Count Sort Order", "Rewards Sort Order", "Claimables at top" };
	for (int i = 0; i < SettingRows; ++i) {
		const int  y    = SettingY + i * SettingRow;
		const auto name = "Setting" + std::to_string(i);
		layout.Add(ui::Container(name + "Card", { Left, y, Width, SettingRow - 12 }, Card(Width, SettingRow - 12)));
		layout.Add(ui::TextBox(name, { Left + 28, y, Width - ListWidth - 80, SettingRow - 12 }, Names[i]));
	}
	layout.Add(ui::TextBox("DynamicHeading", { Left, SectionY, Width, 60 }, "Dynamic Repeatable Rewards", Heading));
	for (int i = 0; i < 3; ++i) {
		const auto name = "DynamicText" + std::to_string(i);
		layout.Add(ui::Container(name + "Card", { Left, DynamicRowY(i), Width, SettingRow - 12 }, Card(Width, SettingRow - 12)));
		layout.Add(ui::TextBox(name, { Left + 28, DynamicRowY(i), Width - 160, SettingRow - 12 }, DynamicRows[i].text));
		layout.Add(v.dynamic[static_cast<size_t>(i)].Json());
	}
	layout.Add(v.others.Json());
	layout.Add(v.first.Json());
	// The lists open downwards, so the upper dropdown is the last.
	layout.Add(v.rewardSort.Json());
	layout.Add(v.killSort.Json());
	layout.Add(v.open.Json());
	return layout.Json();
}

void RefreshSettings() {
	Settings->others.Set(Gui, Prefs.otherClaimable);
	Settings->first.Set(Gui, Prefs.claimableFirst);
	for (size_t i = 0; i < 3; ++i) Settings->dynamic[i].Set(Gui, Prefs.dynamic[static_cast<size_t>(DynamicRows[i].kind)]);
}

void BindSettings(ui::WidgetHandle panel) {
	auto& v = *Settings;
	ReadPrefs();
	v.chrome.Bind(panel, false);
	v.open.Bind(Gui, panel);
	v.killSort.Bind(Gui, panel);
	v.rewardSort.Bind(Gui, panel);
	v.others.Bind(Gui, panel);
	v.first.Bind(Gui, panel);
	for (auto& box : v.dynamic) box.Bind(Gui, panel);
	(void)v.open.Select(Gui, static_cast<int>(Prefs.open));
	(void)v.killSort.Select(Gui, static_cast<int>(Prefs.killSort));
	(void)v.rewardSort.Select(Gui, static_cast<int>(Prefs.rewardSort));
	RefreshSettings();
}

void SettingsCommand(std::string_view command) {
	auto&      v        = *Settings;
	const auto selected = [](const ui::Dropdown& list, auto value) { return static_cast<decltype(value)>(list.Selected(Gui).value_or(static_cast<int>(value))); };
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

// Keeps the view for the next time.
void KeepView() {
	Prefs.last = Monsters->view;
	WritePrefs();
}

// The list that is on the screen, or null.
auto OpenView() -> Chrome* {
	if (!Group) return nullptr;
	if (Group->IsOpen(0)) return &Monsters->chrome;
	return Rewards && Group->IsOpen(1) ? &Rewards->chrome : nullptr;
}

}

auto Register(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, bool withRewards) -> bool {
	HasRewards = withRewards;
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
	if (withRewards) {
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
	// Nothing needs Apply.
	Group = std::make_unique<ui::PanelGroup>(std::move(views), ui::PanelChanges { .has = [](bool) { return false; }, .apply = [] {}, .discard = [](bool) {}, .ask = [](bool) {} }, app::Dirty);
	return Group->Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = nullptr, .inGame = app::IsInGame });
}

auto UpdateLayouts() -> bool { return Group && Group->UpdateLayouts(); }

auto Toggle() -> bool { return Group && app::IsInGame() && Group->Toggle(); }

auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (!Group || event->target == nullptr || event->command == nullptr || std::strcmp(event->target, app::PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	// A click on the tab of the open view does nothing.
	if (command == "TabMonsters" || command == "TabRewards" || command == "TabSettings") {
		const size_t view = command == "TabMonsters" ? 0 : command == "TabRewards" ? 1 : SettingsIndex();
		if ((command != "TabRewards" || Rewards) && !Group->IsOpen(view)) Group->Show(view);
	} else if (!Group->OnCommand(command)) {
		// The monsters and the rewards have a scrollbar.
		if (Group->IsOpen(SettingsIndex())) SettingsCommand(command);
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
	const char*                name  = Group->IsOpen(0) ? "shimizoki-kill-counter/Monsters" : "shimizoki-kill-counter/Rewards";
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
