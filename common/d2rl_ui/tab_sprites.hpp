// The sprites of tabs of any size (tab_art.hpp), made from the player's own game files.
//
// The name of a sprite tells its size, so a layout can name it before it exists. Ask for every size with Add() when the
// plugin loads, then call Load(). The sprites are made when the client has started, before a panel can be opened.
#pragma once

#include <d2rl_ui/tab_art.hpp>
#include <d2rl_ui/ui.hpp>

#include <D2RLPlugin/api.h>

#include <set>
#include <string>
#include <utility>

namespace d2rl_ui {

class TabSprites {
public:
	void Add(int width, int height) { sizes_.emplace(width, height); } // before Load()

	// Call once when the plugin loads. False with a line in the log if this D2RLoader cannot read game files.
	auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool;

	// Makes the sprites, once. False with a line in the log if that is not possible, which is always so while the plugins
	// load. Load() has it called at startup; call it again when a panel opens in case that did not happen.
	auto Make() -> bool;

	// The names for a layout. Buttons has the frames of TabArt, the others have one frame.
	auto Buttons(int width, int height) const -> std::string;
	auto Active(int width, int height) const -> std::string;
	auto Marker() const -> std::string;

private:
	const D2RL::PluginContext*    context_   = nullptr;
	const D2RL::ResourceService*  resources_ = nullptr;
	std::string                   id_;
	std::set<std::pair<int, int>> sizes_;
	TabArt                        art_;
	bool                          made_ = false;
};

}
