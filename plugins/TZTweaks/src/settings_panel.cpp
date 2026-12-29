#include "settings_panel.hpp"

#include "rotation.hpp"
#include "zones.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/form.hpp>
#include <d2rl_ui/scroll_input.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace settings_panel {

namespace {

using app::Gui;
namespace form = d2rl_ui::form;

auto CapText(int value) -> std::string { return value > 0 ? std::to_string(value) : app::Text.Get("GameDefault"); }
auto LengthText(int value) -> std::string { return value > 0 ? app::Text.Get("Minutes", { std::to_string(value) }) : app::Text.Get("GameDefault"); }

auto ZoneNames() -> std::vector<std::string> {
	std::vector<std::string> names;
	for (size_t i = 0; i < tz::Zones().size(); ++i) names.push_back(rotation::ZoneName(static_cast<int>(i)));
	if (names.empty()) names.push_back(app::Text.Get("NotAvailable"));
	return names;
}

// The titled modal, with the close button in the top right slot and the zone list button right beside it. The dropdown is
// in the last row, because its list opens below it.
constexpr auto          WindowSpec = ui::shell::Dialog(1'805, 747);
constexpr ui::Box       Content    = ui::shell::PlacesOf(WindowSpec, false).body;
constexpr ui::Box       Rows { Content.x, Content.y, Content.width, 344 }; // four rows
constexpr form::Metrics Compact { 86, 24 };
constexpr int           StatusY = 112;
constexpr int     ButtonsY = Content.y + Content.height - ui::OptionsButton.height;

// The Options menu has its three buttons in columns of 500 units.
constexpr auto ButtonAt(int column) -> ui::Position { return { -750 + column * 500 + (500 - ui::OptionsButton.width) / 2, ButtonsY }; }

ui::PanelShell   Shell { Name, WindowSpec, { .title = app::Text.Ref("Title"), .actions = 1, .defaultWidget = "TZ_Zone" } };
ui::SquareButton OpenList { "OpenList", Shell.ActionSlot(0), { R"(PANEL\Waypoints\terror_zone_icon)", { 19, 16, 0.51F }, 1, 1, 0 }, app::Text.Ref("AllowedZones") };
ui::Label        Status { "Status" };
ui::Button       Apply { "Apply", "@d2r:SettingsChangedConfirmationApply", ButtonAt(0) };
ui::Button       Default { "Default", "@d2r:CfgDefault", ButtonAt(1) };
ui::Button       Discard { "Discard", "@d2r:SettingsChangedConfirmationDiscard", ButtonAt(2) };

ui::Draft<tz::Choice> Choices;             // what the panel shows, before Apply
ui::Mouse             Mouse;
ui::ScrollInput       Scrolling; // only to hold the wheel back; this panel has no list

// A row for a member of the choice that the panel shows.
auto Flag(bool tz::Choice::* member) -> form::Bool {
	return { [member] { return Choices.edit.*member; }, [member](bool value) { Choices.edit.*member = value; } };
}
auto Number(int tz::Choice::* member) -> form::Int {
	return { [member] { return Choices.edit.*member; }, [member](int value) { Choices.edit.*member = value; } };
}

// The dropdown is in the last row, because its list opens below it. BuildLayout sets its items.
form::Form Page { "TZ", Rows, {
    form::Toggle("Force", "ForceZone", Flag(&tz::Choice::force)),
    form::Slider("Cap", "LevelCap", { tz::CapScale.min, tz::CapScale.max, 0 }, CapText, Number(&tz::Choice::cap)).Tooltip("CapTooltip").ValueWidth(280),
    form::Slider("Length", "ZoneLength", { tz::LengthScale.min, tz::LengthScale.max, 0 }, LengthText, Number(&tz::Choice::minutes)).Tooltip("LengthTooltip").ValueWidth(280),
    form::Select("Zone", "Zone", {}, Number(&tz::Choice::zone)),
}, Compact };
bool                  Asking   = false;
bool                  OverList = false;    // the mouse is on the open dropdown list

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input) {
	Shell.Load(context, resources, app::PluginId, Scrolling);
	if (!Scrolling.Listen(context, input, Gui.widgets)) context->LogInfo("This D2RLoader cannot keep the mouse wheel on the settings panel.");
	Page.Load(context, resources, app::PluginId);
}

auto BuildLayout() -> std::string {
	Page.Localize(app::Text);
	Page.SetItems("Zone", ZoneNames());
	ui::PanelLayout layout = Shell.Layout();
	layout.Add(OpenList.Json());

	layout.Add(ui::TextBox("Status", { Content.x, StatusY, Content.width, 48 }, "", { "$FontColorWhite", "$MediumFontSize", "center" }));
	for (const auto* button : { &Apply, &Default, &Discard }) layout.Add(button->Json());
	layout.Add(Page.Json()); // last, so the zone list is above the rest
	return layout.Json();
}

void Bind(const D2RL::PluginContext*, ui::WidgetHandle panel, bool keepDraft) {
	Shell.Bind(Gui, panel);
	OpenList.Bind(Gui, panel);
	Status.Bind(Gui, panel);
	for (auto* button : { &Apply, &Default, &Discard }) button->Bind(Gui, panel);

	if (!keepDraft) {
		const auto  now      = rotation::Read();
		const auto& settings = now.settings;
		Choices.Load({ settings.enabled, now.active >= 0 ? now.active : std::max(settings.zone, 0), settings.maxLevel, settings.minutes });
	}
	Page.Bind(Gui, panel);
	OverList = false;
	Mouse.Reset();
	Refresh();
}

void Refresh() {
	const auto now = rotation::Read();
	// During a change the old zone is still active for a moment, so do not follow it then.
	if (now.active >= 0 && !now.changing) {
		tz::FollowZone(Choices.saved, Choices.edit, now.active);
	}

	const bool works   = now.problem.empty();
	const bool changed = works && Choices.Changed();
	if (!changed) Asking = false;
	Status.Set(Gui, Asking ? app::Text.Get("ApplyOrDiscard") : changed ? app::Text.Get("PressApply") : now.status);
	Apply.SetEnabled(Gui, changed, !OverList);
	Default.SetEnabled(Gui, works && !(Choices.edit == tz::DefaultChoice(Choices.edit, now.allowedNative)), !OverList);
	Discard.SetEnabled(Gui, changed, !OverList);
	Page.Refresh(Gui);
}

void OnClosed() {
	Shell.Closed();
	Page.Closed(Gui);
}

void OnFrame() {
	Mouse.Update();
	const bool over = Page.MouseOnList(Gui, Mouse);
	if (std::exchange(OverList, over) != over) app::Dirty = true;
	if (ui::ConfirmPopup::IsOpen(Gui)) return;
	if (Page.Frame(Gui, Mouse)) app::Dirty = true;
}

auto OnCommand(const D2RL::PluginContext* context, std::string_view command) -> bool {
	if (command == "Apply") {
		ApplyChanges(context);
	} else if (command == "Default") {
		// The game's own behavior. The player must still press Apply.
		Choices.edit = tz::DefaultChoice(Choices.edit, rotation::Read().allowedNative);
	} else if (command == "Discard") {
		DiscardChanges(true);
	} else {
		return Page.OnCommand(Gui, command);
	}
	return true;
}

auto HasChanges(bool) -> bool {
	return rotation::Read().problem.empty() && Choices.Changed();
}

void ApplyChanges(const D2RL::PluginContext* context) {
	rotation::Choose(Choices.edit);
	Choices.Apply();
	rotation::Save(context);
}

void DiscardChanges(bool open) {
	Choices.Discard();
	if (open) Page.Refresh(Gui);
}

void AskInStatus(bool on) { Asking = on; }

}
