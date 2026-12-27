#include "settings_panel.hpp"

#include "rotation.hpp"
#include "zones.hpp"

#include <d2rl_ui/d2rl_ui.hpp>
#include <d2rl_ui/window.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace settings_panel {

namespace {

using app::Gui;

constexpr char CapTooltip[]    = "The highest monster level in the zone that you\nchoose here, in every difficulty. The right end\nkeeps the game's own limit.";
constexpr char LengthTooltip[] = "The time until the terror zone changes.\nThe right end keeps the game's own rotation.";

auto CapText(int value) -> std::string { return value > 0 ? std::to_string(value) : "Game default"; }
auto LengthText(int value) -> std::string { return value > 0 ? std::to_string(value) + " min" : "Game default"; }

auto ZoneNames() -> std::vector<std::string> {
	std::vector<std::string> names;
	for (const auto& zone : tz::Zones()) names.emplace_back(zone.name);
	if (names.empty()) names.emplace_back("Not available");
	return names;
}

// The titled modal, with the close button in the top right slot and the zone list button right beside it. The dropdown is
// in the last row, because its list opens below it.
constexpr ui::Box               Frame { -903, -373, 1'805, 747 };
constexpr const ui::FrameStyle& Style      = ui::frames::ModalXlOneSlot;
constexpr int                   CloseSlot  = Frame.width - Style.mount.x;
constexpr int                   ListSlot   = CloseSlot - Style.mount.beside;
constexpr int     LabelsX  = -725;
constexpr int     ControlX = 80;
constexpr int     ForceY   = -218;
constexpr int     CapY     = -132;
constexpr int     LengthY  = -52;
constexpr int     ZoneY    = 28;
constexpr int     ButtonsY = 196;

// The Options menu has its three buttons in columns of 500 units.
constexpr auto ButtonAt(int column) -> ui::Position { return { -750 + column * 500 + (500 - ui::OptionsButton.width) / 2, ButtonsY }; }

ui::WindowImage  Window { "Frame", Frame, Style, 1, { ListSlot } };
ui::CloseButton  Close { "Close", ui::SlotButton(Frame, Style, CloseSlot) };
ui::SquareButton OpenList { "OpenList", ui::SlotButton(Frame, Style, ListSlot), { R"(PANEL\Waypoints\terror_zone_icon)", { 19, 16, 0.51F }, 1, 1, 0 }, "Allowed Zones" };
ui::Checkbox     Force { "Force", ControlX + (ui::slider::Width - ui::Checkbox::Size) / 2, ForceY };
ui::Slider       Cap { "Cap", { ControlX, CapY }, { tz::CapScale.min, tz::CapScale.max, 0 }, CapText, CapTooltip };
ui::Slider       Length { "Length", { ControlX, LengthY }, { tz::LengthScale.min, tz::LengthScale.max, 0 }, LengthText, LengthTooltip };
ui::Dropdown     Zone { "Zone", ControlX - 3, ZoneY, {} }; // BuildLayout sets the items
ui::Label        Status { "Status" };
ui::Button       Apply { "Apply", "@d2r:SettingsChangedConfirmationApply", ButtonAt(0) };
ui::Button       Default { "Default", "@d2r:CfgDefault", ButtonAt(1) };
ui::Button       Discard { "Discard", "@d2r:SettingsChangedConfirmationDiscard", ButtonAt(2) };

ui::Draft<tz::Choice> Choices;             // what the panel shows, before Apply
ui::Mouse             Mouse;
bool                  Asking   = false;
bool                  OverList = false;    // the mouse is on the open dropdown list

// Reads the selected zone, which D2R keeps in the dropdown.
void ReadZone() {
	if (const auto zone = Zone.Selected(Gui)) Choices.edit.zone = *zone;
}

void ShowZone() { (void)Zone.Select(Gui, Choices.edit.zone); }

}

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) { (void)Window.Load(context, resources, app::PluginId); }

