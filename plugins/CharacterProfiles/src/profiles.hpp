// Which plugins have settings for each character, and whose profile is in the settings files now.
// All of it runs on the UI thread.
#pragma once

#include <D2RLPlugin/api.h>

#include <cstddef>
#include <string>
#include <vector>

namespace profiles {

struct Plugin {
	std::string file; // the settings file in the config folder
	std::string name;
	bool        supported = false; // it publishes that it loads a changed settings file
	bool        managed   = false; // characters can have their own settings of it

	auto operator==(const Plugin&) const -> bool = default;
};

// Restores the normal settings if the game ended with a profile in place, and listens to the game.
auto Register(const D2RL::PluginContext* context, const D2RL::LifecycleService* lifecycle) -> bool;

// Lists the settings files and asks their plugins for support. Call it when every plugin has loaded. True if the list
// changed.
auto Detect(const D2RL::PluginContext* context) -> bool;

auto Plugins() -> const std::vector<Plugin>&;
auto Character() -> const std::string&; // empty outside a game
auto Own() -> bool;                     // the character has its own settings
auto Changes(size_t plugin) -> size_t;  // settings of the plugin that the character has changed

void SetOwn(const D2RL::PluginContext* context, bool own);
void SetManaged(const D2RL::PluginContext* context, size_t plugin, bool managed);
void Reset(const D2RL::PluginContext* context); // forgets the changes of the character

}
