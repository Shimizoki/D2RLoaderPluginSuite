// What every part of the plugin shares: the services of D2RLoader. The entry point sets them once at load.
#pragma once

#include <d2rl_ui/strings.hpp>
#include <d2rl_ui/ui.hpp>
#include <d2rl_validate/validate.hpp>

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/core_exports.h>

#include <atomic>

namespace ui = d2rl_ui;

namespace app {

inline constexpr char PluginId[] = "shimizoki-tz-tweaks";

inline ui::Strings Text { PluginId };

// While Check.Ok() is false, the plugin runs no commands and writes no settings.
inline d2rl_validate::Plugin Check { "Terror Zone Tweaks" };

inline const D2RL::PanelService*  Panels  = nullptr;
inline const D2RL::ThreadService* Threads = nullptr;
inline const D2RL::UnitService*   Units   = nullptr; // optional, for the expected levels
inline ui::Ui                     Gui;               // has the widget service

inline D2RL::CoreExports::IsInGameFn              IsInGame = nullptr;
inline D2RL::CoreExports::ExecuteConsoleCommandFn Execute  = nullptr;

inline std::atomic_bool Dirty = false; // the open panel must show new values now

}
