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

inline constexpr char PluginId[] = "shimizoki-reposition-poi";

inline d2rl_validate::Plugin Check { "Reposition POI" };

inline const D2RL::PanelService*        Panels    = nullptr;
inline const D2RL::ThreadService*       Threads   = nullptr;
inline const D2RL::UnitService*         Units     = nullptr;
inline const D2RL::GameFunctionService* Functions = nullptr;
inline const D2RL::EncounterService*    Encounters = nullptr; // can be null
inline ui::Ui                           Gui; // has the widget service
inline ui::Strings                      Text { PluginId };

inline D2RL::CoreExports::IsInGameFn IsInGame = nullptr;

inline std::atomic_bool Dirty = false; // the open panel must show new values now

}
