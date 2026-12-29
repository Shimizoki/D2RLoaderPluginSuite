// Loading screens of D2R advance once per frame, so VSync makes them longer. While one is up, this presents without
// waiting for the display. In play the game's own VSync setting stays in force.
#include "loading.hpp"
#include "present.hpp"

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/version.h>

#include <windows.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

constexpr D2RL::PluginInfo Info {
	.infoSize    = D2RL::PluginInfoSize,
	.abiVersion  = D2RL_PLUGIN_ABI_VERSION,
	.id          = "shimizoki-fast-load",
	.name        = "Fast Load",
	.version     = "0.1.0",
	.author      = "Shimizoki",
	.description = "Turns VSync off while a loading screen shows.",
	.flags       = D2RL::PluginFlags::Client,
};

fastload::Loading        Screen;
fastload::present::Counts AtBegin;
std::filesystem::path     LogFile;
std::uint64_t             PanelOpened = 0; // when the game last opened a panel

// Its own file: the info lines of a plugin do not show up in d2rloader.log.
void Write(const std::string& line) noexcept {
	try {
		if (!LogFile.empty()) std::ofstream(LogFile, std::ios::app) << line << '\n';
	} catch (...) {
	}
}

auto OpenLog(const D2RL::PluginContext* context) -> std::filesystem::path {
	wchar_t     folder[1024] {};
	uint32_t    needed = 0;
	const auto* api    = context->GetApi();
	if (api == nullptr || api->apiSize < D2RL::PluginApiGetStoragePathFieldEnd || api->getStoragePath == nullptr) return {};
	if (api->getStoragePath(context, D2RL::Storage::Kind::PluginData, folder, static_cast<uint32_t>(std::size(folder)), &needed) != D2RL::Storage::Result::Success) return {};
	std::error_code             error;
	const std::filesystem::path directory = folder;
	std::filesystem::create_directories(directory, error);
	std::filesystem::remove(directory / "fast-load.log", error); // of the run before
	return directory / "fast-load.log";
}

auto Skip() noexcept -> bool { return Screen.Active(GetTickCount64()); }

void Begin(std::uint64_t ignoreMs = fastload::Loading::MinMs) noexcept {
	const auto now = GetTickCount64();
	if (!Screen.Active(now)) AtBegin = fastload::present::Read();
	Screen.Begin(now, ignoreMs);
}

// One line per load, to see that it works.
void End() noexcept {
	std::uint64_t lasted = 0;
	if (!Screen.End(GetTickCount64(), lasted)) return;
	const auto now = fastload::present::Read();
	try {
		Write(std::to_string(lasted) + " ms, " + std::to_string(now.presents - AtBegin.presents) + " frames, " + std::to_string(now.skipped - AtBegin.skipped)
		      + " without VSync, " + std::to_string(now.torn - AtBegin.torn) + " with tearing. The game asked for interval " + std::to_string(now.lastAsked) + ", swap chain flags "
		      + std::to_string(now.chainFlags) + ", " + std::to_string(now.buffers) + " buffers, " + (now.exclusive ? "exclusive" : "not exclusive") + " fullscreen.");
	} catch (...) {
	}
}

auto Is(const char* text, const char* what) noexcept -> bool { return text != nullptr && std::strcmp(text, what) == 0; }

auto __cdecl OnUiMessage(const D2RL::PluginContext*, const D2RL::SharedEvents::UiMessageEvent* event, void*) noexcept -> D2RL::SharedEvents::UiMessageAction {
	if ((Is(event->target, "Waypoints") && Is(event->command, "SelectWaypoint")) || (Is(event->target, "CharacterSelect") && Is(event->command, "LoadCharacter"))) Begin();
	else if (Is(event->target, "PanelManager") && Is(event->command, "UnloadPanel")) End();
	else if (Is(event->target, "PanelManager") && Is(event->command, "OpenPanel")) PanelOpened = GetTickCount64();
	return D2RL::SharedEvents::UiMessageAction::Continue;
}

// Portals and the town NPCs change the act without one of the messages above. A portal within an act only shows as a
// new level right after the game opened a panel (the loading screen). Walking into a new level opens none.
void __cdecl OnGameplay(const D2RL::PluginContext*, const D2RL::Lifecycle::GameplayEvent* event, void*) noexcept {
	if (event->kind == D2RL::Lifecycle::GameplayEventKind::GameLeft) Screen.Cancel();
	else if (event->previousValue < 0) return; // the first act and level of a game are part of joining it
	else if (event->kind == D2RL::Lifecycle::GameplayEventKind::ActChanged) Begin();
	else if (GetTickCount64() - PanelOpened <= 300) Begin(0); // the screen is up already, so its unload can come at once
}

}

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept -> const D2RL::PluginInfo* {
	return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept -> bool {
	if (context == nullptr) return false;
	const D2RL::LifecycleService*   lifecycle = nullptr;
	const D2RL::SharedEventService* events    = nullptr;
	if (context->QueryService(&lifecycle) != D2RL::ServiceQueryResult::Success || context->QueryService(&events) != D2RL::ServiceQueryResult::Success) {
		context->LogError("Fast Load could not start: a D2RLoader service is missing.");
		return false;
	}

	using Kind = D2RL::Lifecycle::GameplayEventKind;
	for (const Kind kind : { Kind::ActChanged, Kind::LevelChanged, Kind::GameLeft }) {
		const D2RL::Lifecycle::GameplayEventListener listener {
			.structSize = D2RL::Lifecycle::GameplayEventListenerSize,
			.kind       = kind,
			.callback   = OnGameplay,
		};
		D2RL::Lifecycle::ListenerHandle handle {};
		if (lifecycle->registerGameplayEventListener(context, &listener, &handle) != D2RL::Lifecycle::Result::Success) {
			context->LogError("Fast Load could not start: no game event listener.");
			return false;
		}
	}

	const D2RL::SharedEvents::UiMessageListener messages {
		.structSize = D2RL::SharedEvents::UiMessageListenerSize,
		.callback   = OnUiMessage,
	};
	D2RL::SharedEvents::ListenerHandle messageHandle = D2RL::SharedEvents::InvalidHandle;
	if (events->registerUiMessageListener(context, &messages, &messageHandle) != D2RL::SharedEvents::Result::Success) {
		context->LogError("Fast Load could not start: no UI message listener.");
		return false;
	}

	if (!fastload::present::Install(Skip)) {
		context->LogError("Fast Load could not start: the present methods of the swap chain could not be patched.");
		return false;
	}
	try {
		LogFile = OpenLog(context);
	} catch (...) {
	}
	Write("Fast Load is on.");
	return true;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept { fastload::present::Remove(); }
