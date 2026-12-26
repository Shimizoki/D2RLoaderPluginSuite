// The connection of the controls to one plugin. Every control needs it.
#pragma once

#include <D2RLPlugin/api.h>

#include <string>

namespace d2rl_ui {

using D2RL::Widgets::WidgetHandle;
inline constexpr auto Ok     = D2RL::Widgets::Result::Success;
inline constexpr auto NoItem = D2RL::Widgets::InvalidHandle;

struct Ui {
	const D2RL::PluginContext* context = nullptr;
	const D2RL::WidgetService* widgets = nullptr;
	const char*                target  = nullptr; // the target of the click messages, normally the plugin ID

	// True if D2RLoader has every function that the controls use.
	auto Usable() const -> bool;

	auto Find(WidgetHandle panel, const std::string& name) const -> WidgetHandle;

	// Finds a widget and sends its event to the plugin, with the name as the command.
	auto Connect(WidgetHandle panel, const std::string& name, D2RL::Widgets::EventKind event = D2RL::Widgets::EventKind::Click) const -> WidgetHandle;
};

}
