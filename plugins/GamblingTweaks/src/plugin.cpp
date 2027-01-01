// The entry point: D2RLoader calls the exports at the end of this file.
//   odds      the rules: quality, item level, price and the gamble pool
//   settings  TOML config
//   gamble    everything that changes gambling in the game
//   panel     in-game settings panel
#include "app.hpp"
#include "gamble.hpp"
#include "panel.hpp"

#include <d2rl_plugin/config_watch.hpp>
#include <d2rl_ui/settings_menu.hpp>

#include <windows.h>

#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <mutex>
#include <string>

namespace app {

namespace {
std::mutex       SettingsLock;
settings::Values CurrentSettings;
std::mutex       LogLock;
wchar_t          LogPath[1100] {};

// Starts an empty gambling.log in the plugin-data folder.
void OpenLog(const D2RL::PluginContext* context) {
	wchar_t     folder[1024] {};
	uint32_t    needed = 0;
	const auto* api    = context->GetApi();
	if (api == nullptr || api->apiSize < D2RL::PluginApiGetStoragePathFieldEnd || api->getStoragePath == nullptr) return;
	if (api->getStoragePath(context, D2RL::Storage::Kind::PluginData, folder, 1024, &needed) != D2RL::Storage::Result::Success) return;
	CreateDirectoryW(folder, nullptr);
	const std::scoped_lock lock(LogLock);
	swprintf_s(LogPath, L"%s\\gambling.log", folder);
	DeleteFileW(LogPath);
}
}

void Log(const char* format, ...) {
	const std::scoped_lock lock(LogLock);
	FILE*                  file = nullptr;
	if (LogPath[0] == 0 || _wfopen_s(&file, LogPath, L"a") != 0 || file == nullptr) return;
	va_list args;
	va_start(args, format);
	std::vfprintf(file, format, args);
	va_end(args);
	std::fputc('\n', file);
	std::fclose(file);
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
	.name        = "Gambling Tweaks",
	.version     = GAMBLE_VERSION,
	.author      = "Shimizoki",
	.description = "Gambling rarity, price, item level, sockets and more items, with an in-game panel.",
	.flags       = D2RL::PluginFlags::Shared | D2RL::PluginFlags::NativeHooks,
};

auto Fail(const D2RL::PluginContext* context, const char* what) -> bool {
	context->LogError((std::string("Gambling Tweaks could not start: ") + what).c_str());
	return false;
}

auto __cdecl OnHotkey(const D2RL::PluginContext*, const D2RL::Input::ActionEvent* event, void*) noexcept -> D2RL::Input::ActionResult {
	if (!D2RL::Input::HasActionEventField(event, D2RL::Input::ActionEventRequiredSize) || event->kind != D2RL::Input::ActionEventKind::Pressed) {
		return D2RL::Input::ActionResult::Ignored;
	}
	return gamble_panel::Toggle() ? D2RL::Input::ActionResult::Handled : D2RL::Input::ActionResult::Ignored;
}

auto __cdecl OnPanelConsole(D2R::Game::Client*, const D2RL::ConsoleCommandContext* command, void*) noexcept -> D2RL::ConsoleCommandResult {
	if (command == nullptr || command->plugin == nullptr) return D2RL::ConsoleCommandResult::Failed;
	return gamble_panel::Toggle() ? D2RL::ConsoleCommandResult::Handled : D2RL::ConsoleCommandResult::Failed;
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
	Check.Service(context, Threads, sizeof(D2RL::ThreadService), "thread service");
	Check.Service(context, Units, D2RL::UnitServiceToPlayerHandleFieldEnd, "unit service");
	Check.Service(context, app::Stats, D2RL::StatServiceRequiredSize, "stat service");
	Check.Service(context, Tables, sizeof(D2RL::DataTableService), "data table service");
	Check.Service(context, Items, sizeof(D2RL::ItemService), "item service");
	Check.Service(context, app::Inventory, sizeof(D2RL::InventoryService), "inventory service");
	Check.Service(context, app::Events, sizeof(D2RL::ItemInteractionService), "item interaction service");
	Check.Service(context, app::Lifecycle, D2RL::LifecycleServiceRequiredSize, "lifecycle service");
	Check.Service(context, resources, d2rl_validate::ResourceFields, "resource service");
	Check.Service(context, events, static_cast<uint32_t>(offsetof(D2RL::SharedEventService, unregisterItemTooltipEditListener) + sizeof(D2RL::SharedEvents::UnregisterItemTooltipEditListenerFn)), "event service");
	Check.Service(context, input, D2RL::InputServiceRequiredSize, "input service");
	Check.Service(context, app::Mutations, D2RL::MutationServiceRevertTransactionFieldEnd, "mutation service");
	Check.OptionalService(context, Rules, D2RL::GameRuleServiceGetGameRuleFieldEnd, "Magic Find uses the factors of the normal game.");
	Check.OptionalService(context, strings, D2RL::LocalizationServiceRequiredSize, "This D2RLoader has no localization service.");
	if (!Check.Passed(context)) return false;
	app::Strings = strings;
	app::Shared  = events;

	OpenLog(context);
	LoadSettings(context);
	d2rl_plugin::WatchConfig(context, [](const D2RL::PluginContext* context) {
		LoadSettings(context);
		Dirty = true;
	});

	Gui = { context, widgets, PluginId };
	if (!Gui.Usable()) return Fail(context, "widget functions.");
	if (!Text.Load(context, resources, strings)) return Fail(context, "strings.");
	if (!gamble_panel::Register(resources, strings, input, events)) return Fail(context, "panel.");

	if (!gamble::Register(context)) return Fail(context, "item listeners.");

	// No key by default: the player can set one in D2RLoader Controls.
	const D2RL::Input::ActionRegistration action {
		.structSize       = D2RL::Input::ActionRegistrationSize,
		.logicalId        = "toggle-panel",
		.displayName      = "Gambling Tweaks",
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
		context->LogWarn("Could not register the hotkey. Use the console command gamble.");
	}

	d2rl_ui::settings_menu::Start(context, [] { (void)gamble_panel::Reveal(); });
	context->LogInfo("Gambling Tweaks loaded.");
	return context->RegisterConsoleCommand("gamble", OnPanelConsole, "Open or close the Gambling Tweaks panel.");
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept {
	gamble::Unload();
	d2rl_ui::settings_menu::Stop();
}
