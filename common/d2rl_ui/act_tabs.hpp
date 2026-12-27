#pragma once

#include "border_sprites.hpp"
#include "tab_list.hpp"

#include <string>
#include <string_view>

namespace d2rl_ui {

// The tabs I to V of the waypoint panel: a TabList that fits the frame PANEL\Waypoints\Waypoints_Base, with the gold
// border of that frame drawn over the unchosen tabs.
class ActTabs {
public:
	static constexpr int Count = 5;

	explicit ActTabs(const Position& at); // the left end of the tabs

	// Call once when the plugin loads. Without it the tabs have no art, and it logs why.
	void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId);

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);
	void Set(const Ui& ui, int act); // from 1

	// Handles a click on a tab. Returns false if the command is not from a tab.
	auto OnCommand(const Ui& ui, std::string_view command, int& act) -> bool;

private:
	Box           border_;
	TabList       tabs_;
	TabSprites    sprites_;
	BorderSprites borders_;
};

}
