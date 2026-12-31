// Tells a plugin that another program changed its settings file, such as Character Profiles or a text editor. The
// writes of the plugin itself are not reported.
//
//   d2rl_plugin::WatchConfig(context, [](const D2RL::PluginContext* context) { LoadSettings(context); });  // once, at load
//
// The callback runs on the UI thread, up to half a second after the change.
//
// A plugin that watches also publishes the service "config-hot-reload", so that other plugins can tell that it does.
// The service has no functions. Publishing it is a promise:
//
//   When another program changes <plugin id>.toml in the config folder, I apply it without a restart.
//
// A plugin without this library can do the same: after its listener is registered, publish a ConfigHotReload table
// under that name, with version 1. Add new fields only at the end of the table, and raise the version.
#pragma once

#include <D2RLPlugin/api.h>

#include <cstdint>

namespace d2rl_plugin {

inline constexpr char     ConfigHotReloadService[] = "config-hot-reload";
inline constexpr uint32_t ConfigHotReloadVersion   = 1;

// The table of the service. It has no functions: that it is there is the message.
struct ConfigHotReload {
	uint32_t serviceSize;
	uint32_t serviceVersion;
};

// Says that the plugin loads a changed settings file.
inline void PublishConfigHotReload(const D2RL::PluginContext* context) {
	static constexpr ConfigHotReload Table { sizeof(ConfigHotReload), ConfigHotReloadVersion };

	const D2RL::PluginCommunicationService* communication = nullptr;
	if (context->QueryService(&communication) == D2RL::ServiceQueryResult::Success && D2RL::HasPluginCommunicationServiceField(communication, D2RL::PluginCommunicationServiceRequiredSize)) {
		const D2RL::PluginCommunication::PublishServiceRequest request {
			.structSize     = D2RL::PluginCommunication::PublishServiceRequestSize,
			.name           = ConfigHotReloadService,
			.serviceVersion = ConfigHotReloadVersion,
			.tableSize      = sizeof(ConfigHotReload),
			.table          = &Table,
		};
		if (communication->publishService(context, &request) == D2RL::PluginCommunication::Result::Success) return;
	}
	context->LogWarn("Cannot tell other plugins that a changed settings file is loaded.");
}

using ConfigHotReloadFn = void (*)(const D2RL::PluginContext* context);

inline void WatchConfig(const D2RL::PluginContext* context, ConfigHotReloadFn reload) {
	static ConfigHotReloadFn Reload = nullptr; // one for each plugin
	Reload                       = reload;

	const auto* api = context->GetApi();
	if (D2RL::HasPluginApiField(api, D2RL::PluginApiRegisterConfigChangedListenerFieldEnd) && api->registerConfigChangedListener != nullptr) {
		const D2RL::Config::ConfigChangedListener listener {
			.structSize = D2RL::Config::ConfigChangedListenerSize,
			.callback   = [](const D2RL::PluginContext* context, const D2RL::Config::ConfigChangedEvent* event, void*) noexcept {
				if (event == nullptr || event->structSize < D2RL::Config::ConfigChangedEventSize || event->cause != D2RL::Config::ConfigChangedCause::External) return;
				try {
					Reload(context);
					context->LogInfo("Settings file changed on disk. Loaded it again.");
				} catch (...) {
					context->LogError("Could not load the changed settings file.");
				}
			},
		};
		D2RL::Config::ListenerHandle handle {};
		if (api->registerConfigChangedListener(context, &listener, &handle) == D2RL::Config::Result::Success) return PublishConfigHotReload(context);
	}
	context->LogWarn("Cannot watch the settings file, so changes from outside need a restart.");
}

}
