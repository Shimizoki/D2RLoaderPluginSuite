// The places in the game where it chooses a drop, a quality and an affix. Declutter
// changes the entry that the game picked. The rarity odds change the rolls for quality, ethereal and sockets. All others only look.
#pragma once

#include <D2RLPlugin/api.h>

namespace hooks {

// Installs every hook that fits this version of the game, and writes to the log which ones do not.
void Register(const D2RL::PluginContext* context, const D2RL::MutationService& mutations, const D2RL::DiagnosticsService* diagnostics);

// What makes the next item, for the log. isDrop: it gets the ethereal and socket odds. Game thread.
void SetSource(const char* source, bool isDrop);

// The quality roll of the game with the odds of the settings, for an item that the game would roll in another way.
// Returns 0 if the plugin cannot see that function.
auto RollQuality(void* game, void* unit, void* player, int itemLevel, int classId) -> int;

// False if this version of the game has no known place to remove drops.
auto CanDeclutter() -> bool;

// False if some of the rarity, quality, ethereal and socket rolls are not known in this version of the game.
auto CanChangeRarity() -> bool;

// False if the type weights do not work: unknown game version, or the item types could not be read.
auto CanChangeTypes() -> bool;

}
