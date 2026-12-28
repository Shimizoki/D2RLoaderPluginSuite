#include "allowed_zones_panel.hpp"

#include "rotation.hpp"
#include "zones.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/window.hpp>

#include <cstdlib>
#include <iterator>
#include <vector>

namespace allowed_zones_panel {

namespace {

using app::Gui;

// The titled modal, with the back and close buttons in its top corner slots. The tabs and the marker of the active zone
// are from the waypoint panel. The rows of that panel are too high for the ten zones of Act I, so these rows are lower.
constexpr ui::Box Frame { -581, -830, 1'162, 1'420 };
constexpr const ui::FrameStyle& Style = ui::frames::ModalXlTwoSlots;
constexpr int     Inner     = Frame.x + 175; // the content starts here
constexpr int     InnerEnd  = Frame.x + 990;
constexpr int     HeaderY   = Frame.y + 231;
constexpr int     RowsY     = Frame.y + 311;
constexpr int     RowHeight = 78;
constexpr int     RowCount  = 10; // no act of the stock game has more zones. In a mod, the rest is only in the main panel

struct Row {
	explicit Row(int index)
	    : y(RowsY + index * RowHeight), number(std::to_string(index)), place("RowPlace" + number, { Inner, y, ui::Checkbox::Size, ui::Checkbox::Size }), box("Row" + number, 0, 0), name("Name" + number), level("Level" + number) {}

