// The panel of a plugin in I Hate TOMLs: its row gets a blue gem, and the gear opens the panel instead of the TOML.
// Without I Hate TOMLs this does nothing.
#pragma once

#include <D2RLPlugin/api.h>

namespace d2rl_ui::settings_menu {

// Opens the panel, or leaves it if it is open. Runs on the UI thread.
using OpenPanelFn = void (*)();

// Call once at load. If I Hate TOMLs loads later, the plugin registers when the data tables have loaded.
void Start(const D2RL::PluginContext* context, OpenPanelFn open);

// Call at unload.
void Stop() noexcept;

}
