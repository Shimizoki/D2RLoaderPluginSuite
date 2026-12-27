// Borders (border_art.hpp) as sprites for a layout, made from the player's own game files.
//
// Used like TabSprites: ask for every border with Add() when the plugin loads, then call Load(). A layout can name a
// border before it exists, and the borders are made when the client has started.
#pragma once

#include <d2rl_ui/border_art.hpp>
#include <d2rl_ui/layout.hpp>
#include <d2rl_ui/ui.hpp>

#include <D2RLPlugin/api.h>

#include <set>
#include <string>
#include <tuple>

namespace d2rl_ui {

class BorderSprites {
public:
	void Add(BorderStyle style, const Box& box) { borders_.emplace(style, box.width, box.height); } // before Load()

	// Call once when the plugin loads. False with a line in the log if this D2RLoader cannot read game files.
	auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool;

	// Makes the sprites, once. Load() has it called at startup; call it again when a panel opens in case that did not
	// happen.
	auto Make() -> bool;

	// The image of a border of `box` for a layout. Add it before the widgets that are inside of the box, except tabs above
	// the box, which take it as an argument of TabList::Json().
	auto Image(BorderStyle style, const std::string& name, const Box& box) const -> std::string;

private:
	const D2RL::PluginContext*                 context_   = nullptr;
	const D2RL::ResourceService*               resources_ = nullptr;
	std::string                                id_;
	std::set<std::tuple<BorderStyle, int, int>> borders_;
	bool                                       made_ = false;
};

}
