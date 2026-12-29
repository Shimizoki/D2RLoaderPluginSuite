#include "table_view.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace ui    = d2rl_ui;
namespace table = d2rl_ui::table;

namespace table_view {

namespace {

const D2RL::PluginContext* Context = nullptr;

constexpr ui::TextStyle Note { "$FontColorWhite", "$SmallFontSize", "left" };
constexpr ui::TextStyle Value { "$FontColorLightGold", "$MediumFontSize", "right" };

ui::Mouse       Mouse;
ui::ScrollInput Scrolling;
ui::Label       Said { "Said" };       // the last click of the first view
ui::Label       Clicked { "Picked" }; // and of the second view

void Say(const ui::Ui& gui, ui::Label& label, const std::string& text) {
	label.Set(gui, text);
	if (Context != nullptr) Context->LogInfo(("Table: " + text).c_str());
}

auto Describe(const std::optional<table::Sort>& sort) -> std::string {
	return !sort ? "no order" : sort->column + (sort->descending ? ", descending" : ", ascending");
}

// ---- the TZ Tweaks header: a checkbox in place of the first title

constexpr ui::Box ZonesBox { -1090, -440, 822, 80 + 8 * 78 - 6 };
constexpr int     ActZones[] { 10, 8, 9, 4, 8 };
constexpr const char* ActNumbers[] { "I", "II", "III", "IV", "V" };

ui::Checkbox AllAct { "AllAct", ZonesBox.x, ZonesBox.y - 2 };
int          Act = 4;
std::array<std::array<bool, 16>, 5> On {};

auto ZoneColumns() -> std::vector<table::Column> {
	return {
		// Anything can stand here; the table only gives it its box.
		{ .key = "check", .width = 61, .header = [](const ui::Box&) { return std::vector<std::string> { AllAct.Json() }; } },
		{ .key = "name", .title = "All of Act V", .least = 150 },
		{ .key = "icon", .width = 71 },
		{ .key = "level", .title = "Expected level", .width = 200, .align = table::Align::Right },
	};
}

ui::Table Zones { "Zones", ZonesBox, ZoneColumns(), { .headerHeight = 66, .headerGap = 14, .cellPadding = 0, .rows = { .rowHeight = 72, .gap = 6 } } };

struct ZoneRow {
	explicit ZoneRow(int slot) : number(std::to_string(slot)), box("ZoneBox" + number, 0, 0), name("ZoneName" + number), level("ZoneLevel" + number) {}
	std::string      number;
	ui::Checkbox     box;
	ui::Label        name, level;
	ui::WidgetHandle icon = ui::NoItem;
};

template <class Row> auto MakeSlots(const ui::Table& owner) -> std::vector<Row> {
	std::vector<Row> rows;
	for (int i = 0; i < owner.Rows().Slots(); ++i) rows.emplace_back(i);
	return rows;
}

std::vector<ZoneRow> ZoneRows = MakeSlots<ZoneRow>(Zones);

auto ZoneName(int item) -> std::string {
	constexpr const char* Fifth[] { "Bloody Foothills", "Arreat Plateau", "Crystalline Passage", "Glacial Trail", "Ancients' Way" };
	if (Act == 4 && item < static_cast<int>(std::size(Fifth))) return Fifth[item];
	return "Zone " + std::to_string(item + 1) + " of Act " + ActNumbers[Act];
}

void ShowZones(const ui::Ui& gui) {
	Zones.SetTitle(gui, "name", std::string("All of Act ") + ActNumbers[Act]);
	Zones.Rows().SetCount(gui, ActZones[Act]);
	bool all = true;
	for (int i = 0; i < ActZones[Act]; ++i) all = all && On[static_cast<size_t>(Act)][static_cast<size_t>(i)];
	AllAct.Set(gui, all);
}

void FillZone(const ui::Ui& gui, int slot, int item) {
	ZoneRow& row = ZoneRows[static_cast<size_t>(slot)];
	row.name.Set(gui, ZoneName(item));
	row.level.Set(gui, item % 3 == 2 ? "83" : "83 - 85");
	row.box.Set(gui, On[static_cast<size_t>(Act)][static_cast<size_t>(item)]);
	(void)gui.widgets->setWidgetVisible(gui.context, row.icon, item == 1);
}

// ---- the Kill Counter columns: sortable, with a dropdown above the header

constexpr ui::Box MonstersBox { -130, -440, 1000, 70 + 13 * 56 };

struct Monster {
	std::string name;
	int         kills;
};

auto MakeMonsters() -> std::vector<Monster> {
	constexpr const char* Names[] { "Andariel", "Blood Raven", "Corpsefire", "Dark Stalker", "Fallen", "Gargantuan Beast", "Hungry Dead", "Quill Rat", "Rakanishu", "Zombie" };
	std::vector<Monster> monsters;
	for (int i = 0; i < 60; ++i) monsters.push_back({ std::string(Names[(i * 7) % 10]) + " " + std::to_string(i / 10 + 1), (i * 37) % 101 });
	return monsters;
}

const std::vector<Monster> Monsters = MakeMonsters();
std::vector<Monster>       Shown;
std::optional<table::Sort> MonsterSort;
bool                       Empty = false;

auto NameAndKills(const char* kills) -> std::vector<table::Column> {
	return {
		{ .key = "name", .title = "Monster", .least = 200, .sortable = true },
		{ .key = "kills", .title = kills, .width = 300, .align = table::Align::Right, .sortable = true, .firstDescending = true },
	};
}

ui::Table Kills { "Kills", MonstersBox, NameAndKills("Kills"), { .cellPadding = 0, .rows = { .rowHeight = 56, .gap = 0, .wheelRows = 3 } } };

struct KillRow {
	explicit KillRow(int slot) : name("KillName" + std::to_string(slot)), kills("KillCount" + std::to_string(slot)) {}
	ui::Label name, kills;
};

std::vector<KillRow> KillRows = MakeSlots<KillRow>(Kills);

ui::Dropdown Over { "TableOver", -130, -530, { "A dropdown over the header", "Another choice", "A third one", "A fourth one" }, 600 };
ui::Button   Back { "TableBack", "Back", { -1090, 550, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button   Styles { "TableStyles", "Styles", { -790, 550, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button   NextAct { "TableAct", "Act", { -490, 550, ui::theme::ButtonScale }, ui::SmallButton };
ui::Button   Clear { "TableEmpty", "Empty", { -130, 550, ui::theme::ButtonScale }, ui::SmallButton };

void SortMonsters(const ui::Ui& gui) {
	Shown = Empty ? std::vector<Monster> {} : Monsters;
	if (MonsterSort) {
		std::stable_sort(Shown.begin(), Shown.end(), [](const Monster& a, const Monster& b) {
			const Monster& left  = MonsterSort->descending ? b : a;
			const Monster& right = MonsterSort->descending ? a : b;
			return MonsterSort->column == "kills" ? left.kills < right.kills : left.name < right.name;
		});
	}
	Kills.SetSort(gui, MonsterSort);
	Kills.Rows().ScrollToTop(gui);
	Kills.Rows().SetCount(gui, static_cast<int>(Shown.size()));
}

// ---- the small tables of the second view

constexpr int SampleWidth = 1000;
constexpr int SampleHeight = 58 + 12 + 2 * 54;

struct Sample {
	Sample(const std::string& id, const std::string& note_, int x, int y, std::vector<table::Column> columns, const ui::TableStyle& style = {})
	    : note(note_), at { x, y }, grid(id, { x, y + 44, SampleWidth, SampleHeight }, std::move(columns), style) {
		for (int i = 0; i < grid.Rows().Slots(); ++i) names.emplace_back(id + "Name" + std::to_string(i)), values.emplace_back(id + "Value" + std::to_string(i));
	}
	std::string                note;
	ui::Position               at;
	ui::Table                  grid;
	std::vector<ui::Label>     names, values;
	std::optional<table::Sort> sort;
};

auto TitleOf(const char* color, const char* size, const char* face) -> ui::TextStyle { return { color, size, "left", true, face }; }

auto Columns(const std::string& left, const std::string& right, int width = 300) -> std::vector<table::Column> {
	return {
		{ .key = "name", .title = left, .least = 200, .sortable = true },
		{ .key = "kills", .title = right, .width = width, .align = table::Align::Right, .sortable = true, .firstDescending = true },
	};
}

auto Styled(const ui::TextStyle& title, int points) -> ui::TableStyle {
	ui::TableStyle style;
	style.title       = title;
	style.titlePoints = points;
	return style;
}

auto MakeSamples() -> std::vector<std::unique_ptr<Sample>> {
	constexpr int Left = -1070, Right = 60, Y = -510, Step = 250;
	std::vector<std::unique_ptr<Sample>> all;
	const auto add = [&](const char* id, const char* note, int x, int row, std::vector<table::Column> columns, const ui::TableStyle& style = {}) {
		all.push_back(std::make_unique<Sample>(id, note, x, Y + row * Step, std::move(columns), style));
	};
	add("StyleA", "A. Key bindings: gold, Formal, 32 (the default)", Left, 0, Columns("Monster", "Kills"));
	add("StyleB", "B. Our panels now: gold, 26", Left, 1, Columns("Monster", "Kills"), Styled(TitleOf("$FontColorGoldYellow", "$MediumFontSize", nullptr), 26));
	add("StyleC", "C. Ladder: light gray, 26", Left, 2, Columns("Monster", "Kills"), Styled(TitleOf("$FontColorLightGray", "$MediumFontSize", nullptr), 26));
	add("StyleD", "D. Gold, 32, without the Formal face", Left, 3, Columns("Monster", "Kills"), Styled(TitleOf("$FontColorGoldYellow", "$MediumLargeFontSize", nullptr), 32));
	add("Long", "E. Too long: ends in ..., all of it on hover over the title", Right, 0,
	    Columns("A very long title that cannot fit into its column of the table at all", "Another one that is too long", 300));
	add("Wide", "F. Arrows after narrow letters", Right, 1, Columns("Illi il lilii", "Kills"));
	add("Asian", "G. Japanese and Chinese titles", Right, 2, Columns("モンスター", "擊殺數量"));
	add("Spanish", "H. Spanish, with marks", Right, 3, Columns("Nivel de experiencia previsto", "Muertes"));
	return all;
}

const std::vector<std::unique_ptr<Sample>> Samples = MakeSamples();

ui::Button StylesBack { "StylesBack", "Back", { -1090, 550, ui::theme::ButtonScale }, ui::SmallButton };

auto Background(const char* panelName, const char* heading) -> ui::PanelLayout {
	ui::PanelLayout layout { panelName, "Close", { -1120, -620, 2240, 1240 } };
	layout.Add(ui::WheelSurface({ -1120, -620, 2240, 1240 }));
	layout.Add(ui::Element("RectangleWidget", "Back", ui::Fields(ui::Box { -1120, -620, 2240, 1240 }).Raw("color", "[0.02,0.02,0.02,0.97]")));
	layout.Add(ui::TextBox("Heading", { -1090, -605, 2000, 60 }, heading, ui::TitleStyle));
	layout.Add(ui::CloseButton("Close", { 1025, -610 }).Json());
	return layout;
}

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char*) {
	Context = context;
	Scrolling.Add(Zones.Rows());
	Scrolling.Add(Kills.Rows());
	if (!Scrolling.Listen(context, input, widgets)) context->LogWarn("Could not listen to the wheel and the controller.");
	Zones.Load(context, resources);
	Kills.Load(context, resources);
	for (const auto& sample : Samples) sample->grid.Load(context, resources);
}

auto Layout(const char* panelName) -> std::string {
	ui::PanelLayout layout = Background(panelName, "Table: a checkbox header, and sortable columns");
	for (ui::Button* button : { &Back, &Styles, &NextAct, &Clear }) layout.Add(button->Json());
	layout.Add(ui::TextBox("Said", { 180, 560, 900, 44 }, "", Note));
	layout.Add(Zones.Json([](int slot, const std::vector<ui::Box>& cells) -> std::vector<std::string> {
		const ZoneRow& row = ZoneRows[static_cast<size_t>(slot)];
		return { row.box.Json(),
			ui::TextBox("ZoneName" + row.number, { cells[1].x, 0, cells[1].width, cells[1].height }, "", { "$FontColorWhite", "$MediumFontSize", "left", true }),
			ui::Image("ZoneIcon" + row.number, { cells[2].x, -2 }, R"(PANEL\Waypoints\terror_zone_icon)", 1, false),
			ui::TextBox("ZoneLevel" + row.number, { cells[3].x, 0, cells[3].width, cells[3].height }, "", Value) };
	}));
	layout.Add(Kills.Json([](int slot, const std::vector<ui::Box>& cells) -> std::vector<std::string> {
		const std::string number = std::to_string(slot);
		return { ui::TextBox("KillName" + number, { cells[0].x, 0, cells[0].width, cells[0].height }, ""),
			ui::TextBox("KillCount" + number, { cells[1].x, 0, cells[1].width, cells[1].height }, "", Value) };
	}, "This table is empty"));
	layout.Add(Over.Json()); // last, so that its list is above the rest
	return layout.Json();
}

void Bind(const ui::Ui& gui, ui::WidgetHandle panel) {
	for (ui::Button* button : { &Back, &Styles, &NextAct, &Clear }) button->Bind(gui, panel);
	(void)gui.Connect(panel, "Close");
	Said.Bind(gui, panel);
	AllAct.Bind(gui, panel);
	for (ZoneRow& row : ZoneRows) {
		row.box.Bind(gui, panel);
		row.name.Bind(gui, panel);
		row.level.Bind(gui, panel);
		row.icon = gui.Find(panel, "ZoneIcon" + row.number);
	}
	for (KillRow& row : KillRows) {
		row.name.Bind(gui, panel);
		row.kills.Bind(gui, panel);
	}
	Over.Bind(gui, panel);
	Zones.Bind(gui, panel);
	Kills.Bind(gui, panel);
	Zones.Rows().SetFill([gui](int slot, int item) { FillZone(gui, slot, item); });
	Kills.Rows().SetFill([gui](int slot, int item) {
		KillRows[static_cast<size_t>(slot)].name.Set(gui, Shown[static_cast<size_t>(item)].name);
		KillRows[static_cast<size_t>(slot)].kills.Set(gui, std::to_string(Shown[static_cast<size_t>(item)].kills));
	});
	ShowZones(gui);
	SortMonsters(gui);
	Mouse.Reset();
}

void Frame(const ui::Ui& gui) {
	Mouse.Update();
	Scrolling.Frame();
	Over.Update(gui);
	const bool covered = Over.IsOpen(gui);
	Zones.Rows().SetCovered(covered);
	Kills.Rows().SetCovered(covered);
	(void)Zones.Rows().Frame(gui, Mouse);
	(void)Kills.Rows().Frame(gui, Mouse);
}

void Closed(const ui::Ui& gui) {
	Zones.Rows().Closed();
	Kills.Rows().Closed();
	Over.Closed(gui);
}

auto StylesLayout(const char* panelName) -> std::string {
	ui::PanelLayout layout = Background(panelName, "Table: title styles, long titles, and clickable titles");
	layout.Add(StylesBack.Json());
	layout.Add(ui::TextBox("Picked", { -90, 560, 1000, 44 }, "", Note));
	for (const auto& owned : Samples) {
		Sample& sample = *owned;
		const std::string id = sample.grid.Rows().Id();
		layout.Add(ui::TextBox(id + "Note", { sample.at.x, sample.at.y, SampleWidth, 40 }, sample.note, Note));
		layout.Add(sample.grid.Json([&](int slot, const std::vector<ui::Box>& cells) -> std::vector<std::string> {
			return { ui::TextBox(id + "Name" + std::to_string(slot), { cells[0].x, 0, cells[0].width, cells[0].height }, ""),
				ui::TextBox(id + "Value" + std::to_string(slot), { cells[1].x, 0, cells[1].width, cells[1].height }, "", Value) };
		}));
	}
	return layout.Json();
}

void BindStyles(const ui::Ui& gui, ui::WidgetHandle panel) {
	StylesBack.Bind(gui, panel);
	(void)gui.Connect(panel, "Close");
	Clicked.Bind(gui, panel);
	for (const auto& owned : Samples) {
		Sample& sample = *owned;
		for (auto* labels : { &sample.names, &sample.values }) {
			for (ui::Label& label : *labels) label.Bind(gui, panel);
		}
		sample.grid.Bind(gui, panel);
		sample.grid.Rows().SetFill([&sample, gui](int slot, int item) {
			sample.names[static_cast<size_t>(slot)].Set(gui, item == 0 ? "Andariel" : "Blood Raven");
			sample.values[static_cast<size_t>(slot)].Set(gui, item == 0 ? "12" : "3");
		});
		sample.grid.Rows().SetCount(gui, 2);
		sample.grid.SetSort(gui, sample.sort);
	}
}

auto OnCommand(const ui::Ui& gui, std::string_view command) -> bool {
	if (command == "TableOver") {
		(void)Over.Selected(gui);
		return true;
	}
	if (command == "TableAct") {
		Act = (Act + 1) % static_cast<int>(std::size(ActZones));
		Zones.Rows().ScrollToTop(gui);
		ShowZones(gui);
		return true;
	}
	if (command == "TableEmpty") {
		Empty = !Empty;
		SortMonsters(gui);
		return true;
	}
	if (command == "AllAct") {
		if (Zones.Rows().Covered()) return true;
		auto&      act = On[static_cast<size_t>(Act)];
		const bool all = std::all_of(act.begin(), act.begin() + ActZones[Act], [](bool on) { return on; });
		std::fill_n(act.begin(), ActZones[Act], !all);
		ShowZones(gui);
		Say(gui, Said, all ? "header checkbox: all off" : "header checkbox: all on");
		return true;
	}
	for (ZoneRow& row : ZoneRows) {
		if (command != "ZoneBox" + row.number) continue;
		const auto item = Zones.Rows().ItemOf(static_cast<int>(&row - ZoneRows.data()));
		if (item && !Zones.Rows().Covered()) On[static_cast<size_t>(Act)][static_cast<size_t>(*item)] = !On[static_cast<size_t>(Act)][static_cast<size_t>(*item)];
		ShowZones(gui);
		return true;
	}
	if (Zones.Rows().OnCommand(gui, command) || Kills.Rows().OnCommand(gui, command)) return true;
	if (Kills.OnSort(command, MonsterSort)) {
		SortMonsters(gui);
		Say(gui, Said, std::string(command) + ": " + Describe(MonsterSort));
		return true;
	}
	for (const auto& sample : Samples) {
		if (!sample->grid.OnSort(command, sample->sort)) continue;
		sample->grid.SetSort(gui, sample->sort);
		Say(gui, Clicked, std::string(command) + ": " + Describe(sample->sort));
		return true;
	}
	return false;
}

}
