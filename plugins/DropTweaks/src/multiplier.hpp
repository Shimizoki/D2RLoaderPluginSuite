// Drop multiplier: queues extra rollTreasureClass calls after native treasure rolls.
#pragma once

#include <D2RLPlugin/api.h>

#include <cstdint>

namespace multiplier {

// Registers the treasure roll listener and host frame callback.
auto Register(const D2RL::PluginContext* context) -> bool;

// Called from the treasure roll listener (game thread) to queue extra rolls if enabled.
void OnTreasureRoll(const D2RL::PluginContext* context, const D2RL::World::TreasureRollEvent* event, D2RL::World::TreasureRollDecision* decision) noexcept;

// Called once the treasure roll listener is registered. Without it, a chest looks like a breakable.
void SeesRolls();

// Called for every new item, to count the items of the extra container drops.
void OnItemGeneration() noexcept;

// The { game, object, player } of the armor stand or weapon rack that makes items now, or nullptr.
auto RackInWork() -> void**;

// The type weights let the stand or rack in work make nothing, so it is not a failed roll.
void RefuseRackItem();

// The same for the chest or breakable that drops items now.
auto ContainerInWork() -> void**;

// True while the multiplier blocks the drop of the breakable in work. The drop code then takes no item.
auto Blocking() -> bool;

// The game's own function for the drop of a chest or a breakable object.
using ContainerDropFn = int64_t(__fastcall*)(void** operate, int32_t mode);

// Runs the drop. If D2RLoader sent no treasure roll event for it, runs it again for each extra roll.
auto ContainerDrop(ContainerDropFn drop, void** operate, int32_t mode) -> int64_t;

// Armor stands and weapon racks do not use a treasure class. Their operate function makes one item with these.
using RackOperateFn = int(__fastcall*)(void** operate);
using RackItemFn    = void*(__fastcall*)(void* game, void* room, const void* position, int32_t unknown1, int32_t unknown2, void* unknown3);

// Runs the operate function of a stand or a rack, so that RackItem() knows where its item comes from.
auto RackOperate(RackOperateFn operate, void** block) -> int;

// Makes the item. Inside RackOperate(), makes one more for each extra roll.
auto RackItem(RackItemFn make, void* game, void* room, const void* position, int32_t unknown1, int32_t unknown2, void* unknown3) -> void*;

}
