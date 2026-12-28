// What every part of the plugin shares: the services of D2RLoader, and the state behind one lock.
#pragma once

#include "catalog.hpp"
#include "model.hpp"

#include <d2rl_ui/strings.hpp>
#include <d2rl_ui/ui.hpp>
#include <d2rl_validate/validate.hpp>

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/core_exports.h>

#include <atomic>
#include <mutex>
#include <string>

namespace ui = d2rl_ui;

namespace app {

inline constexpr char PluginId[] = "shimizoki-kill-counter";

inline d2rl_validate::Plugin Check { "Kill Counter" };

inline const D2RL::PanelService*        Panels    = nullptr;
inline const D2RL::InputService*        Input     = nullptr;
inline const D2RL::ThreadService*       Threads   = nullptr;
inline const D2RL::UnitService*         Units     = nullptr;
inline const D2RL::InventoryService*    Inventory = nullptr;
inline const D2RL::ItemService*         Items     = nullptr;
inline const D2RL::WorldService*        World     = nullptr; // optional, for tc= rewards
inline const D2RL::DataTableService*    Tables    = nullptr;
inline const D2RL::NetworkService*      Network   = nullptr; // optional, for TCP/IP games
inline ui::Ui                           Gui;

// The text of the plugin. Get and Game call D2RLoader, so not while Lock is held.
inline ui::Strings Text { PluginId };

inline D2RL::CoreExports::IsInGameFn IsInGame = nullptr;

inline std::atomic_bool Dirty = false; // the open panel must show new values

// Builds the monster list again after a change of the settings. UI thread only.
inline void (*Rebuild)(const D2RL::PluginContext*) = nullptr;

// Everything below is behind Lock. Do not call D2RLoader while you hold it.
struct State {
	kc::Settings    settings;
	kc::Catalog     catalog;
	kc::RewardTable rewards;         // softcore
	kc::RewardTable hardcoreRewards;
	std::map<std::string, std::string, std::less<>> itemNames; // by item code
	std::vector<kc::Reward> dynamic; // made from the monsters, listed only if the player wants them
	kc::Progress    progress;        // of the loaded character, or what arrived before it was loaded
	std::string     character;       // empty = none loaded
	int             difficulty = 0;
	bool            hardcore   = false;
	std::string     message;         // string key for the result of the last claim, or empty

	auto Rewards() const -> const kc::RewardTable& { return hardcore ? hardcoreRewards : rewards; }
	auto FindReward(uint64_t hash) const -> const kc::Reward* {
		for (const auto* list : { &Rewards().rewards, &dynamic }) {
			for (const auto& reward : *list) {
				if (reward.hash == hash) return &reward;
			}
		}
		return nullptr;
	}
};

inline std::mutex Lock;
inline State      Now;

}
