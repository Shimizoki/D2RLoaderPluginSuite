// The entry point: D2RLoader calls the exports at the end of this file.
//   math      the falloff curves and the factor for one kill
//   settings  TOML config
//   kills     changes the XP of a monster when it is killed
//   panel     in-game settings panel
#include "app.hpp"
#include "kills.hpp"
#include "panel.hpp"

#include <d2rl_ui/settings_menu.hpp>

#include <cstddef>
#include <mutex>
#include <string>

namespace app {

namespace {
std::mutex       SettingsLock;
settings::Values CurrentSettings;
}

auto ReadSettings() -> settings::Values {
	const std::scoped_lock lock(SettingsLock);
	return CurrentSettings;
}

void WriteSettings(const settings::Values& values) {
	const std::scoped_lock lock(SettingsLock);
	CurrentSettings = values;
}

void SaveSettings(const D2RL::PluginContext* context) {
	(void)context->WriteConfig(settings::Format(ReadSettings()).c_str());
}

void LoadSettings(const D2RL::PluginContext* context) {
	(void)context->EnsureConfig(settings::Format({}).c_str());
	uint32_t needed = 0;
	(void)context->ReadConfig(nullptr, 0, &needed);
	if (needed == 0) return;
	std::string text(needed, '\0');
	if (!context->ReadConfig(text.data(), needed, &needed)) return;
	if (!text.empty() && text.back() == '\0') text.pop_back();
	WriteSettings(settings::Parse(text));
}

}

namespace {

using namespace app;

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = PluginId,
	.name        = "Experience Tweaks",
	.version     = XP_VERSION,
	.author      = "Shimizoki",
	.description = "XP multiplier, level falloff curve and level difference penalty, with an in-game panel.",
	.flags       = D2RL::PluginFlags::Shared,
};

auto Fail(const D2RL::PluginContext* context, const char* what) -> bool {
	context->LogError((std::string("Experience Tweaks could not start: ") + what).c_str());
	return false;
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) {
		return D2RL::Input::ActionResult::Ignored;
	}
	return xp_panel::Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnPanelConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return xp_panel::Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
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

	Check.Export(IsInGame, D2RL::CoreExports::CoreDllName, D2RL::CoreExports::IsInGameInfo.name);
	Check.Service(context, widgets, D2RL::WidgetServiceSetButtonFrameFieldEnd, "widget service");
	Check.Service(context, Panels, D2RL::PanelServiceClosePanelFieldEnd, "panel service");
	Check.Service(context, Threads, D2RL::ThreadServiceRequiredSize, "thread service");
	Check.Service(context, Units, D2RL::UnitServiceGetLocalPlayerFieldEnd, "unit service");
	Check.Service(context, app::Stats, D2RL::StatServiceSetStatFieldEnd, "stat service");
	Check.Service(context, Tables, D2RL::DataTableServiceReadColumnFieldEnd, "data table service");
	Check.Service(context, Combat, D2RL::CombatServiceRegisterUnitKilledListenerFieldEnd, "combat service");
	Check.Service(context, resources, d2rl_validate::ResourceFields, "resource service");
	Check.Service(context, events, D2RL::SharedEventServiceRequiredSize, "event service");
	Check.Service(context, input, D2RL::InputServiceRequiredSize, "input service");
	Check.OptionalService(context, strings, D2RL::LocalizationServiceRequiredSize, "This D2RLoader has no localization service.");
	if (!Check.Passed(context)) return false;

	LoadSettings(context);

	Gui = { context, widgets, PluginId };
	if (!Gui.Usable()) return Fail(context, "widget functions.");
	if (!Text.Load(context, resources, strings)) return Fail(context, "strings.");
	if (!xp_panel::Register(resources, strings, input)) return Fail(context, "panel.");

	const D2RL::SharedEvents::UiMessageListener uiListener {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = xp_panel::OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle uiHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &uiListener, &uiHandle) != D2RL::SharedEvents::Result::Success) return Fail(context, "UI listener.");
	if (!kills::Register(context)) return Fail(context, "kill listener.");

	// No key by default: the player can set one in D2RLoader Controls.
	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "Experience Tweaks",
		.category         = "Shimizoki Suite",
		.defaultPrimary   = { .key = D2RL::Input::Key::None },
		.defaultSecondary = { .key = D2RL::Input::Key::None },
		.callback         = OnHotkey,
	};
	const std::string               actionKey = Text.Ref("Title"); // the at sign is needed
	D2RL::Input::ActionRegistration named     = action;
	named.displayNameKey                      = actionKey.c_str();
	D2RL::Input::ActionHandle actionHandle = D2RL::Input::InvalidHandle;
	if (input->registerAction(context, &named, &actionHandle) != D2RL::Input::Result::Success) {
		context->LogWarn("Could not register the hotkey. Use the console command xp.");
	}

	d2rl_ui::settings_menu::Start(context, [] { (void)xp_panel::Reveal(); });
	context->LogInfo("Experience Tweaks loaded.");
	return context->RegisterConsoleCommand("xp", OnPanelConsole, "Open or close the Experience Tweaks panel.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { d2rl_ui::settings_menu::Stop(); }
