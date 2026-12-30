#include "panel.hpp"

#include "app.hpp"
#include "kills.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/panel_group.hpp>
#include <d2rl_ui/scroll_input.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace xp_panel {

namespace {

using app::Gui;
namespace form = d2rl_ui::form;

// The main panel, and a sub panel for each of the two falloffs. A sub panel has its curve on top, and below it a table of
// what the settings give.
constexpr char Id[]        = "ExperienceTweaks";
constexpr char Name[]      = "shimizoki-experience-tweaks/ExperienceTweaks";
constexpr char Path[]      = "data/global/ui/layouts/shimizoki-experience-tweaks/ExperienceTweakshd.json";
constexpr char LevelId[]   = "ExperienceTweaksLevel";
constexpr char LevelName[] = "shimizoki-experience-tweaks/ExperienceTweaksLevel";
constexpr char LevelPath[] = "data/global/ui/layouts/shimizoki-experience-tweaks/ExperienceTweaksLevelhd.json";
constexpr char GapId[]     = "ExperienceTweaksGap";
constexpr char GapName[]   = "shimizoki-experience-tweaks/ExperienceTweaksGap";
constexpr char GapPath[]   = "data/global/ui/layouts/shimizoki-experience-tweaks/ExperienceTweaksGaphd.json";

// D2RLoader refuses a panel if these do not have the plugin ID.
static_assert(std::string_view(Name).starts_with(app::PluginId) && std::string_view(Path).substr(std::string_view("data/global/ui/layouts/").size()).starts_with(app::PluginId));

// The sub panels are lower than the main one, with the top in the same place. The one of the monster levels is higher,
// for its tabs.
constexpr int FrameTop = -874;
constexpr auto SubSpec(int height) -> ui::shell::Spec { return ui::shell::Side(height, FrameTop + (height + 1) / 2); }
constexpr auto MainSpec  = ui::shell::Side();
constexpr auto LevelSpec = SubSpec(1'130);
constexpr auto GapSpec   = SubSpec(1'300);

constexpr auto MainPlaces  = ui::shell::PlacesOf(MainSpec, true);
constexpr auto LevelPlaces = ui::shell::PlacesOf(LevelSpec, false);
constexpr auto GapPlaces   = ui::shell::PlacesOf(GapSpec, true);

// The pages of the main panel, below its tabs. The positions in a page are relative to this.
constexpr ui::Box PageBox    = MainPlaces.body;
constexpr int     InnerWidth = PageBox.width; // the same in all three panels
constexpr int     InnerX     = PageBox.x;
constexpr int     ButtonsY   = PageBox.height - ui::SmallButton.height; // where the footer of the shell is in a page
constexpr int     ValueRoom  = 400; // for values like "99 niveles por encima"

// The sub panels: where the curve starts, and below that the places in them, relative to it. Default is in the footer.
constexpr int LevelEditorY = LevelPlaces.body.y;
constexpr int GapEditorY   = GapPlaces.body.y;

struct SubLayout {
	int editor; // the top of the curve, in the layout
	int table;  // the heading of the table
};
constexpr SubLayout LevelLayout { LevelEditorY, 455 };
constexpr SubLayout GapLayout { GapEditorY, 560 };

// The divider of the heading hides the join of the two strips of a sub panel.
constexpr auto SeamOf(const SubLayout& at) -> int { return at.editor + at.table + ui::theme::DividerY + ui::theme::Divider / 2 - FrameTop; }

// The table: below the head of its section are the hint, and two rows of samples.
constexpr int HintY       = ui::theme::SectionHead;
constexpr int SamplesY    = HintY + 45;
constexpr int SampleRow   = 80;
constexpr int SampleLine  = 34;
constexpr int TableHeight = SamplesY + SampleRow + 2 * SampleLine;
// Above the footer of the shell.
static_assert(LevelLayout.editor + LevelLayout.table + TableHeight <= ui::shell::PlacesOf(LevelSpec, false, std::nullopt, ui::SmallButton.height).footer.y);
static_assert(GapLayout.editor + GapLayout.table + TableHeight <= ui::shell::PlacesOf(GapSpec, true, std::nullopt, ui::SmallButton.height).footer.y);

enum class View : size_t { Main, Level, Gap };
View Shown = View::Main; // the open panel

enum class MainTab { Experience, Logs };
bool Higher = false; // the side of the monster panel

ui::Mouse       Mouse;
ui::ScrollInput Scrolling; // for the wheel: these panels have no list
bool      Unsaved  = false;
int       MaxLevel = xp::DefaultMaxLevel; // of the game, read on every open

D2RL::DataTables::Bank Bank = D2RL::DataTables::Bank::Rotw;

auto IsShaped(xp::Curve curve) -> bool { return curve == xp::Curve::Linear || curve == xp::Curve::Exponential || curve == xp::Curve::Ease; }

// "70 -> 71": the XP that a character of level 70 earns towards level 71.
auto LevelUp(int level) -> std::string { return std::to_string(level) + " -> " + std::to_string(level + 1); }

auto Levels(int count) -> std::string {
	const auto number = std::to_string(count);
	if (Higher) return app::Text.Get(count == 1 ? "LevelAbove" : "LevelsAbove", { number });
	return app::Text.Get(count == 1 ? "LevelBelow" : "LevelsBelow", { number });
}

auto FormatTiming(int timing) -> std::string {
	if (timing == 0) return app::Text.Get("TimingEven");
	return app::Text.Get(timing < 0 ? "TimingEarly" : "TimingLate", { std::to_string(timing < 0 ? -timing : timing) });
}

auto SideOf(settings::Values& cfg) -> xp::GapSide& { return Higher ? cfg.gaps.higher : cfg.gaps.lower; }

// A change of one end of the falloff moves the other one out of its way.
void KeepOrder(xp::GapSide& side, const xp::GapSide& before) {
	if (side.shape.start != before.shape.start) side.end = std::max(side.end, side.shape.start);
	else if (side.end != before.end) side.shape.start = std::min(side.shape.start, side.end);
}

// Changes the settings. They are written to the file when the mouse button is up.
template <class Change> void Edit(Change change) {
	auto       cfg    = app::ReadSettings();
	const auto before = cfg;
	change(cfg);
	if (cfg == before) return;
	KeepOrder(cfg.gaps.lower, before.gaps.lower);
	KeepOrder(cfg.gaps.higher, before.gaps.higher);
	app::WriteSettings(cfg);
	Unsaved = true;
}

// The curve that a sub panel shows.
auto ShapeOf(View view, settings::Values& cfg) -> xp::CurveShape& { return view == View::Level ? cfg.shape : SideOf(cfg).shape; }
auto Shape(View view) -> xp::CurveShape {
	auto cfg = app::ReadSettings();
	return ShapeOf(view, cfg);
}

auto ShapeValue(View view, int xp::CurveShape::* member) -> form::Int {
	return { [view, member] { return Shape(view).*member; }, [view, member](int value) { Edit([=](settings::Values& cfg) { ShapeOf(view, cfg).*member = value; }); } };
}

auto CurveRow(View view) -> form::Node {
	return form::Select("Curve", "CurveName", { "CurveVanilla", "CurveNone", "CurveLinear", "CurveExponential", "CurveEase" },
	    { [view] { return static_cast<int>(Shape(view).curve); },
	        [view](int index) {
		        if (index < 0 || index >= static_cast<int>(settings::CurveKeys.size())) return;
		        Edit([=](settings::Values& cfg) { ShapeOf(view, cfg).curve = static_cast<xp::Curve>(index); });
	        } });
}

// A slider of a curve, shown for the curves that have it.
auto CurveSlider(View view, const char* id, const char* label, const ui::Range& range, ui::Slider::Format format, int xp::CurveShape::* member, const char* tooltip) -> form::Node {
	return form::Slider(id, label, range, std::move(format), ShapeValue(view, member)).Tooltip(tooltip).ValueWidth(ValueRoom).Visible([view] { return IsShaped(Shape(view).curve); });
}

auto TimingRow(View view) -> form::Node {
	return CurveSlider(view, "Timing", "CurveShape", { -settings::MaxTiming, settings::MaxTiming }, [](int v) { return FormatTiming(v); }, &xp::CurveShape::timing,
	           "TimingTip")
	    .Visible([view] { return Shape(view).curve == xp::Curve::Exponential; });
}

auto SharpnessRow(View view) -> form::Node {
	return CurveSlider(view, "Sharpness", "Sharpness", { settings::MinSharpness, settings::MaxSharpness }, [](int v) { return settings::FormatTenths(v); },
	           &xp::CurveShape::sharpness, "SharpnessTip")
	    .Visible([view] { return Shape(view).curve == xp::Curve::Ease; })
	    .Alternative(); // of the timing: one curve has the one, the other curve the other
}

auto LevelNote() -> std::string {
	constexpr const char* Notes[] { "LevelNoteVanilla", "LevelNoteNone", "LevelNoteLinear", "LevelNoteExponential", "LevelNoteEase" };
	return app::Text.Get(Notes[static_cast<size_t>(Shape(View::Level).curve)]);
}

auto GapNote() -> std::string {
	constexpr const char* Lower[] { "LowerNoteVanilla", "LowerNoteNone", "LowerNoteLinear", "LowerNoteExponential", "LowerNoteEase" };
	constexpr const char* Above[] { "HigherNoteVanilla", "HigherNoteNone", "HigherNoteLinear", "HigherNoteExponential", "HigherNoteEase" };
	return app::Text.Get((Higher ? Above : Lower)[static_cast<size_t>(Shape(View::Gap).curve)]);
}

// The curve of a sub panel, above its table. The rows are a little low, so that all of them fit.
constexpr form::Metrics Low { 80, 24 };

// It scrolls above the table if it does not fit there, so the table stays in its place.
ui::ScrollArea LevelArea { "LevelArea", { InnerX, LevelLayout.editor, InnerWidth, LevelLayout.table } };
form::Form Level { "Level", { 0, 0, InnerWidth, LevelLayout.table }, {
    CurveRow(View::Level),
    form::Text("Note", "LevelNoteVanilla").Title(LevelNote),
    CurveSlider(View::Level, "Start", "FalloffStartsAt", { 1, settings::MaxOffset }, [](int v) { return LevelUp(v); }, &xp::CurveShape::start,
        "LevelStartTip")
        .Limits([] { return ui::Range { 1, MaxLevel - 1 }; }),
    CurveSlider(View::Level, "Kept", "KeptFrom", { 0, 100 }, [](int v) { return std::to_string(v) + "%"; }, &xp::CurveShape::endPercent,
        "LevelKeptTip")
        .Title([] { return app::Text.Get("KeptFrom", { LevelUp(MaxLevel - 1) }); }),
    TimingRow(View::Level),
    SharpnessRow(View::Level),
}, Low };

ui::ScrollArea GapArea { "GapArea", { InnerX, GapLayout.editor, InnerWidth, GapLayout.table } };
form::Form Gap { "Gap", { 0, 0, InnerWidth, GapLayout.table }, {
    CurveRow(View::Gap),
    form::Text("Note", "LowerNoteVanilla").Title(GapNote),
    CurveSlider(View::Gap, "Start", "FalloffStartsAtMonsters", { 1, settings::MaxOffset }, [](int v) { return Levels(v); }, &xp::CurveShape::start,
        "GapStartTip"),
    form::Slider("End", "FalloffEndsAt", { 1, settings::MaxOffset }, [](int v) { return Levels(v); },
        { [] { auto cfg = app::ReadSettings(); return SideOf(cfg).end; }, [](int value) { Edit([=](settings::Values& cfg) { SideOf(cfg).end = value; }); } })
        .Tooltip("EndTip")
        .ValueWidth(ValueRoom)
        .Visible([] { return IsShaped(Shape(View::Gap).curve); }),
    CurveSlider(View::Gap, "Kept", "KeptWhereEnds", { 0, 100 }, [](int v) { return std::to_string(v) + "%"; }, &xp::CurveShape::endPercent,
        "GapKeptTip"),
    TimingRow(View::Gap),
    SharpnessRow(View::Gap),
}, Low };

constexpr int SamplesPerRow = 5;

struct Sample {
	Sample(const std::string& id, int i) : number(id + "Number" + std::to_string(i)), share(id + "Share" + std::to_string(i)) {}

	ui::Label number;
	ui::Label share;
};

// The table below the curve of a sub panel: two rows of levels and the XP that they give.
struct Table {
	Table(const std::string& id, const SubLayout& at, const std::string& title)
	    : id(id), at(at), heading(id, { InnerX, at.editor + at.table, InnerWidth, ui::theme::SectionHead }, app::Text.Ref(title)), hint(id + "Hint") {
		for (int i = 0; i < 2 * SamplesPerRow; ++i) samples.emplace_back(id, i);
	}

	void Add(ui::PanelLayout& layout) const {
		const int y = at.editor + at.table;
		layout.Add(heading.Json());
		layout.Add(ui::TextBox(id + "Hint", { InnerX, y + HintY, InnerWidth, 40 }, "", ui::text_style::Hint));
		for (int i = 0; i < 2 * SamplesPerRow; ++i) {
			const int column = InnerWidth / SamplesPerRow;
			const int x      = InnerX + (i % SamplesPerRow) * column;
			const int row    = y + SamplesY + (i / SamplesPerRow) * SampleRow;
			layout.Add(ui::TextBox(id + "Number" + std::to_string(i), { x, row, column, SampleLine }, "", ui::text_style::SmallColumnHeader));
			layout.Add(ui::TextBox(id + "Share" + std::to_string(i), { x, row + SampleLine, column, SampleLine }, "", ui::text_style::Status));
		}
	}

	void Bind(ui::WidgetHandle panel) {
		heading.Bind(Gui, panel);
		hint.Bind(Gui, panel);
		for (auto& sample : samples) {
			sample.number.Bind(Gui, panel);
			sample.share.Bind(Gui, panel);
		}
	}

	void Set(size_t i, const std::string& number, const std::string& share) {
		samples[i].number.Set(Gui, number);
		samples[i].share.Set(Gui, share);
	}

	std::string         id;
	SubLayout           at;
	ui::Heading         heading;
	ui::Label           hint;
	std::vector<Sample> samples;
};

// Main panel
ui::PanelShell MainShell { Name, MainSpec, { .title = app::Text.Ref("Title"), .tabs = true, .footer = ui::SmallButton.height } };
ui::TabList    Tabs { "Tabs", { app::Text.Ref("TabXp"), app::Text.Ref("TabLogs") }, MainShell.TabRow().x, MainShell.TabRow().y, MainShell.TabRow().width };
ui::TabSprites TabPictures;
ui::Bumpers    Shoulders; // of a controller

auto Tab() -> MainTab { return static_cast<MainTab>(Tabs.Chosen().value_or(0)); }

auto CurveName(xp::Curve curve) -> std::string;
void Show(View view);
void OnCommand(std::string_view command); // of any of the three panels

// The pages of the main panel. The XP one scrolls above the footer if it does not fit.
ui::ScrollArea ExperienceArea { "XpArea", { 0, 0, InnerWidth, ButtonsY - ui::shell::FooterAbove } };
form::Form Experience { "Xp", { 0, 0, InnerWidth, ButtonsY - 40 }, {
    form::Section("SectionExperience", {
        form::Slider("Multiplier", "MultiplierName", { settings::MinExtraTenths, settings::MaxExtraTenths }, [](int value) { return settings::FormatMultiplier(value); },
            { [] { return app::ReadSettings().extraTenths; }, [](int value) { Edit([=](settings::Values& cfg) { cfg.extraTenths = value; }); } })
            .Tooltip("MultiplierTip"),
    }),
    form::Section("SectionLevel", {
        form::Action("EditLevel", "CurveVanilla", "Edit", [] { Show(View::Level); }).Title([] { return std::string(CurveName(app::ReadSettings().shape.curve)); }),
    }),
    form::Section("SectionGap", {
        form::Action("EditLower", "SummaryLower", "Edit", [] { Higher = false; Show(View::Gap); })
            .Title([] { return app::Text.Get("SummaryLower", { CurveName(app::ReadSettings().gaps.lower.shape.curve) }); }),
        form::Action("EditHigher", "SummaryHigher", "Edit", [] { Higher = true; Show(View::Gap); })
            .Title([] { return app::Text.Get("SummaryHigher", { CurveName(app::ReadSettings().gaps.higher.shape.curve) }); }),
    }),
} };

form::Form Logs { "Logs", { 0, 0, InnerWidth, ButtonsY - 40 }, {
    form::Section("SectionLogs", {
        form::Toggle("LogKills", "LogKillsText", { [] { return app::ReadSettings().logKills; }, [](bool value) { Edit([=](settings::Values& cfg) { cfg.logKills = value; }); } }),
        form::Text("Hint", "LogHint"),
    }),
} };

ui::Footer    Reset { MainShell.FooterBox(), ui::SmallButton, { { "Reset", "@d2r:CfgDefault" } } }; // of the shown tab

// Sub panels
ui::PanelShell LevelShell { LevelName, LevelSpec, { .title = app::Text.Ref("HeadingLevel"), .back = true, .footer = ui::SmallButton.height, .seam = SeamOf(LevelLayout), .defaultWidget = "Back" } };
ui::Footer     LevelReset { LevelShell.FooterBox(), ui::SmallButton, { { "LevelReset", "@d2r:CfgDefault" } } };
Table          LevelTable { "LevelTable", LevelLayout, "TableByLevel" };

ui::PanelShell GapShell { GapName, GapSpec, { .title = app::Text.Ref("HeadingGap"), .tabs = true, .back = true, .footer = ui::SmallButton.height, .seam = SeamOf(GapLayout), .defaultWidget = "Back", .seed = 2 } };
ui::Footer     GapReset { GapShell.FooterBox(), ui::SmallButton, { { "GapReset", "@d2r:CfgDefault" } } }; // of the shown side
ui::TabList    SideTabs { "SideTabs", { app::Text.Ref("SideLower"), app::Text.Ref("SideHigher") }, GapShell.TabRow().x, GapShell.TabRow().y, GapShell.TabRow().width };
Table          GapTable { "GapTable", GapLayout, "TableByMonster" };

// In the order of View.
ui::PanelShell* const Shells[] { &MainShell, &LevelShell, &GapShell };

auto CurveName(xp::Curve curve) -> std::string {
	constexpr const char* Keys[] { "CurveVanilla", "CurveNone", "CurveLinear", "CurveExponential", "CurveEase" };
	return app::Text.Get(Keys[static_cast<size_t>(curve)]);
}

// The level of the local player, or 0. Also reads what depends on the game: the bank and the max level.
auto PlayerLevel() -> int {
	D2RL::UnitHandle player = D2RL::InvalidUnitHandle;
	int32_t          level  = 0;
	if (app::Units->getLocalPlayer(Gui.context, &player) != D2RL::Units::Result::Success) return 0;
	if (app::Stats->readStat(Gui.context, player, 12, 0, D2RL::Stats::ValueKind::Base, &level) != D2RL::Stats::Result::Success) return 0;
	return level;
}

void ReadGame() {
	D2RL::UnitHandle player = D2RL::InvalidUnitHandle;
	Bank                    = D2RL::DataTables::Bank::Rotw;
	if (app::Units->getLocalPlayer(Gui.context, &player) == D2RL::Units::Result::Success) (void)app::Tables->getUnitBank(Gui.context, player, &Bank);
	MaxLevel = std::max(2, kills::MaxLevel(Gui.context, Bank));
}

void RefreshMain(const settings::Values& cfg) {
	const settings::Values def;
	if (Tab() == MainTab::Experience) {
		Experience.Refresh(Gui);
		Reset.SetEnabled(Gui, "Reset", cfg.extraTenths != def.extraTenths);
	} else {
		Logs.Refresh(Gui);
		Reset.SetEnabled(Gui, "Reset", cfg.logKills != def.logKills);
	}
}

void RefreshLevel(const settings::Values& cfg) {
	const auto& shape = cfg.shape;
	const int   last  = MaxLevel - 1; // the last level that still gains XP
	Level.Refresh(Gui);
	LevelReset.SetEnabled(Gui, "LevelReset", shape != settings::Values {}.shape);

	// The table starts where the XP starts to drop. Without a curve, that is where the game's table does.
	int first = shape.start;
	if (!IsShaped(shape.curve)) {
		for (first = 1; first < last; ++first) {
			if (const auto ratio = kills::VanillaRatio(Gui.context, Bank, first); ratio && *ratio < 1.0) break;
		}
		if (first >= last) first = 1;
	}
	LevelTable.hint.Set(Gui, app::Text.Get("MaxLevelIs", { std::to_string(MaxLevel) }));
	const auto levels = xp::SampleRange(std::min(first, last), last);
	for (size_t i = 0; i < LevelTable.samples.size(); ++i) {
		if (i >= levels.size()) {
			LevelTable.Set(i, "", "");
		} else if (shape.curve != xp::Curve::Vanilla) {
			LevelTable.Set(i, LevelUp(levels[i]), settings::FormatShare(xp::Ratio(shape, levels[i], MaxLevel)));
		} else {
			const auto ratio = kills::VanillaRatio(Gui.context, Bank, levels[i]);
			LevelTable.Set(i, LevelUp(levels[i]), ratio ? settings::FormatShare(*ratio) : "?");
		}
	}
}

// The first row has the monsters below the player, the second one those above. Both rise from left to right.
void RefreshGapTable(const xp::Gaps& gaps) {
	const int level = PlayerLevel();
	GapTable.hint.Set(Gui, level > 0 ? app::Text.Get("YouAreLevel", { std::to_string(level) }) : std::string {});
	for (const bool higher : { false, true }) {
		const auto& side = higher ? gaps.higher : gaps.lower;
		int         reach  = IsShaped(side.shape.curve) ? std::max(side.end, side.shape.start) : higher ? 20 : 10;
		reach              = std::min(reach, higher ? MaxLevel - level : level - 1); // no monster is past the max level
		std::vector<int> monsters;
		if (level > 0 && reach > 0) {
			for (const int step : xp::SampleRange(1, reach, SamplesPerRow)) monsters.push_back(higher ? level + step : level - step);
		}
		std::sort(monsters.begin(), monsters.end());
		const size_t first = higher ? SamplesPerRow : 0;
		for (size_t i = 0; i < SamplesPerRow; ++i) {
			if (i < monsters.size()) GapTable.Set(first + i, std::to_string(monsters[i]), settings::FormatShare(xp::GapShare(gaps, level, monsters[i])));
			else GapTable.Set(first + i, "", "");
		}
	}
}

void RefreshGap(const settings::Values& cfg) {
	const auto&            side = Higher ? cfg.gaps.higher : cfg.gaps.lower;
	const settings::Values def;
	Gap.Refresh(Gui);
	GapReset.SetEnabled(Gui, "GapReset", side != (Higher ? def.gaps.higher : def.gaps.lower));
	RefreshGapTable(cfg.gaps);
}

void Refresh() {
	const auto cfg = app::ReadSettings();
	if (Shown == View::Main) RefreshMain(cfg);
	else if (Shown == View::Level) RefreshLevel(cfg);
	else RefreshGap(cfg);
}

void Opened(View view, ui::WidgetHandle panel) {
	Shells[static_cast<size_t>(view)]->Bind(Gui, panel);
	Shown = view;
	Mouse.Reset();
	ReadGame();
}

void BindMain(ui::WidgetHandle panel) {
	(void)TabPictures.Make(); // only if it did not happen at startup
	Tabs.Bind(Gui, panel); // and the pages
	Tabs.SetText(Gui, static_cast<size_t>(MainTab::Experience), app::Text.Get("TabXp"));
	Tabs.SetText(Gui, static_cast<size_t>(MainTab::Logs), app::Text.Get("TabLogs"));
	Reset.Bind(Gui, panel);
	Opened(View::Main, panel);
	ExperienceArea.Bind(Gui, panel);
	Experience.Bind(Gui, panel);
	Logs.Bind(Gui, panel);
	Refresh();
}

void BindLevel(ui::WidgetHandle panel) {
	Opened(View::Level, panel);
	LevelReset.Bind(Gui, panel);
	LevelArea.Bind(Gui, panel);
	Level.Bind(Gui, panel);
	LevelTable.Bind(panel);
	Refresh();
}

void BindGap(ui::WidgetHandle panel) {
	Opened(View::Gap, panel);
	GapReset.Bind(Gui, panel);
	(void)TabPictures.Make();
	SideTabs.Bind(Gui, panel);
	SideTabs.SetText(Gui, 0, app::Text.Get("SideLower"));
	SideTabs.SetText(Gui, 1, app::Text.Get("SideHigher"));
	SideTabs.Choose(Gui, Higher ? 1 : 0); // the side of the Edit that was used
	GapArea.Bind(Gui, panel);
	Gap.Bind(Gui, panel);
	GapTable.Bind(panel);
	Refresh();
}

auto BuildMain() -> std::string {
	ui::PanelLayout layout = MainShell.Layout();
	layout.Add(Tabs.Json(TabPictures, MainShell.Border()));

	Experience.Localize(app::Text);
	Logs.Localize(app::Text);
	layout.Add(Tabs.PageJson(static_cast<size_t>(MainTab::Experience), { ExperienceArea.Json(Experience) }));
	layout.Add(Tabs.PageJson(static_cast<size_t>(MainTab::Logs), { Logs.Json() }));

	layout.Add(Reset.Json());
	return layout.Json();
}

auto BuildLevel() -> std::string {
	ui::PanelLayout layout = LevelShell.Layout();
	LevelTable.Add(layout);
	layout.Add(LevelReset.Json());
	Level.Localize(app::Text);
	layout.Add(LevelArea.Json(Level)); // after what its list covers
	return layout.Json();
}

auto BuildGap() -> std::string {
	ui::PanelLayout layout = GapShell.Layout();
	layout.Add(SideTabs.Json(TabPictures, GapShell.Border()));
	GapTable.Add(layout);
	layout.Add(GapReset.Json());
	Gap.Localize(app::Text);
	layout.Add(GapArea.Json(Gap)); // after what its list covers
	return layout.Json();
}

void SaveChanges() {
	if (std::exchange(Unsaved, false)) app::SaveSettings(Gui.context);
}

void CloseList() {
	Level.Closed(Gui);
	Gap.Closed(Gui);
}

void OnClosed() {
	for (auto* shell : Shells) shell->Closed();
	for (auto* area : { &ExperienceArea, &LevelArea, &GapArea }) area->Closed();
	CloseList();
	SaveChanges();
}

void OnFrame() {
	Mouse.Update();
	bool changed = false;
	if (Shown == View::Level) changed = Level.Frame(Gui, LevelArea.Clip(Gui, Mouse));
	else if (Shown == View::Gap) changed = Gap.Frame(Gui, GapArea.Clip(Gui, Mouse));
	else if (Tab() == MainTab::Experience) changed = Experience.Frame(Gui, ExperienceArea.Clip(Gui, Mouse));
	if (changed) Refresh(); // the table and Default
	if (!Mouse.Down()) SaveChanges();
}

void OnSetting(std::string_view command) {
	const settings::Values def;
	form::Form* page = Shown == View::Level ? &Level : Shown == View::Gap ? &Gap : Tab() == MainTab::Experience ? &Experience : &Logs;
	const bool  listOpen = page->ListOpen();
	if (!page->OnCommand(Gui, command)) {
		if (listOpen) return; // a click on the list can reach the button below it
		if (command == "Reset" && Tab() == MainTab::Experience) Edit([&](settings::Values& cfg) { cfg.extraTenths = def.extraTenths; });
		else if (command == "Reset") Edit([&](settings::Values& cfg) { cfg.logKills = def.logKills; });
		else if (command == "LevelReset") Edit([&](settings::Values& cfg) { cfg.shape = def.shape; });
		else if (command == "GapReset") Edit([&](settings::Values& cfg) { SideOf(cfg) = Higher ? def.gaps.higher : def.gaps.lower; });
		else return;
	}
	SaveChanges();
}

ui::PanelGroup Group {
	{
	    {
	        .id      = Id,
	        .name    = Name,
	        .path    = Path,
	        .layout  = BuildMain,
	        .bind    = [](ui::WidgetHandle panel, bool) { BindMain(panel); },
	        .refresh = Refresh,
	        .frame   = OnFrame,
	        .closed  = OnClosed,
	        .command = OnCommand,
	    },
	    {
	        .id      = LevelId,
	        .name    = LevelName,
	        .path    = LevelPath,
	        .layout  = BuildLevel,
	        .bind    = [](ui::WidgetHandle panel, bool) { BindLevel(panel); },
	        .refresh = Refresh,
	        .frame   = OnFrame,
	        .closed  = OnClosed,
	        .command = OnCommand,
	    },
	    {
	        .id      = GapId,
	        .name    = GapName,
	        .path    = GapPath,
	        .layout  = BuildGap,
	        .bind    = [](ui::WidgetHandle panel, bool) { BindGap(panel); },
	        .refresh = Refresh,
	        .frame   = OnFrame,
	        .closed  = OnClosed,
	        .command = OnCommand,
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

// The other side of the monster panel is on the screen.
void ShowSide(size_t side) {
	CloseList();
	Higher = side == 1;
	Gap.Reformat(); // "below" and "above"
	Mouse.Reset();
}

// Opens one of the panels. The row that asked for it is used up by then.
void Show(View view) {
	CloseList();
	SaveChanges();
	Group.Show(static_cast<size_t>(view));
}

// Commands that only change what is shown.
auto OnView(std::string_view command) -> bool {
	if (command == "Back") {
		Show(View::Main);
	} else if (Tabs.OnCommand(Gui, command)) {
		Mouse.Reset();
	} else if (const auto side = SideTabs.OnCommand(Gui, command)) {
		ShowSide(*side);
	} else {
		return false;
	}
	return true;
}

void OnCommand(std::string_view command) {
	if (!OnView(command)) OnSetting(command);
}

}

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool {
	for (auto* shell : Shells) shell->Load(Gui.context, resources, app::PluginId, Scrolling);
	for (auto* area : { &ExperienceArea, &LevelArea, &GapArea }) Scrolling.Add(*area);
	if (!Scrolling.Listen(Gui.context, input, Gui.widgets)) Gui.context->LogInfo("This D2RLoader cannot keep the mouse wheel on the panel.");
	for (auto* page : { &Experience, &Logs, &Level, &Gap }) page->Load(Gui.context, resources, app::PluginId);
	for (auto* table : { &LevelTable, &GapTable }) table->heading.Load(Gui.context, resources, app::PluginId);
	Tabs.SetPanel(PageBox);
	Tabs.AddSprites(TabPictures);
	SideTabs.AddSprites(TabPictures);
	// Without this the tabs have no art, and Load() logs why.
	(void)TabPictures.Load(Gui.context, resources, app::PluginId);
	const bool listening = Shoulders.Listen(Gui.context, input, [](int direction) {
		if (Group.IsOpen(static_cast<size_t>(View::Main))) {
			if (!Tabs.Step(Gui, direction)) return false;
			Mouse.Reset();
		} else if (Group.IsOpen(static_cast<size_t>(View::Gap))) {
			if (!SideTabs.Step(Gui, direction)) return false;
			ShowSide(SideTabs.Chosen().value_or(0));
		} else {
			return false;
		}
		Group.Update();
		return true;
	});
	if (!listening) Gui.context->LogInfo("This D2RLoader cannot switch tabs with a controller.");
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame, .events = events });
}

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

}
