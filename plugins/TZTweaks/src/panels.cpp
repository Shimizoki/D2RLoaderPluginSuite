#include "panels.hpp"

#include "allowed_zones_panel.hpp"
#include "rotation.hpp"
#include "settings_panel.hpp"

#include <d2rl_ui/panel_group.hpp>

#include <cstring>
#include <string_view>

namespace panels {

namespace {

using app::Gui;

constexpr size_t SettingsView = 0;
constexpr size_t ZonesView    = 1;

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
	    },
	    {
	        .id      = allowed_zones_panel::Id,
	        .name    = allowed_zones_panel::Name,
	        .path    = allowed_zones_panel::Path,
	        .layout  = allowed_zones_panel::BuildLayout,
	        .bind    = [](ui::WidgetHandle panel, bool) { allowed_zones_panel::Bind(Gui.context, panel); },
	        .refresh = [] { allowed_zones_panel::Refresh(Gui.context); },
	        .frame   = {},
	        .closed  = {},
	    },
	},
	{
	    .has     = settings_panel::HasChanges,
	    .apply   = [] { settings_panel::ApplyChanges(Gui.context); },
	    .discard = settings_panel::DiscardChanges,
	    .ask     = settings_panel::AskInStatus,
	},
	app::Dirty,
};

}

auto Register(const D2RL::ResourceService* resources, const D2RL::LocalizationService* strings) -> bool {
	// If D2RLoader cannot read the art, the panels keep the stretched modal of the game.
	settings_panel::Load(Gui.context, resources);
	allowed_zones_panel::Load(Gui.context, resources);
	return Group.Register(Gui, { .panels = app::Panels, .threads = app::Threads, .resources = resources, .strings = strings, .inGame = app::IsInGame });
}

auto UpdateLayouts() -> bool { return Group.UpdateLayouts(); }

auto Toggle() -> bool { return Group.Toggle(); }
auto Reveal() -> bool { return Group.Reveal(); }

auto __cdecl OnUiMessage(const D2RL::PluginContext* context, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	using D2RL::SharedEvents::UiMessageAction;
	if (event->target == nullptr || event->command == nullptr || std::strcmp(event->target, app::PluginId) != 0) return UiMessageAction::Continue;

	const std::string_view command = event->command;
	if (command == "OpenList") {
		(void)settings_panel::HasChanges(Group.IsOpen(SettingsView)); // reads the dropdown before the panel closes
		Group.Show(ZonesView);
	} else if (command == "Back") {
		Group.Show(SettingsView);
	} else if (!Group.OnCommand(command) && !settings_panel::OnCommand(context, command)) {
		(void)allowed_zones_panel::OnCommand(context, command);
	}
	rotation::Wake(context);
	Group.Update();
	return UiMessageAction::Consume;
}

}
