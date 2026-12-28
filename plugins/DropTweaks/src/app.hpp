// Shared state and services for Drop Tweaks.
#pragma once

#include "settings.hpp"

#include <d2rl_ui/strings.hpp>
#include <d2rl_ui/ui.hpp>
#include <d2rl_validate/validate.hpp>

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/core_exports.h>

#include <atomic>
#include <cstdint>
#include <string_view>

namespace ui = d2rl_ui;

namespace app {

inline constexpr char PluginId[] = "shimizoki-drop-tweaks";

inline d2rl_validate::Plugin Check { "Drop Tweaks" };
inline ui::Strings           Text { PluginId }; // src/strings.json

inline const D2RL::PanelService*           Panels       = nullptr;
inline const D2RL::ThreadService*          Threads      = nullptr;
inline const D2RL::UnitService*            Units        = nullptr;
inline const D2RL::WorldService*           World        = nullptr;
inline const D2RL::ItemService*            Items        = nullptr;
inline const D2RL::ItemInteractionService* Interactions = nullptr;
inline ui::Ui                              Gui;

inline D2RL::CoreExports::IsInGameFn IsInGame = nullptr;

inline std::atomic_bool Dirty = false;

struct Stats {
	uint64_t extraRolls = 0;
	uint64_t extraItems = 0;
	uint64_t failed     = 0;
	uint64_t removed    = 0; // by the declutter list
	uint64_t blocked    = 0; // drops that did not happen because the multiplier is below 1x
};

// Thread-safe settings and stats access.
auto ReadSettings() -> settings::Values;
void WriteSettings(const settings::Values& values);
void SaveSettings(const D2RL::PluginContext* context);
void LoadSettings(const D2RL::PluginContext* context);
auto ReadStats() -> Stats;

// The chance to keep a drop of this item, in percent.
auto KeepChance(std::string_view code) -> int;
void CountRemoved();

// The setting of one roll. See rarity::Kind for the unit.
auto OddsValue(rarity::Kind kind) -> int;

}
