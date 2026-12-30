#include "panels.hpp"

#include "allowed_zones_panel.hpp"
#include "rotation.hpp"
#include "settings_panel.hpp"

#include <d2rl_ui/panel_group.hpp>

#include <string_view>

namespace panels {

namespace {

using app::Gui;

constexpr size_t SettingsView = 0;
constexpr size_t ZonesView    = 1;

void SettingsCommand(std::string_view command);
void ZonesCommand(std::string_view command);

ui::PanelGroup Group {
	{
	    {
	        .id      = settings_panel::Id,
	        .name    = settings_panel::Name,
	        .path    = settings_panel::Path,
	        .layout  = settings_panel::BuildLayout,
	        .bind    = [](ui::WidgetHandle panel, bool keepChanges) { settings_panel::Bind(Gui.context, panel, keepChanges); },
	        .refresh = settings_panel::Refresh,
	        .frame   = settings_panel::OnFrame,
	        .closed  = settings_panel::OnClosed,
	        .command = SettingsCommand,
	    },
	    {
	        .id      = allowed_zones_panel::Id,
	        .name    = allowed_zones_panel::Name,
	        .path    = allowed_zones_panel::Path,
	        .layout  = allowed_zones_panel::BuildLayout,
	        .bind    = [](ui::WidgetHandle panel, bool) { allowed_zones_panel::Bind(Gui.context, panel); },
	        .refresh = [] { allowed_zones_panel::Refresh(Gui.context); },
	        .frame   = allowed_zones_panel::OnFrame,
	        .closed  = allowed_zones_panel::OnClosed,
	        .command = ZonesCommand,
	    },
	},
	{
	    .has     = settings_panel::HasChanges,
	    .apply   =
	        [] {
		        settings_panel::ApplyChanges(Gui.context); // also from the popup, which no view gets
		        rotation::Wake(Gui.context);
	        },
	    .discard = settings_panel::DiscardChanges,
	    .ask     = settings_panel::AskInStatus,
	},
	app::Dirty,
};

// Every click can change what the rotation must do.
void SettingsCommand(std::string_view command) {
	if (command == "OpenList") Group.Show(ZonesView);
	else (void)settings_panel::OnCommand(Gui.context, command);
	rotation::Wake(Gui.context);
}

void ZonesCommand(std::string_view command) {
	if (command == "Back") Group.Show(SettingsView);
	else (void)allowed_zones_panel::OnCommand(Gui.context, command);
	rotation::Wake(Gui.context);
}

}

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings, const D2RL::InputService* input, const D2RL::SharedEventService* events) -> bool {
	// If D2RLoader cannot read the art, the panels keep the stretched modal of the game.
	settings_panel::Load(Gui.context, resources, input);
	allowed_zones_panel::Load(Gui.context, resources, input);
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame, .events = events });
}

auto UpdateLayouts() -> bool { return Group.UpdateLayouts(); }

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

}
