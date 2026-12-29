#include "allowed_zones_panel.hpp"

#include "rotation.hpp"
#include "zones.hpp"

#include <d2rl_ui/d2rl_ui.hpp>

#include <cstdlib>
#include <iterator>
#include <vector>

namespace allowed_zones_panel {

namespace {

using app::Gui;

// The titled modal, with the back and close buttons in its top corner slots. The tabs and the marker of the active zone
// are from the waypoint panel. The rows of that panel are too high for the ten zones of Act I, so these rows are lower.
constexpr auto    WindowSpec = ui::shell::Side(1'420);
constexpr auto    Places     = ui::shell::PlacesOf(WindowSpec, true);
constexpr ui::Box Frame      = Places.frame;
constexpr int     Inner      = Places.body.x; // the content starts here
constexpr int     InnerEnd   = Places.body.x + Places.body.width;
constexpr int     HeaderY    = Places.body.y;
constexpr int     RowsY      = HeaderY + 80;
constexpr int     RowHeight = 78;
constexpr int     RowCount  = 10; // on the screen. No act of the stock game has more zones, but a mod can
constexpr int     ListWidth = InnerEnd - Inner; // the rows and their scrollbar
constexpr int     RowWidth  = ListWidth - ui::List::Gutter - ui::scroll::Width;
constexpr ui::Box ListBox { Inner, RowsY, ListWidth, RowCount * RowHeight - 6 };

// What a row of the list shows. The rows are a window on the zones of the act.
struct Row {
	explicit Row(int index) : number(std::to_string(index)), box("Row" + number, 0, 0), name("Name" + number), level("Level" + number) {}

	std::string      number;
	ui::Checkbox     box;
	ui::Label        name;
	ui::Label        level;
	ui::WidgetHandle icon = ui::NoItem; // marks the active terror zone
};

ui::List        Zones { "Zones", ListBox, { .rowHeight = RowHeight - 6, .gap = 6 } };
ui::ScrollInput Scrolling;
ui::Mouse       Mouse;

auto MakeRows() -> std::vector<Row> {
	std::vector<Row> rows;
	for (int i = 0; i < Zones.Slots(); ++i) rows.emplace_back(i);
	return rows;
}

// The act tabs draw the gold border of their page themselves.
ui::PanelShell                  Shell { Name, WindowSpec, { .title = app::Text.Ref("ListTitle"), .tabs = true, .back = true, .border = ui::shell::Border::None, .defaultWidget = "Back", .seed = 2 } };
ui::Checkbox                    AllAct { "AllAct", Inner, HeaderY };
ui::Button                      AllowAll { "AllowAll", app::Text.Ref("AllowAll"), { Frame.x + (Frame.width - 275) / 2, Places.body.y + Places.body.height - ui::Scaled(ui::SmallButton.height, 0.75F), 0.75F }, ui::SmallButton };
ui::Label                       AllText { "AllText" };
ui::Label                       Status { "ListStatus" };
ui::Label                       Count { "ListCount" };
std::vector<Row>                Rows = MakeRows();
ui::ActTabs                     Tabs { { Shell.TabRow().x, Shell.TabRow().y } };

int ShownAct = 1;

struct Character {
	int  difficulty = -1;
	int  level      = 0;
	bool warlock    = false; // a game of Reign of the Warlock
};

// The difficulty and the character level of the current game, or the defaults if they are not known.
auto ReadCharacter(const D2RL::PluginContext* context) -> Character {
	Character result;
	if (app::Units == nullptr || !app::IsInGame()) return result;
	constexpr auto Found = D2RL::Units::Result::Success;
	D2RL::Units::SessionInfo session { .structSize = sizeof(D2RL::Units::SessionInfo) };
	D2RL::Units::PlayerInfo  player { .structSize = sizeof(D2RL::Units::PlayerInfo) };
	D2RL::UnitHandle         unit = 0;
	if (app::Units->getSessionInfo(context, &session) != Found || static_cast<uint32_t>(session.role) == 0) return result;
	if (app::Units->getLocalPlayer(context, &unit) != Found || app::Units->getPlayerInfo(context, unit, &player) != Found) return result;
	result.difficulty = static_cast<int>(session.difficulty);
	result.level      = static_cast<int>(player.level);
	result.warlock    = session.bank == D2RL::DataTables::Bank::Rotw;
	return result;
}

// A zone of the shown act, or -1.
auto ActZone(int item) -> int {
	const auto zones = tz::ZonesInAct(ShownAct);
	if (item < 0 || item >= static_cast<int>(zones.size())) return -1;
	return *std::next(zones.begin(), item);
}

// The zone that a slot of the list shows, or -1.
auto RowZone(int slot) -> int {
	const auto item = Zones.ItemOf(slot);
	return item ? ActZone(*item) : -1;
}

void FillRow(const D2RL::PluginContext* context, int slot, int item) {
	const int zone = ActZone(item);
	if (zone < 0) return;
	const auto now       = rotation::Read();
	const auto character = ReadCharacter(context);
	Row&       row       = Rows[static_cast<size_t>(slot)];
	(void)Gui.widgets->setWidgetVisible(context, row.icon, zone == now.active);
	row.name.Set(Gui, rotation::ZoneName(zone));
	row.box.Set(Gui, !now.settings.disabled.contains(zone));
	const int   cap   = zone == now.wanted ? now.cap : 0;
	const auto  range = tz::ExpectedLevel(zone, character.difficulty, character.level, cap, character.warlock);
	std::string level = range.low == 0 ? "-" : std::to_string(range.low);
	if (range.high != range.low) level += " - " + std::to_string(range.high);
	row.level.Set(Gui, level);
}

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input) {
	Scrolling.Add(Zones);
	if (!Scrolling.Listen(context, input, Gui.widgets)) context->LogInfo("This D2RLoader cannot scroll the zone list with the mouse wheel.");
	Shell.Load(context, resources, app::PluginId, Scrolling);
	Tabs.Load(context, resources, app::PluginId);
}

auto BuildLayout() -> std::string {
	constexpr int NameX  = 85; // from the left of a row
	constexpr int LevelX = RowWidth - 200;
	constexpr int IconX  = LevelX - 95;

	ui::PanelLayout layout = Shell.Layout();
	layout.Add(Tabs.Json());

	layout.Add(AllAct.Json());
	layout.Add(ui::TextBox("AllText", { Inner + NameX, HeaderY, 380, 66 }, "", { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" }));
	layout.Add(ui::TextBox("LevelHeading", { Inner + RowWidth - 340, HeaderY, 340, 66 }, app::Text.Ref("ExpectedLevel"), { "$FontColorGoldYellow", "$MediumFontSize", "right" }));
	layout.Add(Zones.Json([](int slot, const ui::Box& box) -> std::vector<std::string> {
		const Row& row = Rows[static_cast<size_t>(slot)];
		return { row.box.Json(),
			ui::TextBox("Name" + row.number, { NameX, 0, IconX - NameX, box.height }, "", { "$FontColorWhite", "$MediumFontSize", "left", true }),
			ui::Image("Icon" + row.number, { IconX, -2 }, R"(PANEL\Waypoints\terror_zone_icon)", 1, false),
			ui::TextBox("Level" + row.number, { LevelX, 0, 200, box.height }, "", { "$FontColorLightGold", "$MediumFontSize", "right" }) };
	}));

	constexpr ui::TextStyle Small { "$FontColorWhite", "$SmallFontSize", "center" };
	layout.Add(ui::TextBox("ListStatus", { Frame.x + 111, HeaderY + 903, Frame.width - 222, 44 }, "", Small));
	layout.Add(ui::TextBox("ListCount", { Inner, HeaderY + 951, InnerEnd - Inner, 44 }, "", Small));
	layout.Add(AllowAll.Json());
	return layout.Json();
}

void Bind(const D2RL::PluginContext* context, ui::WidgetHandle panel) {
	Shell.Bind(Gui, panel);
	AllAct.Bind(Gui, panel);
	AllowAll.Bind(Gui, panel);
	for (auto* label : { &AllText, &Status, &Count }) label->Bind(Gui, panel);
	for (auto& row : Rows) {
		row.box.Bind(Gui, panel);
		row.name.Bind(Gui, panel);
		row.level.Bind(Gui, panel);
		row.icon = Gui.Find(panel, "Icon" + row.number);
	}
	Tabs.Bind(Gui, panel);
	Zones.SetFill([context](int slot, int item) { FillRow(context, slot, item); });
	Zones.Bind(Gui, panel);
	Zones.ScrollToTop(Gui);
	Mouse.Reset();

	// Start with the act of the active zone.
	if (const int active = rotation::Read().active; active >= 0) ShownAct = tz::Zones()[static_cast<size_t>(active)].act;
	Refresh(context);
}

void Refresh(const D2RL::PluginContext*) {
	const auto now = rotation::Read();
	Status.Set(Gui, now.listStatus.empty() ? app::Text.Get("OffReplaced") : now.listStatus);
	Count.Set(Gui, app::Text.Get("ZonesOn", { std::to_string(tz::Zones().size() - now.settings.disabled.size()), std::to_string(tz::Zones().size()) }));

	Tabs.Set(Gui, ShownAct);

	bool whole = true; // every zone of the act is on, also the ones that are scrolled away
	for (const int zone : tz::ZonesInAct(ShownAct)) whole = whole && !now.settings.disabled.contains(zone);
	Zones.SetCount(Gui, static_cast<int>(tz::ZonesInAct(ShownAct).size()));
	AllAct.Set(Gui, whole);
	constexpr const char* ActNumbers[] { "", "I", "II", "III", "IV", "V" };
	AllText.Set(Gui, app::Text.Get("AllOfAct", { ActNumbers[ShownAct] }));
}

void OnFrame() {
	Mouse.Update();
	Scrolling.Frame();
	(void)Zones.Frame(Gui, Mouse);
}

void OnClosed() {
	Zones.Closed();
	Shell.Closed();
}

auto OnCommand(const D2RL::PluginContext* context, std::string_view command) -> bool {
	if (Zones.OnCommand(Gui, command)) return true;
	tz::ZoneSet zones;
	bool        flip = true;
	if (command == "AllowAll") {
		for (size_t i = 0; i < tz::Zones().size(); ++i) zones.insert(static_cast<int>(i));
		flip = false;
	} else if (command == "AllAct") {
		zones = tz::ZonesInAct(ShownAct);
	} else if (Tabs.OnCommand(Gui, command, ShownAct)) {
		Zones.ScrollToTop(Gui);
		return true;
	} else if (command.starts_with("Row")) {
		const int zone = RowZone(std::atoi(command.data() + 3));
		if (zone < 0) return true;
		zones.insert(zone);
	} else {
		return false;
	}
	if (rotation::Allow(zones, flip)) rotation::Save(context);
	return true;
}

}
