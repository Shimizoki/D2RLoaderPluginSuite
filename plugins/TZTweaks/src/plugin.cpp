// The entry point: D2RLoader calls the exports at the end of this file. It gets the services and connects the events.
//   game_data            the zones and levels from the files of the game
//   rotation             which terror zone is active
//   settings_panel       the main panel
//   allowed_zones_panel  the panel with the zones of the rotation
//   panels               connects both to the panel group of d2rl_ui
#include "app.hpp"
#include "game_data.hpp"
#include "panels.hpp"
#include "rotation.hpp"
#include "zones.hpp"

#include <string>

#include <d2rl_ui/settings_menu.hpp>

namespace {

using namespace app;

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Terror Zone Tweaks",
	.version     = TZ_VERSION,
	.author      = "Shimizoki",
	.description = "Choose the terror zone and the zones in the rotation from an in-game panel.",
	.flags       = D2RL::PluginFlags::Client,
};

auto Fail(const D2RL::PluginContext* context, const char* what) -> bool {
	context->LogError((std::string("Terror Zone Tweaks could not start: ") + what).c_str());
	return false;
}

// Runs after every check of the game files that found a change, on the UI thread.
void OnChecked(const D2RL::PluginContext* context) {
	game_data::Use();
	rotation::Load(context);
	if (!panels::UpdateLayouts()) context->LogError("Could not update the panels with the zones of the game.");
	Dirty = true;
	if (Check.Ok()) context->LogInfo((std::to_string(tz::Zones().size()) + " terror zones from desecratedzones.json. The game changes the zone every " + std::to_string(tz::Data().minutes) + " minutes.").c_str());
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) {
		return D2RL::Input::ActionResult::Ignored;
	}
	return panels::Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return panels::Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
}

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;

	const D2RL::WidgetService*       widgets   = nullptr;
	const D2RL::ResourceService*     resources = nullptr;
	const D2RL::SharedEventService*  events    = nullptr;
	const D2RL::InputService*        input     = nullptr;
	const D2RL::NetworkService*      network   = nullptr;
	const D2RL::LifecycleService*    lifecycle = nullptr;
	const D2RL::LocalizationService* strings   = nullptr;

	Check.Export(IsInGame, D2RL::CoreExports::CoreDllName, D2RL::CoreExports::IsInGameInfo.name);
	Check.Export(Execute, D2RL::CoreExports::CoreDllName, D2RL::CoreExports::ExecuteConsoleCommandInfo.name);
	Check.Service(context, widgets, D2RL::WidgetServiceSetButtonFrameFieldEnd, "widget service");
	Check.Service(context, Panels, D2RL::PanelServiceClosePanelFieldEnd, "panel service");
	Check.Service(context, Threads, D2RL::ThreadServiceRunOnUiThreadAfterFieldEnd, "thread service");
	Check.Service(context, resources, d2rl_validate::ResourceFields, "resource service");
	Check.Service(context, events, D2RL::SharedEventServiceRequiredSize, "event service");
	Check.Service(context, input, D2RL::InputServiceRequiredSize, "input service");
	Check.Service(context, network, D2RL::NetworkServiceUnobserveServerCommandsFieldEnd, "network service");
	Check.Service(context, lifecycle, D2RL::LifecycleServiceRequiredSize, "lifecycle service");
	Check.OptionalService(context, Units, D2RL::UnitServiceRequiredSize, "This D2RLoader has no unit service, so the expected levels are not shown.");
	Check.OptionalService(context, strings, D2RL::LocalizationServiceRequiredSize, "This D2RLoader has no localization service, so the text that the plugin sets is in English.");
	if (!Check.Passed(context)) return false;

	Gui = { context, widgets, PluginId };
	if (!Gui.Usable()) return Fail(context, "widget functions.");
	game_data::AddFiles();
	if (!Check.Watch(context, { lifecycle, Threads, resources }, IsInGame, OnChecked)) return Fail(context, "table listener.");

	if (!Text.Load(context, resources, strings)) return Fail(context, "strings.");
	if (!panels::Register(resources, strings, input)) return Fail(context, "panels.");

	const D2RL::SharedEvents::UiMessageListener listener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = panels::OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle listenerHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &listener, &listenerHandle) != D2RL::SharedEvents::Result::Success) return Fail(context, "button listener.");

	const D2RL::Network::ServerCommandObserverRegistration observer {
		.structSize = D2RL::Network::ServerCommandObserverRegistrationSize,
		.opcodes    = D2RL::ServerCommands::MakeOpcodeMask(rotation::DesecrateOpcode),
		.callback   = rotation::OnServerCommand,
	};
	D2RL::Network::ServerCommandObserverHandle observerHandle = D2RL::Network::InvalidServerCommandObserverHandle;
	if (network->observeServerCommands(context, &observer, &observerHandle) != D2RL::Network::Result::Success) return Fail(context, "terror zone observer.");

	for (const auto kind : { D2RL::Lifecycle::GameplayEventKind::LocalPlayerReady, D2RL::Lifecycle::GameplayEventKind::GameLeft }) {
		const D2RL::Lifecycle::GameplayEventListener gameplay {
			.structSize = D2RL::Lifecycle::GameplayEventListenerSize,
			.kind       = kind,
			.callback   = rotation::OnGameplay,
		};
		D2RL::Lifecycle::ListenerHandle handle = D2RL::Lifecycle::InvalidHandle;
		if (lifecycle->registerGameplayEventListener(context, &gameplay, &handle) != D2RL::Lifecycle::Result::Success) return Fail(context, "game listener.");
	}

	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "Terror Zone Tweaks",
		.category         = "Shimizoki Suite",
		.defaultPrimary   = { .key = D2RL::Input::Key::J },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
	};
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	const std::string                     actionKey = Text.Ref("Title"); // the at sign is needed
	D2RL::Input::ActionRegistration       named     = action;
	named.displayNameKey                            = actionKey.c_str();
	if (input->registerAction(context, &named, &actionHandle) != D2RL::Input::Result::Success) {
		context->LogWarn("Could not register the hotkey. Use the console command tztweaks.");
	}

	context->LogInfo("Terror Zone Tweaks loaded.");
	d2rl_ui::settings_menu::Start(context, [] { (void)panels::Reveal(); });
	return context->RegisterConsoleCommand("tztweaks", OnConsole, "Open or close the Terror Zone Tweaks panel.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { d2rl_ui::settings_menu::Stop(); }
