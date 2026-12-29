// The entry point: D2RLoader calls the exports at the end of this file. It gets the services and connects the events.
//   poi        what can move, and the settings
//   relocate   the function of the game that moves a unit
//   arrival    changes where players and portals come into a town
//   mover      follows the settings in the running game
//   poi_panel  the panel
#include "app.hpp"
#include "arrival.hpp"
#include "mover.hpp"
#include "poi_panel.hpp"

#include <string>

#include <d2rl_ui/settings_menu.hpp>

namespace {

using namespace app;

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Reposition POI",
	.version     = POI_VERSION,
	.author      = "Shimizoki",
	.description = "Move the NPCs, the portals and the player spawn of the towns from an in-game panel.",
	.flags       = D2RL::PluginFlags::Shared | D2RL::PluginFlags::NativeHooks, // the panel is on the client, the units are on the game host
};

auto Fail(const D2RL::PluginContext* context, const char* what) -> bool {
	context->LogError((std::string("Reposition POI could not start: ") + what).c_str());
	return false;
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) {
		return D2RL::Input::ActionResult::Ignored;
	}
	return poi_panel::Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return poi_panel::Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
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
	const D2RL::LocalizationService* strings   = nullptr;
	const D2RL::MutationService*     mutations = nullptr;

	Check.Export(IsInGame, D2RL::CoreExports::CoreDllName, D2RL::CoreExports::IsInGameInfo.name);
	Check.Service(context, widgets, D2RL::WidgetServiceSetButtonFrameFieldEnd, "widget service");
	Check.Service(context, Panels, D2RL::PanelServiceClosePanelFieldEnd, "panel service");
	Check.Service(context, Threads, D2RL::ThreadServiceRegisterHostFrameCallbackFieldEnd, "thread service");
	Check.Service(context, Units, D2RL::UnitServiceWithNativeUnitFieldEnd, "unit service");
	Check.Service(context, Functions, D2RL::GameFunctionServiceWrapMonsterAiFieldEnd, "game function service");
	Check.Service(context, resources, d2rl_validate::ResourceFields, "resource service");
	Check.Service(context, events, D2RL::SharedEventServiceRequiredSize, "event service");
	Check.Service(context, input, D2RL::InputServiceRequiredSize, "input service");
	Check.OptionalService(context, Encounters, D2RL::EncounterServiceRegisterMonsterSpawnedListenerFieldEnd, "This D2RLoader does not report new monsters, so NPCs can show at their old place for a moment.");
	Check.OptionalService(context, strings, D2RL::LocalizationServiceRequiredSize, "This D2RLoader has no localization service.");
	Check.OptionalService(context, mutations, D2RL::MutationServiceRevertTransactionFieldEnd, "This D2RLoader cannot wrap a function.");
	if (!Check.Passed(context)) return false;

	Gui = { context, widgets, PluginId };
	if (!Gui.Usable()) return Fail(context, "widget functions.");
	if (!mover::Register(context)) return Fail(context, "game callbacks.");
	if (!arrival::Register(context, mutations)) context->LogWarn("Reposition POI cannot move the portals and the player spawn in this version of the game.");
	if (!Text.Load(context, resources, strings)) return Fail(context, "strings.");
	if (!poi_panel::Register(resources, strings, input)) return Fail(context, "panel.");

	const D2RL::SharedEvents::UiMessageListener listener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = poi_panel::OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle listenerHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &listener, &listenerHandle) != D2RL::SharedEvents::Result::Success) return Fail(context, "button listener.");

	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "Reposition POI",
		.category         = "Shimizoki Suite",
		.defaultPrimary   = { .key = D2RL::Input::Key::K },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
	};
	const std::string                     actionKey = Text.Ref("Title"); // the at sign is needed
	D2RL::Input::ActionRegistration       named     = action;
	named.displayNameKey                            = actionKey.c_str();
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	if (input->registerAction(context, &named, &actionHandle) != D2RL::Input::Result::Success) {
		context->LogWarn("Could not register the hotkey. Use the console command poi.");
	}

	d2rl_ui::settings_menu::Start(context, [] { (void)poi_panel::Reveal(); });
	context->LogInfo("Reposition POI loaded.");
	return context->RegisterConsoleCommand("poi", OnConsole, "Open or close the Reposition POI panel.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { d2rl_ui::settings_menu::Stop(); }
