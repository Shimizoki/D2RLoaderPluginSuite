// The entry point of Character Profiles.
//   overlay   sparse settings over a TOML text
//   store     the files of the profiles
//   profiles  whose profile is in the settings files
//   panel     the window
#include "app.hpp"
#include "panel.hpp"
#include "profiles.hpp"

#include <d2rl_ui/settings_menu.hpp>

#include <D2RLPlugin/version.h>

#include <string>

namespace {

using namespace app;

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Character Profiles",
	.version     = PROFILES_VERSION,
	.author      = "Shimizoki",
	.description = "Own plugin settings for each character.",
	.flags       = D2RL::PluginFlags::Client,
};

auto Fail(const D2RL::PluginContext* context, const char* what) -> bool {
	context->LogError((std::string("Character Profiles could not start: ") + what).c_str());
	return false;
}

// At this event every plugin has loaded.
void __cdecl OnTablesLoaded(const D2RL::PluginContext* context, const D2RL::Lifecycle::DataTablesLoadedEvent*, void*) noexcept {
	try {
		if (profiles::Detect(context)) panel::Rebuild();
	} catch (...) {
		context->LogError("Character Profiles could not list the plugins.");
	}
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) return D2RL::Input::ActionResult::Ignored;
	return panel::Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return panel::Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
}

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;
	try {
		const D2RL::WidgetService*       widgets   = nullptr;
		const D2RL::ResourceService*     resources = nullptr;
		const D2RL::SharedEventService*  events    = nullptr;
		const D2RL::InputService*        input     = nullptr;
		const D2RL::LocalizationService* strings   = nullptr;
		const D2RL::LifecycleService*    lifecycle = nullptr;

		Check.Export(IsInGame, D2RL::CoreExports::CoreDllName, D2RL::CoreExports::IsInGameInfo.name);
		Check.Service(context, widgets, D2RL::WidgetServiceSetButtonFrameFieldEnd, "widget service");
		Check.Service(context, Panels, D2RL::PanelServiceClosePanelFieldEnd, "panel service");
		Check.Service(context, Threads, D2RL::ThreadServiceRunOnUiThreadAfterFieldEnd, "thread service");
		Check.Service(context, Units, D2RL::UnitServiceGetLocalPlayerFieldEnd, "unit service");
		Check.Service(context, resources, d2rl_validate::ResourceFields, "resource service");
		Check.Service(context, events, D2RL::SharedEventServiceRequiredSize, "event service");
		Check.Service(context, input, D2RL::InputServiceRequiredSize, "input service");
		Check.Service(context, lifecycle, D2RL::LifecycleServiceRequiredSize, "lifecycle service");
		Check.Service(context, Communication, D2RL::PluginCommunicationServiceForEachPluginFieldEnd, "plugin communication service");
		Check.OptionalService(context, strings, D2RL::LocalizationServiceRequiredSize, "This D2RLoader has no localization service.");
		if (!Check.Passed(context)) return false;

		Gui = { context, widgets, PluginId };
		if (!Gui.Usable()) return Fail(context, "widget functions.");
		if (!profiles::Register(context, lifecycle)) return Fail(context, "settings folders.");
		if (!Text.Load(context, resources, strings)) return Fail(context, "strings.");
		if (!panel::Register(resources, strings, input, events)) return Fail(context, "panel.");

		const D2RL::Lifecycle::DataTablesLoadedListener tables { .structSize = sizeof(tables), .callback = OnTablesLoaded };
		D2RL::Lifecycle::ListenerHandle                 listener {};
		if (lifecycle->registerDataTablesLoadedListener(context, &tables, &listener) != D2RL::Lifecycle::Result::Success) return Fail(context, "table listener.");

		// No key by default: the player can set one in D2RLoader Controls.
		const std::string                     actionKey = Text.Ref("Title"); // the at sign is needed
		const D2RL::Input::ActionRegistration action {
			.structSize       = D2RL::Input::ActionRegistrationSize,
			.logicalId        = "toggle-panel",
			.displayName      = "Character Profiles",
			.category         = "Shimizoki Suite",
			.defaultPrimary   = { .key = D2RL::Input::Key::None },
			.defaultSecondary = { .key = D2RL::Input::Key::None },
			.callback         = OnHotkey,
		};
		D2RL::Input::ActionRegistration named = action;
		named.displayNameKey                  = actionKey.c_str();
		D2RL::Input::ActionHandle handle      = D2RL::Input::InvalidHandle;
		if (input->registerAction(context, &named, &handle) != D2RL::Input::Result::Success) context->LogWarn("Could not register the hotkey. Use the console command profiles.");

		d2rl_ui::settings_menu::Start(context, [] { (void)panel::Reveal(); });
		return context->RegisterConsoleCommand("profiles", OnConsole, "Open or close the Character Profiles window.");
	} catch (...) {
		return Fail(context, "an error.");
	}
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { d2rl_ui::settings_menu::Stop(); }
