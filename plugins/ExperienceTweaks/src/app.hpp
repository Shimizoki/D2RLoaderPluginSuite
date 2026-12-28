// Shared state and services for Experience Tweaks.
#pragma once

#include "settings.hpp"

#include <d2rl_ui/strings.hpp>
#include <d2rl_ui/ui.hpp>
#include <d2rl_validate/validate.hpp>

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/core_exports.h>

#include <atomic>

namespace ui = d2rl_ui;

namespace app {

inline constexpr char PluginId[] = "shimizoki-experience-tweaks";

inline d2rl_validate::Plugin Check { "Experience Tweaks" };
inline ui::Strings           Text { PluginId };

inline const D2RL::PanelService*     Panels  = nullptr;
inline const D2RL::ThreadService*    Threads = nullptr;
inline const D2RL::UnitService*      Units   = nullptr;
inline const D2RL::StatService*      Stats   = nullptr;
inline const D2RL::DataTableService* Tables  = nullptr;
inline const D2RL::CombatService*    Combat  = nullptr;
inline ui::Ui                        Gui;

inline D2RL::CoreExports::IsInGameFn IsInGame = nullptr;

inline std::atomic_bool Dirty = false;

// Thread-safe settings access.
auto ReadSettings() -> settings::Values;
void WriteSettings(const settings::Values& values);
void SaveSettings(const D2RL::PluginContext* context);
void LoadSettings(const D2RL::PluginContext* context);

}