auto BuildLayout() -> std::string {
	Zone.SetItems(ZoneNames());
	ui::PanelLayout layout(Name, "Zone", Frame);
	layout.Add(Window.Json());
	layout.Add(ui::TextBox("Heading", { Frame.x + 150, Frame.y + 33, Frame.width - 300, 64 }, "Terror Zone Tweaks", ui::TitleStyle));
	layout.Add(Close.Json());
	layout.Add(OpenList.Json());

	const auto label = [&](const char* name, int y, int height, const char* text) { layout.Add(ui::TextBox(name, { LabelsX, y, 440, height }, text)); };
	label("ForceLabel", ForceY, ui::Checkbox::Size, "Force zone");
	label("CapLabel", CapY, ui::slider::Height, "Level cap");
	label("LengthLabel", LengthY, ui::slider::Height, "Zone length");
	label("ZoneLabel", ZoneY, ui::Dropdown::Height, "Zone");
	layout.Add(Force.Json());
	layout.Add(Cap.Json());
	layout.Add(Length.Json());
	layout.Add(Zone.Json());
	layout.Add(ui::TextBox("Status", { Frame.x + 70, ZoneY + 84, Frame.width - 140, 48 }, "", { "$FontColorWhite", "$MediumFontSize", "center" }));
	for (const auto* button : { &Apply, &Default, &Discard }) layout.Add(button->Json());
	return layout.Json();
}

void Bind(const D2RL::PluginContext* context, ui::WidgetHandle panel, bool keepDraft) {
	Window.Bind(Gui, panel);
	Close.Bind(Gui, panel);
	OpenList.Bind(Gui, panel);
	Force.Bind(Gui, panel);
	Cap.Bind(Gui, panel);
	Length.Bind(Gui, panel);
	Zone.Bind(Gui, panel);
	Status.Bind(Gui, panel);
	for (auto* button : { &Apply, &Default, &Discard }) button->Bind(Gui, panel);

	if (!keepDraft) {
		const auto  now      = rotation::Read();
		const auto& settings = now.settings;
		Choices.Load({ settings.enabled, now.active >= 0 ? now.active : std::max(settings.zone, 0), settings.maxLevel, settings.minutes });
	}
	if (!Zone.Select(Gui, Choices.edit.zone)) context->LogWarn("Could not select the active zone.");
	OverList = false;
	Mouse.Reset();
	Refresh();
}

void Refresh() {
	const auto now = rotation::Read();
	ReadZone();
	// During a change the old zone is still active for a moment, so do not follow it then.
	if (now.active >= 0 && !now.changing) {
		tz::FollowZone(Choices.saved, Choices.edit, now.active);
		ShowZone();
	}

	const bool works   = now.problem.empty();
	const bool changed = works && Choices.Changed();
	if (!changed) Asking = false;
	Status.Set(Gui, Asking ? "Press Apply or Discard before you close this panel." : changed ? "Press Apply to use these changes." : now.status);
	Apply.SetEnabled(Gui, changed, !OverList);
	Default.SetEnabled(Gui, works && !(Choices.edit == tz::DefaultChoice(Choices.edit, now.allowedNative)), !OverList);
	Discard.SetEnabled(Gui, changed, !OverList);
	Force.Set(Gui, Choices.edit.force);
	Cap.Set(Gui, Choices.edit.cap);
	Length.Set(Gui, Choices.edit.minutes);
}

void OnClosed() { Zone.Closed(Gui); }

void OnFrame() {
	Mouse.Update();
	Zone.Update(Gui);
	const bool over = Zone.MouseOnList(Gui, Mouse);
	if (std::exchange(OverList, over) != over) app::Dirty = true;
	if (over || ui::ConfirmPopup::IsOpen(Gui)) return;
	if (Cap.Drag(Gui, Mouse, Choices.edit.cap)) app::Dirty = true;
	if (Length.Drag(Gui, Mouse, Choices.edit.minutes)) app::Dirty = true;
}

auto OnCommand(const D2RL::PluginContext* context, std::string_view command) -> bool {
	if (command == "Force") {
		Choices.edit.force = !Choices.edit.force;
	} else if (command == "Apply") {
		ReadZone();
		ApplyChanges(context);
	} else if (command == "Default") {
		// The game's own behavior. The player must still press Apply.
		Choices.edit = tz::DefaultChoice(Choices.edit, rotation::Read().allowedNative);
		ShowZone();
	} else if (command == "Discard") {
		DiscardChanges(true);
	} else if (command != "Zone") { // a new zone needs only the refresh
		return Cap.OnCommand(command, Choices.edit.cap) || Length.OnCommand(command, Choices.edit.minutes);
	}
	return true;
}

auto HasChanges(bool open) -> bool {
	if (open) ReadZone();
	return rotation::Read().problem.empty() && Choices.Changed();
}

void ApplyChanges(const D2RL::PluginContext* context) {
	rotation::Choose(Choices.edit);
	Choices.Apply();
	rotation::Save(context);
}

void DiscardChanges(bool open) {
	Choices.Discard();
	if (open) ShowZone();
}

void AskInStatus(bool on) { Asking = on; }

}