	int              y;
	std::string      number;
	ui::Placeable    place;
	ui::Checkbox     box;
	ui::Label        name;
	ui::Label        level;
	ui::WidgetHandle icon = ui::NoItem; // marks the active terror zone
};

auto MakeRows() -> std::vector<Row> {
	std::vector<Row> rows;
	for (int i = 0; i < RowCount; ++i) rows.emplace_back(i);
	return rows;
}

ui::WindowImage                 Window { "Frame", Frame, Style, 2 };
// Cut out of Waypoints_Base, where the tabs are 12 units in from its left and 15 down from its top.
ui::ArtPiece                    Pane { "Pane", { Frame.x + 136, Frame.y + 135, 890, 1'210 }, "data/hd/global/ui/panel/waypoints/waypoints_base.sprite", 136, 186 };
ui::CloseButton                 Close { "Close", ui::SlotButton(Frame, Style, Frame.width - Style.mount.x) };
ui::SquareButton                Back { "Back", ui::SlotButton(Frame, Style, Style.mount.x), ui::BackIcon };
ui::Checkbox                    AllAct { "AllAct", Inner, HeaderY };
ui::Button                      AllowAll { "AllowAll", app::Text.Ref("AllowAll"), { Frame.x + (Frame.width - 275) / 2, Frame.y + 1'200, 0.75F }, ui::SmallButton };
ui::Label                       AllText { "AllText" };
ui::Label                       Status { "ListStatus" };
ui::Label                       Count { "ListCount" };
std::vector<Row>                Rows = MakeRows();
ui::ActTabs                     Tabs { { Frame.x + 148, Frame.y + 150 } };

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

// The zone in a row of the shown act, or -1.
auto RowZone(int row) -> int {
	const auto zones = tz::ZonesInAct(ShownAct);
	if (row < 0 || row >= static_cast<int>(zones.size())) return -1;
	return *std::next(zones.begin(), row);
}

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) {
	(void)Window.Load(context, resources, app::PluginId);
	Pane.Load(context, resources, app::PluginId);
	Tabs.Load(context, resources, app::PluginId);
}

auto BuildLayout() -> std::string {
	constexpr int NameX  = Inner + 85;
	constexpr int LevelX = InnerEnd - 200;
	constexpr int IconX  = LevelX - 95;

	ui::PanelLayout layout(Name, "Back", Frame);
	layout.Add(Window.Json());
	layout.Add(Pane.Json());
	layout.Add(ui::TextBox("Heading", { Frame.x + 91, Frame.y + 30, 972, 71 }, app::Text.Ref("ListTitle"), ui::TitleStyle));
	layout.Add(Close.Json());
	layout.Add(Back.Json());

	layout.Add(Tabs.Json());

	layout.Add(AllAct.Json());
	layout.Add(ui::TextBox("AllText", { NameX, HeaderY, 380, 66 }, "", { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" }));
	layout.Add(ui::TextBox("LevelHeading", { InnerEnd - 340, HeaderY, 340, 66 }, app::Text.Ref("ExpectedLevel"), { "$FontColorGoldYellow", "$MediumFontSize", "right" }));
	for (const auto& row : Rows) {
		layout.Add(row.place.Json({ row.box.Json() }));
		layout.Add(ui::TextBox("Name" + row.number, { NameX, row.y, 430, 66 }, ""));
		layout.Add(ui::Image("Icon" + row.number, { IconX, row.y - 2 }, R"(PANEL\Waypoints\terror_zone_icon)", 1, false));
		layout.Add(ui::TextBox("Level" + row.number, { LevelX, row.y, 200, 66 }, "", { "$FontColorLightGold", "$MediumFontSize", "right" }));
	}

	constexpr ui::TextStyle Small { "$FontColorWhite", "$SmallFontSize", "center" };
	layout.Add(ui::TextBox("ListStatus", { Frame.x + 111, Frame.y + 1'101, Frame.width - 222, 44 }, "", Small));
	layout.Add(ui::TextBox("ListCount", { Inner, Frame.y + 1'149, InnerEnd - Inner, 44 }, "", Small));
	layout.Add(AllowAll.Json());
	return layout.Json();
}

void Bind(const D2RL::PluginContext* context, ui::WidgetHandle panel) {
	Window.Bind(Gui, panel);
	Pane.Bind(Gui, panel);
	Close.Bind(Gui, panel);
	Back.Bind(Gui, panel);
	AllAct.Bind(Gui, panel);
	AllowAll.Bind(Gui, panel);
	for (auto* label : { &AllText, &Status, &Count }) label->Bind(Gui, panel);
	for (auto& row : Rows) {
		row.place.Bind(Gui, panel);
		row.box.Bind(Gui, panel);
		row.name.Bind(Gui, panel);
		row.level.Bind(Gui, panel);
		row.icon = Gui.Find(panel, "Icon" + row.number);
	}
	Tabs.Bind(Gui, panel);

	// Start with the act of the active zone.
	if (const int active = rotation::Read().active; active >= 0) ShownAct = tz::Zones()[static_cast<size_t>(active)].act;
	Refresh(context);
}

void Refresh(const D2RL::PluginContext* context) {
	const auto now = rotation::Read();
	Status.Set(Gui, now.listStatus.empty() ? app::Text.Get("OffReplaced") : now.listStatus);
	Count.Set(Gui, app::Text.Get("ZonesOn", { std::to_string(tz::Zones().size() - now.settings.disabled.size()), std::to_string(tz::Zones().size()) }));

	Tabs.Set(Gui, ShownAct);

	const auto character = ReadCharacter(context);
	bool       whole     = true;
	for (int i = 0; i < RowCount; ++i) {
		auto&      row  = Rows[static_cast<size_t>(i)];
		const int  zone = RowZone(i);
		const bool on   = !now.settings.disabled.contains(zone);
		row.place.Show(Gui, zone >= 0);
		(void)Gui.widgets->setWidgetVisible(context, row.icon, zone >= 0 && zone == now.active);
		row.name.Set(Gui, zone >= 0 ? rotation::ZoneName(zone) : "");
		std::string level;
		if (zone >= 0) {
			row.box.Set(Gui, on);
			whole = whole && on;
			const int  cap   = zone == now.wanted ? now.cap : 0;
			const auto range = tz::ExpectedLevel(zone, character.difficulty, character.level, cap, character.warlock);
			level            = range.low == 0 ? "-" : std::to_string(range.low);
			if (range.high != range.low) level += " - " + std::to_string(range.high);
		}
		row.level.Set(Gui, level);
	}
	AllAct.Set(Gui, whole);
	constexpr const char* ActNumbers[] { "", "I", "II", "III", "IV", "V" };
	AllText.Set(Gui, app::Text.Get("AllOfAct", { ActNumbers[ShownAct] }));
}

auto OnCommand(const D2RL::PluginContext* context, std::string_view command) -> bool {
	tz::ZoneSet zones;
	bool        flip = true;
	if (command == "AllowAll") {
		for (size_t i = 0; i < tz::Zones().size(); ++i) zones.insert(static_cast<int>(i));
		flip = false;
	} else if (command == "AllAct") {
		zones = tz::ZonesInAct(ShownAct);
	} else if (Tabs.OnCommand(Gui, command, ShownAct)) {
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
