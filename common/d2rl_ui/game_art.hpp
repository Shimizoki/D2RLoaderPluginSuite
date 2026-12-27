// Reads pictures from the game's files and registers built ones, for the controls of this library.
#pragma once

#include <d2rl_ui/sprite.hpp>

#include <D2RLPlugin/api.h>

#include <string>
#include <vector>

namespace d2rl_ui::game_art {

// Empty if the file cannot be read.
auto ReadFile(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* path) -> std::vector<uint8_t>;

// Registers a picture and its half size, and returns its name for a layout. Empty, with a line in the log, on failure.
// A name that was registered before is returned as it is, so `file` must tell the content of the picture.
auto Register(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const std::string& id, const std::string& file, const Bitmap& picture, int frames = 1) -> std::string;

// The name that Register gives.
inline auto Name(const std::string& id, const std::string& file) -> std::string { return "D2RLoader\\" + id + "\\" + file; }

// False, with a line in the log, if this D2RLoader cannot read game files.
auto CanRead(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) -> bool;

// Calls `callback` on the UI thread when the client has started and the game's archives are open, so that the art can
// be made before a panel needs it. If this cannot be registered, the art is made on first use.
void AtStartup(const D2RL::PluginContext* context, D2RL::Lifecycle::StartupCallback callback, void* userData);

}
