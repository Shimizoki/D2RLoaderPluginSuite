#include "panel.hpp"

#include "app.hpp"
#include "kills.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/panel_group.hpp>
#include <d2rl_ui/window.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace xp_panel {

namespace {

using app::Gui;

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

constexpr ui::Box Frame { -581, -874, 1'162, 1'507 };
// The sub panel of the monster levels is higher, for its tabs.
constexpr ui::Box LevelFrame { -581, -874, 1'162, 1'130 };
constexpr ui::Box GapFrame { -581, -874, 1'162, 1'300 };
constexpr const ui::FrameStyle& SubStyle = ui::frames::ModalXlTwoSlots;
constexpr int     InnerWidth = 815;
constexpr int     InnerX     = Frame.x + 175;

// The pages of the main panel, below its tabs. The positions in a page are relative to this.
constexpr ui::Box PageBox { InnerX, Frame.y + 290, InnerWidth, 1'070 };
constexpr int     ButtonsY = 950;
constexpr int     SliderX  = InnerWidth - 380;

// The sub panels: where the curve starts, and below that the places in them, relative to it.
constexpr int LevelEditorY  = LevelFrame.y + 171;
constexpr int GapEditorY    = GapFrame.y + 235;
constexpr int SettingsY     = 130;
constexpr int SettingHeight = 115;

struct SubLayout {
	int editor;   // the top of the curve, in the layout
	int reset;    // Default
	int divider;  // the line above the table
	int table;
};
constexpr SubLayout LevelLayout { LevelEditorY, 470, 580, 595 };
constexpr SubLayout GapLayout { GapEditorY, 585, 685, 695 };

// The pane of a sub panel is put together from strips of Waypoints_Base, so that it keeps its stone border at any height.
// In that picture the border is at x 136 to 1026 and y 186 to 1396, and the gold line at the top of the page at y 266.
// The two lower strips meet below the line above the table, which hides the join.
constexpr char PaneArt[]    = "data/hd/global/ui/panel/waypoints/waypoints_base.sprite";
constexpr int  PaneLeft     = 136;
constexpr int  PaneTop      = 186;
constexpr int  PaneBottom   = 1'396;
constexpr int  PaneWidth    = 890;
constexpr int  PaneY        = 135; // in a sub panel
constexpr int  StoneHeight  = 14;
constexpr int  PageTop      = 264; // just above the gold line
constexpr int  LevelSeam    = LevelLayout.editor + LevelLayout.divider - LevelFrame.y;
constexpr int  GapSeam      = GapLayout.editor + GapLayout.divider - GapFrame.y;
constexpr int  LevelPaneEnd = 1'060;
constexpr int  GapPaneEnd   = 1'230;

constexpr ui::TextStyle Section { "$FontColorGoldYellow", "$MediumLargeFontSize", "left" };
constexpr ui::TextStyle Small { "$FontColorWhite", "$SmallFontSize", "left" };
constexpr ui::TextStyle SmallCenter { "$FontColorWhite", "$SmallFontSize", "center" };
constexpr ui::TextStyle HeadCenter { "$FontColorLightGold", "$SmallFontSize", "center" };

enum class View : size_t { Main, Level, Gap };
View Shown = View::Main; // the open panel

enum class MainTab { Experience, Logs };
bool Higher = false; // the side of the monster panel

ui::Mouse Mouse;
bool      Unsaved  = false;
bool      ListOpen = false; // the list of a dropdown covers the settings, so they ignore the mouse while it is open
int       MaxLevel = xp::DefaultMaxLevel; // of the game, read on every open

D2RL::DataTables::Bank Bank = D2RL::DataTables::Bank::Rotw;

// A setting: its name on one line, the value and the slider on the next.
struct Setting {
	Setting(std::string id, int y, const ui::Range& range, ui::Slider::Format format, std::string tooltip)
	    : id(std::move(id)), place(this->id + "Row", { 0, y, InnerWidth, SettingHeight }), name(this->id + "Name"), slider(this->id, { SliderX, 52, 0.6F }, range, std::move(format), std::move(tooltip)), range(range) {}

	auto Json() const -> std::string { return place.Json({ ui::TextBox(id + "Name", { 16, 0, InnerWidth - 16, 46 }, ""), slider.Json() }); }
	void Bind(ui::WidgetHandle panel) {
		place.Bind(Gui, panel);
		name.Bind(Gui, panel);
		slider.Bind(Gui, panel);
	}
	void Show(bool on, const std::string& text, int value) {
		place.Show(Gui, on);
		name.Set(Gui, text);
		slider.Set(Gui, value);
	}

	std::string   id;
	ui::Placeable place;
	ui::Label     name;
	ui::Slider    slider;
	ui::Range     range;
};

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

// The curve of a sub panel. `hasEnd` adds the slider for where the falloff ends.
struct Editor {
	Editor(const std::string& id, const SubLayout& at, bool hasEnd, ui::Slider::Format startFormat, const std::string& startTip, const std::string& keptTip)
	    : id(id), hasEnd(hasEnd), page(id + "Page", { InnerX, at.editor, InnerWidth, at.reset }),
	      curve(id + "Curve", InnerWidth - 440, 0, { app::Text.Ref("CurveVanilla"), app::Text.Ref("CurveNone"), app::Text.Ref("CurveLinear"), app::Text.Ref("CurveExponential"), app::Text.Ref("CurveEase") }, 440), note(id + "Note"),
	      start(id + "Start", SettingsY, { 1, settings::MaxOffset }, std::move(startFormat), startTip),
	      end(id + "End", SettingsY + SettingHeight, { 1, settings::MaxOffset }, [](int v) { return Levels(v); }, app::Text.Ref("EndTip")),
	      kept(id + "Kept", SettingsY + (hasEnd ? 2 : 1) * SettingHeight, { 0, 100 }, [](int v) { return std::to_string(v) + "%"; }, keptTip),
	      timing(id + "Timing", SettingsY + (hasEnd ? 3 : 2) * SettingHeight, { -settings::MaxTiming, settings::MaxTiming }, [](int v) { return FormatTiming(v); }, app::Text.Ref("TimingTip")),
	      sharpness(id + "Sharpness", SettingsY + (hasEnd ? 3 : 2) * SettingHeight, { settings::MinSharpness, settings::MaxSharpness }, [](int v) { return settings::FormatTenths(v); }, app::Text.Ref("SharpnessTip")) {}

	auto Json() const -> std::string {
		std::vector<std::string> items {
			ui::TextBox(id + "CurveName", { 0, 0, 350, 56 }, app::Text.Ref("CurveName"), Section),
			ui::TextBox(id + "Note", { 0, 72, InnerWidth, 44 }, "", Small),
			start.Json(),
		};
		if (hasEnd) items.push_back(end.Json());
		items.insert(items.end(), { kept.Json(), timing.Json(), sharpness.Json() });
		items.push_back(curve.Json()); // last, so its list is above the rest
		return page.Json(items);
	}

	void Bind(ui::WidgetHandle panel) {
		page.Bind(Gui, panel);
		curve.Bind(Gui, panel);
		note.Bind(Gui, panel);
		start.Bind(panel);
		if (hasEnd) end.Bind(panel);
		kept.Bind(panel);
		timing.Bind(panel);
		sharpness.Bind(panel);
	}

	// Call this when the format of a value changed, so that it is written again.
	void Reformat() {
		start.slider.SetRange(start.range);
		end.slider.SetRange(end.range);
	}

	// `endValue` is null without an end slider.
	void Refresh(const xp::CurveShape& shape, const int* endValue, const std::string& noteText, const std::string& startText, const std::string& keptText) {
		if (!ListOpen) (void)curve.Select(Gui, static_cast<int>(shape.curve));
		note.Set(Gui, noteText);
		const bool shaped = IsShaped(shape.curve);
		start.Show(shaped, startText, shape.start);
		if (hasEnd) end.Show(shaped, app::Text.Get("FalloffEndsAt"), endValue != nullptr ? *endValue : 0);
		kept.Show(shaped, keptText, shape.endPercent);
		timing.Show(shape.curve == xp::Curve::Exponential, app::Text.Get("CurveShape"), shape.timing);
		sharpness.Show(shape.curve == xp::Curve::Ease, app::Text.Get("Sharpness"), shape.sharpness);
	}

	void Drag(xp::CurveShape& shape, int* endValue) {
		const auto drag = [](Setting& setting, int& value) { (void)setting.slider.Drag(Gui, Mouse, value); };
		if (!IsShaped(shape.curve)) return;
		drag(start, shape.start);
		if (endValue != nullptr) drag(end, *endValue);
		drag(kept, shape.endPercent);
		if (shape.curve == xp::Curve::Exponential) drag(timing, shape.timing);
		if (shape.curve == xp::Curve::Ease) drag(sharpness, shape.sharpness);
	}

	// An arrow of one of the sliders.
	auto OnCommand(std::string_view command, xp::CurveShape& shape, int* endValue) const -> bool {
		if (endValue != nullptr && end.slider.OnCommand(command, *endValue)) return true;
		return start.slider.OnCommand(command, shape.start) || kept.slider.OnCommand(command, shape.endPercent) || timing.slider.OnCommand(command, shape.timing)
		    || sharpness.slider.OnCommand(command, shape.sharpness);
	}

	std::string   id;
	bool          hasEnd;
	ui::Placeable page;
	ui::Dropdown  curve;
	ui::Label     note;
	Setting       start;
	Setting       end;
	Setting       kept;
	Setting       timing;
	Setting       sharpness;
};

constexpr int SamplesPerRow = 5;

struct Sample {
	Sample(const std::string& id, int i) : number(id + "Number" + std::to_string(i)), share(id + "Share" + std::to_string(i)) {}

	ui::Label number;
	ui::Label share;
};

// The table below the curve of a sub panel: two rows of levels and the XP that they give.
struct Table {
	explicit Table(const std::string& id) : id(id), title(id + "Title"), hint(id + "Hint") {
		for (int i = 0; i < 2 * SamplesPerRow; ++i) samples.emplace_back(id, i);
	}

	void Add(ui::PanelLayout& layout, const SubLayout& at) const {
		const int y = at.editor + at.table;
		// As wide as the page of the pane.
		layout.Add(ui::Element("RectangleWidget", id + "Divider", ui::Fields(ui::Box { LevelFrame.x + 151, at.editor + at.divider - 1, 860, 3 }).Raw("color", "[0.55,0.5,0.42,0.7]")));
		layout.Add(ui::TextBox(id + "Title", { InnerX, y, InnerWidth, 56 }, "", Section));
		layout.Add(ui::TextBox(id + "Hint", { InnerX, y + 52, InnerWidth, 40 }, "", Small));
		for (int i = 0; i < 2 * SamplesPerRow; ++i) {
			const int column = InnerWidth / SamplesPerRow;
			const int x      = InnerX + (i % SamplesPerRow) * column;
			const int row    = y + 100 + (i / SamplesPerRow) * 80;
			layout.Add(ui::TextBox(id + "Number" + std::to_string(i), { x, row, column, 34 }, "", HeadCenter));
			layout.Add(ui::TextBox(id + "Share" + std::to_string(i), { x, row + 34, column, 34 }, "", SmallCenter));
		}
	}

	void Bind(ui::WidgetHandle panel) {
		title.Bind(Gui, panel);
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
	ui::Label           title;
	ui::Label           hint;
	std::vector<Sample> samples;
};

// Main panel
ui::CloseButton Close { "Close", { Frame.x + Frame.width - 87, Frame.y + 9 } };
// The tabs share the width inside of the gold border of the waypoint art, which is drawn over the unchosen ones.
constexpr int     TabY = Frame.y + 201;
constexpr ui::Box TabBorder { Frame.x + 150, TabY + ui::TabArt::Height - 1, 862, 1'112 }; // the painted one
ui::TabList       Tabs { "Tabs", { app::Text.Ref("TabXp"), app::Text.Ref("TabLogs") }, Frame.x + 148, TabY, 865 };
ui::TabSprites    TabPictures;
ui::BorderSprites Borders;
ui::Bumpers       Shoulders; // of a controller

auto Tab() -> MainTab { return static_cast<MainTab>(Tabs.Chosen().value_or(0)); }

Setting       Multiplier {
	"Multiplier", 80, { settings::MinExtraTenths, settings::MaxExtraTenths },
	[](int value) { return settings::FormatMultiplier(value); }, app::Text.Ref("MultiplierTip")
};
constexpr int LevelRowY = 260;
constexpr int GapRowY   = 430;
// In the page, so they leave the screen with it.
ui::Button    EditLevel { "EditLevel", app::Text.Ref("Edit"), { InnerWidth - 275, LevelRowY + 62, 0.75F }, ui::SmallButton };
ui::Button    EditGap { "EditGap", app::Text.Ref("Edit"), { InnerWidth - 275, GapRowY + 74, 0.75F }, ui::SmallButton };
ui::Label     LevelSummary { "LevelSummary" };
ui::Label     LowerSummary { "LowerSummary" };
ui::Label     HigherSummary { "HigherSummary" };

ui::Checkbox  LogKills { "LogKills", 0, 85 };
ui::Button    Reset { "Reset", "@d2r:CfgDefault", { PageBox.x, PageBox.y + ButtonsY }, ui::SmallButton }; // of the shown tab

// Sub panels
ui::WindowImage  LevelWindow { "LevelFrame", LevelFrame, SubStyle, 1 };
ui::ArtPiece     LevelStone { "LevelStone", { LevelFrame.x + PaneLeft, LevelFrame.y + PaneY, PaneWidth, StoneHeight }, PaneArt, PaneLeft, PaneTop };
ui::ArtPiece     LevelBody { "LevelBody", { LevelFrame.x + PaneLeft, LevelFrame.y + PaneY + StoneHeight, PaneWidth, LevelSeam - PaneY - StoneHeight }, PaneArt, PaneLeft, PageTop };
ui::ArtPiece     LevelFoot { "LevelFoot", { LevelFrame.x + PaneLeft, LevelFrame.y + LevelSeam, PaneWidth, LevelPaneEnd - LevelSeam }, PaneArt, PaneLeft, PaneBottom - (LevelPaneEnd - LevelSeam) };
ui::CloseButton  LevelClose { "Close", ui::SlotButton(LevelFrame, SubStyle, LevelFrame.width - SubStyle.mount.x) };
ui::SquareButton LevelBack { "Back", ui::SlotButton(LevelFrame, SubStyle, SubStyle.mount.x), ui::BackIcon };
ui::Button       LevelReset { "LevelReset", "@d2r:CfgDefault", { InnerX, LevelLayout.editor + LevelLayout.reset }, ui::SmallButton };
Editor           Level { "Level", LevelLayout, false, [](int v) { return LevelUp(v); }, app::Text.Ref("LevelStartTip"),
    app::Text.Ref("LevelKeptTip") };
Table            LevelTable { "LevelTable" };

ui::WindowImage  GapWindow { "GapFrame", GapFrame, SubStyle, 2 };
ui::ArtPiece     GapHead { "GapHead", { GapFrame.x + PaneLeft, GapFrame.y + PaneY, PaneWidth, GapSeam - PaneY }, PaneArt, PaneLeft, PaneTop }; // with room for the tabs
ui::ArtPiece     GapFoot { "GapFoot", { GapFrame.x + PaneLeft, GapFrame.y + GapSeam, PaneWidth, GapPaneEnd - GapSeam }, PaneArt, PaneLeft, PaneBottom - (GapPaneEnd - GapSeam) };
ui::CloseButton  GapClose { "Close", ui::SlotButton(GapFrame, SubStyle, GapFrame.width - SubStyle.mount.x) };
ui::SquareButton GapBack { "Back", ui::SlotButton(GapFrame, SubStyle, SubStyle.mount.x), ui::BackIcon };
ui::Button       GapReset { "GapReset", "@d2r:CfgDefault", { InnerX, GapLayout.editor + GapLayout.reset }, ui::SmallButton }; // of the shown side
Editor           Gap { "Gap", GapLayout, true, [](int v) { return Levels(v); }, app::Text.Ref("GapStartTip"),
    app::Text.Ref("GapKeptTip") };
constexpr int     SideTabY = GapFrame.y + 150;
constexpr ui::Box SideBorder { GapFrame.x + 150, SideTabY + ui::TabArt::Height - 1, 862, 997 }; // down to the painted line of GapFoot
ui::TabList       SideTabs { "SideTabs", { app::Text.Ref("SideLower"), app::Text.Ref("SideHigher") }, GapFrame.x + 148, SideTabY, 865 };
Table            GapTable { "GapTable" };

auto CurveName(xp::Curve curve) -> std::string {
	constexpr const char* Keys[] { "CurveVanilla", "CurveNone", "CurveLinear", "CurveExponential", "CurveEase" };
	return app::Text.Get(Keys[static_cast<size_t>(curve)]);
}

// A change of one end of the falloff moves the other one out of its way.
void KeepOrder(xp::GapSide& side, const xp::GapSide& before) {
	if (side.shape.start != before.shape.start) side.end = std::max(side.end, side.shape.start);
	else if (side.end != before.end) side.shape.start = std::min(side.shape.start, side.end);
}

auto SideOf(settings::Values& cfg) -> xp::GapSide& { return Higher ? cfg.gaps.higher : cfg.gaps.lower; }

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
		Multiplier.Show(true, app::Text.Get("MultiplierName"), cfg.extraTenths);
		LevelSummary.Set(Gui, CurveName(cfg.shape.curve));
		LowerSummary.Set(Gui, app::Text.Get("SummaryLower", { CurveName(cfg.gaps.lower.shape.curve) }));
		HigherSummary.Set(Gui, app::Text.Get("SummaryHigher", { CurveName(cfg.gaps.higher.shape.curve) }));
		Reset.SetEnabled(Gui, cfg.extraTenths != def.extraTenths);
	} else {
		LogKills.Set(Gui, cfg.logKills);
		Reset.SetEnabled(Gui, cfg.logKills != def.logKills);
	}
}

void RefreshLevel(const settings::Values& cfg) {
	const auto&           shape = cfg.shape;
	constexpr const char* Notes[] { "LevelNoteVanilla", "LevelNoteNone", "LevelNoteLinear", "LevelNoteExponential", "LevelNoteEase" };
	const int last = MaxLevel - 1; // the last level that still gains XP
	Level.Refresh(shape, nullptr, app::Text.Get(Notes[static_cast<size_t>(shape.curve)]), app::Text.Get("FalloffStartsAt"), app::Text.Get("KeptFrom", { LevelUp(last) }));
	LevelReset.SetEnabled(Gui, shape != settings::Values {}.shape);

	// The table starts where the XP starts to drop. Without a curve, that is where the game's table does.
	int first = shape.start;
	if (!IsShaped(shape.curve)) {
		for (first = 1; first < last; ++first) {
			if (const auto ratio = kills::VanillaRatio(Gui.context, Bank, first); ratio && *ratio < 1.0) break;
		}
		if (first >= last) first = 1;
	}
	LevelTable.title.Set(Gui, app::Text.Get("TableByLevel"));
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
	GapTable.title.Set(Gui, app::Text.Get("TableByMonster"));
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
	const auto&           side = Higher ? cfg.gaps.higher : cfg.gaps.lower;
	constexpr const char* Lower[] { "LowerNoteVanilla", "LowerNoteNone", "LowerNoteLinear", "LowerNoteExponential", "LowerNoteEase" };
	constexpr const char* Above[] { "HigherNoteVanilla", "HigherNoteNone", "HigherNoteLinear", "HigherNoteExponential", "HigherNoteEase" };
	Gap.Refresh(side.shape, &side.end, app::Text.Get((Higher ? Above : Lower)[static_cast<size_t>(side.shape.curve)]), app::Text.Get("FalloffStartsAtMonsters"), app::Text.Get("KeptWhereEnds"));
	const settings::Values def;
	GapReset.SetEnabled(Gui, side != (Higher ? def.gaps.higher : def.gaps.lower));
	RefreshGapTable(cfg.gaps);
}

void Refresh() {
	const auto cfg = app::ReadSettings();
	if (Shown == View::Main) RefreshMain(cfg);
	else if (Shown == View::Level) RefreshLevel(cfg);
	else RefreshGap(cfg);
}

void Opened(View view) {
	Shown    = view;
	ListOpen = false;
	Mouse.Reset();
	ReadGame();
}

void BindMain(ui::WidgetHandle panel) {
	Close.Bind(Gui, panel);
	(void)TabPictures.Make(); // only if it did not happen at startup
	(void)Borders.Make();
	Tabs.Bind(Gui, panel); // and the pages
	// Bind sets the label references as text, which the game shows as they are.
	Tabs.SetText(Gui, static_cast<size_t>(MainTab::Experience), app::Text.Get("TabXp"));
	Tabs.SetText(Gui, static_cast<size_t>(MainTab::Logs), app::Text.Get("TabLogs"));
	Multiplier.Bind(panel);
	EditLevel.Bind(Gui, panel);
	EditGap.Bind(Gui, panel);
	EditLevel.SetEnabled(Gui, true);
	EditGap.SetEnabled(Gui, true);
	LevelSummary.Bind(Gui, panel);
	LowerSummary.Bind(Gui, panel);
	HigherSummary.Bind(Gui, panel);
	LogKills.Bind(Gui, panel);
	Reset.Bind(Gui, panel);
	Opened(View::Main);
	Refresh();
}

void BindLevel(ui::WidgetHandle panel) {
	Opened(View::Level);
	LevelWindow.Bind(Gui, panel);
	for (auto* piece : { &LevelStone, &LevelBody, &LevelFoot }) piece->Bind(Gui, panel);
	LevelClose.Bind(Gui, panel);
	LevelBack.Bind(Gui, panel);
	LevelReset.Bind(Gui, panel);
	Level.start.range = { 1, MaxLevel - 1 };
	Level.Bind(panel);
	Level.Reformat();
	LevelTable.Bind(panel);
	Refresh();
}

void BindGap(ui::WidgetHandle panel) {
	Opened(View::Gap);
	GapWindow.Bind(Gui, panel);
	for (auto* piece : { &GapHead, &GapFoot }) piece->Bind(Gui, panel);
	GapClose.Bind(Gui, panel);
	GapBack.Bind(Gui, panel);
	GapReset.Bind(Gui, panel);
	(void)TabPictures.Make();
	(void)Borders.Make();
	SideTabs.Bind(Gui, panel);
	SideTabs.SetText(Gui, 0, app::Text.Get("SideLower"));
	SideTabs.SetText(Gui, 1, app::Text.Get("SideHigher"));
	SideTabs.Choose(Gui, Higher ? 1 : 0); // Edit starts at the lower side
	Gap.Bind(panel);
	GapTable.Bind(panel);
	Refresh();
}

auto BuildMain() -> std::string {
	ui::PanelLayout layout(Name, "Close", Frame);
	layout.Add(ui::Image("Frame", { Frame.x, Frame.y }, R"(PANEL\Waypoints\Waypoints_Base)"));
	layout.Add(ui::TextBox("Heading", { Frame.x + 91, Frame.y + 64, 972, 71 }, app::Text.Ref("Title"), ui::TitleStyle));
	layout.Add(Close.Json());
	layout.Add(Tabs.Json(TabPictures, { Borders.Image(ui::BorderStyle::Gold, "TabBorder", TabBorder) }));

	layout.Add(Tabs.PageJson(static_cast<size_t>(MainTab::Experience), {
	    ui::TextBox("MultiplierSection", { 0, 15, InnerWidth, 56 }, app::Text.Ref("SectionExperience"), Section),
	    Multiplier.Json(),
	    ui::TextBox("LevelRow", { 0, LevelRowY, InnerWidth, 56 }, app::Text.Ref("SectionLevel"), Section),
	    ui::TextBox("LevelSummary", { 16, LevelRowY + 74, InnerWidth - 300, 44 }, "", Small),
	    ui::TextBox("GapRow", { 0, GapRowY, InnerWidth, 56 }, app::Text.Ref("SectionGap"), Section),
	    ui::TextBox("LowerSummary", { 16, GapRowY + 64, InnerWidth - 300, 44 }, "", Small),
	    ui::TextBox("HigherSummary", { 16, GapRowY + 108, InnerWidth - 300, 44 }, "", Small),
	    EditLevel.Json(),
	    EditGap.Json(),
	}));
	layout.Add(Tabs.PageJson(static_cast<size_t>(MainTab::Logs),
	    {
	        ui::TextBox("LogsSection", { 0, 15, InnerWidth, 56 }, app::Text.Ref("SectionLogs"), Section),
	        LogKills.Json(),
	        ui::TextBox("LogKillsText", { 85, 85, InnerWidth - 85, 66 }, app::Text.Ref("LogKillsText")),
	        ui::TextBox("LogHint", { 0, 180, InnerWidth, 44 }, app::Text.Ref("LogHint"), Small),
	    }));

	layout.Add(Reset.Json());
	return layout.Json();
}

auto BuildLevel() -> std::string {
	ui::PanelLayout layout(LevelName, "Back", LevelFrame);
	layout.Add(LevelWindow.Json());
	for (const auto* piece : { &LevelStone, &LevelBody, &LevelFoot }) layout.Add(piece->Json());
	layout.Add(ui::TextBox("Heading", { LevelFrame.x + 91, LevelFrame.y + 30, 972, 71 }, app::Text.Ref("HeadingLevel"), ui::TitleStyle));
	layout.Add(LevelClose.Json());
	layout.Add(LevelBack.Json());
	LevelTable.Add(layout, LevelLayout);
	layout.Add(LevelReset.Json());
	layout.Add(Level.Json()); // after what its list covers
	return layout.Json();
}

auto BuildGap() -> std::string {
	ui::PanelLayout layout(GapName, "Back", GapFrame);
	layout.Add(GapWindow.Json());
	for (const auto* piece : { &GapHead, &GapFoot }) layout.Add(piece->Json());
	layout.Add(ui::TextBox("Heading", { GapFrame.x + 91, GapFrame.y + 30, 972, 71 }, app::Text.Ref("HeadingGap"), ui::TitleStyle));
	layout.Add(GapClose.Json());
	layout.Add(GapBack.Json());
	layout.Add(SideTabs.Json(TabPictures, { Borders.Image(ui::BorderStyle::Gold, "SideBorder", SideBorder) }));
	GapTable.Add(layout, GapLayout);
	layout.Add(GapReset.Json());
	layout.Add(Gap.Json()); // after what its list covers
	return layout.Json();
}

void SaveChanges() {
	if (std::exchange(Unsaved, false)) app::SaveSettings(Gui.context);
}

void CloseList() {
	Level.curve.Closed(Gui);
	Gap.curve.Closed(Gui);
	ListOpen = false;
}

void OnClosed() {
	CloseList();
	SaveChanges();
}

// Writes the settings if they changed.
auto Keep(settings::Values& cfg, const settings::Values& before) -> bool {
	if (cfg == before) return false;
	KeepOrder(cfg.gaps.lower, before.gaps.lower);
	KeepOrder(cfg.gaps.higher, before.gaps.higher);
	app::WriteSettings(cfg);
	Unsaved = true;
	return true;
}

void OnFrame() {
	Mouse.Update();
	Editor* editor = Shown == View::Level ? &Level : Shown == View::Gap ? &Gap : nullptr;
	if (editor != nullptr) {
		editor->curve.Update(Gui);
		if (const bool open = editor->curve.IsOpen(Gui); open != ListOpen) {
			ListOpen = open;
			Mouse.Reset(); // the click that chose a curve must not also move the slider below it
			if (!open) Refresh();
			return;
		}
		if (ListOpen) return;
	}

	auto       cfg    = app::ReadSettings();
	const auto before = cfg;
	if (Shown == View::Main && Tab() == MainTab::Experience) (void)Multiplier.slider.Drag(Gui, Mouse, cfg.extraTenths);
	else if (Shown == View::Level) Level.Drag(cfg.shape, nullptr);
	else if (Shown == View::Gap) Gap.Drag(SideOf(cfg).shape, &SideOf(cfg).end);
	if (Keep(cfg, before)) Refresh();
	if (!Mouse.Down()) SaveChanges();
}

// The mode that the dropdown of an editor has now.
void ReadCurve(const Editor& editor, xp::CurveShape& shape) {
	const int index = editor.curve.Selected(Gui).value_or(static_cast<int>(shape.curve));
	if (index >= 0 && index < static_cast<int>(settings::CurveKeys.size())) shape.curve = static_cast<xp::Curve>(index);
}

void OnSetting(std::string_view command) {
	auto                   cfg    = app::ReadSettings();
	const auto             before = cfg;
	const settings::Values def;
	if (Shown == View::Level && command == "LevelCurve") {
		ReadCurve(Level, cfg.shape);
	} else if (Shown == View::Gap && command == "GapCurve") {
		ReadCurve(Gap, SideOf(cfg).shape);
	} else if (ListOpen) {
		return; // a click on the list can reach the button below it
	} else if (Shown == View::Main) {
		if (command == "LogKills") cfg.logKills = !cfg.logKills;
		else if (command == "Reset" && Tab() == MainTab::Experience) cfg.extraTenths = def.extraTenths;
		else if (command == "Reset") cfg.logKills = def.logKills;
		else if (!Multiplier.slider.OnCommand(command, cfg.extraTenths)) return;
	} else if (Shown == View::Level) {
		if (command == "LevelReset") cfg.shape = def.shape;
		else if (!Level.OnCommand(command, cfg.shape, nullptr)) return;
	} else {
		if (command == "GapReset") SideOf(cfg) = Higher ? def.gaps.higher : def.gaps.lower;
		else if (!Gap.OnCommand(command, SideOf(cfg).shape, &SideOf(cfg).end)) return;
	}
	(void)Keep(cfg, before);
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
	if (ListOpen) CloseList();
	Higher = side == 1;
	Gap.Reformat(); // "below" and "above"
	Mouse.Reset();
}

// Commands that only change what is shown.
auto OnView(std::string_view command) -> bool {
	const auto show = [](View view) {
		CloseList();
		SaveChanges();
		Group.Show(static_cast<size_t>(view));
	};
	if (command == "EditLevel") {
		show(View::Level);
	} else if (command == "EditGap") {
		Higher = false;
		show(View::Gap);
	} else if (command == "Back") {
		show(View::Main);
	} else if (Tabs.OnCommand(Gui, command)) {
		Mouse.Reset();
	} else if (const auto side = SideTabs.OnCommand(Gui, command)) {
		ShowSide(*side);
	} else {
		return false;
	}
	return true;
}

}

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input) -> bool {
	Tabs.SetPanel(PageBox);
	Tabs.AddSprites(TabPictures);
	SideTabs.AddSprites(TabPictures);
	Borders.Add(ui::BorderStyle::Gold, TabBorder);
	Borders.Add(ui::BorderStyle::Gold, SideBorder);
	// Without these the tabs have no art, and Load() logs why.
	(void)TabPictures.Load(Gui.context, resources, app::PluginId);
	(void)Borders.Load(Gui.context, resources, app::PluginId);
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
	// If D2RLoader cannot read the art, the sub panels keep the stretched modal of the game.
	(void)LevelWindow.Load(Gui.context, resources, app::PluginId);
	(void)GapWindow.Load(Gui.context, resources, app::PluginId);
	for (auto* piece : { &LevelStone, &LevelBody, &LevelFoot, &GapHead, &GapFoot }) piece->Load(Gui.context, resources, app::PluginId);
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame });
}

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

auto __cdecl OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, app::PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	if (!Group.OnCommand(command) && !OnView(command)) OnSetting(command);
	Group.Update();
	return UiMessageAction::Consume;
}

}
