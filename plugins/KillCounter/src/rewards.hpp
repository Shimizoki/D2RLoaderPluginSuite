// Gives the items of a reward.
#pragma once

#include "app.hpp"

namespace rewards {

// For the claim button, on the UI thread. It checks the progress, and gives the items on the game thread.
void Claim(const D2RL::PluginContext* context, uint64_t reward);

// On the game thread of the host: gives the items of a reward to a player. True if the claim is used up.
auto Give(const D2RL::PluginContext* context, D2RL::PlayerHandle player, const kc::Reward& reward) -> bool;

// The end of a claim: records it, or tells why it failed.
void Finish(const D2RL::PluginContext* context, uint64_t reward, bool given);

}
