// What the parts of the plugin share. The entry point sets it once at load.
#pragma once

#include "store.hpp"

#include <d2rl_ui/strings.hpp>
#include <d2rl_ui/ui.hpp>
#include <d2rl_validate/validate.hpp>

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/core_exports.h>

#include <atomic>
#include <string>
#include <vector>

namespace ui = d2rl_ui;

namespace app {

inline constexpr char PluginId[] = "shimizoki-character-profiles";

inline ui::Strings Text { PluginId };

inline d2rl_validate::Plugin Check { "Character Profiles" };

inline const D2RL::PanelService*    Panels  = nullptr;
inline const D2RL::ThreadService*   Threads = nullptr;
inline const D2RL::UnitService*     Units   = nullptr;
inline ui::Ui                       Gui;
inline const D2RL::PluginCommunicationService* Communication = nullptr;

inline D2RL::CoreExports::IsInGameFn IsInGame = nullptr;

inline std::atomic_bool Dirty = false; // the open panel must show new values

}
