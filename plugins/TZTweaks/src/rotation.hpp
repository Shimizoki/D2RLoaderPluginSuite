// Decides which terror zone is active and makes the game follow. It knows nothing about the panels.
#pragma once

#include "app.hpp"
#include "zones.hpp"

#include <cstdint>
#include <string>

namespace rotation {

// Everything that the panels show, from one moment.
struct Snapshot {
	tz::Settings settings;
	int          active        = -1;    // the active zone, or -1 if it is not known
	bool         changing      = false; // the active zone is about to change
	int          wanted        = -1;    // the zone that the plugin keeps active, or -1 for the game's own zone
	int          cap           = 0;     // the level cap of that zone, or 0
	int          allowedNative = -1;    // the zone that the game chose itself, or -1 if it is not known or not allowed
	std::string  problem;               // why the plugin does nothing, or empty
	std::string  status;                // in the language of the game, as listStatus
	std::string  listStatus;            // the same for the panel with the allowed zones
};

auto ZoneName(int zone) -> std::string; // in the language of the game

// Reads the settings. Call it again after every change of tz::Data().
void Load(const D2RL::PluginContext* context);
void Save(const D2RL::PluginContext* context);

auto Read() -> Snapshot;

// The two changes that a player can make. Call Wake() after them.
void Choose(const tz::Choice& choice);
auto Allow(const tz::ZoneSet& zones, bool flip) -> bool; // returns true if the settings changed. `flip` turns zones off that are on

// Runs the background work after the delay, in milliseconds. Every change calls it with 0, and it plans the rest itself.
void Wake(const D2RL::PluginContext* context, uint64_t delay = 0);

inline constexpr uint8_t DesecrateOpcode = 0x70; // SCMD_DESECRATE_UPDATE
void __cdecl OnServerCommand(const D2RL::PluginContext* context, const D2RL::Network::ServerCommandEvent* event, void*) noexcept;
void __cdecl OnGameplay(const D2RL::PluginContext* context, const D2RL::Lifecycle::GameplayEvent* event, void*) noexcept;

}
