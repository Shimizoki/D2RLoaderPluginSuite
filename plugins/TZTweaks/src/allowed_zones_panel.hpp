// The panel with the zones that can be in the rotation. It shows one act at a time. UI thread only.
#pragma once

#include "app.hpp"

#include <string>
#include <string_view>

namespace allowed_zones_panel {

inline constexpr char Id[]   = "TZList";
inline constexpr char Name[] = "shimizoki-tz-tweaks/TZList";
inline constexpr char Path[] = "data/global/ui/layouts/shimizoki-tz-tweaks/TZListhd.json";

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input); // once, when the plugin loads
auto BuildLayout() -> std::string;
void Bind(const D2RL::PluginContext* context, ui::WidgetHandle panel); // call this after every open
void Refresh(const D2RL::PluginContext* context);

void OnFrame(); // the mouse, in every UI update while the panel is open
void OnClosed();

// Returns false if the command is not from this panel.
auto OnCommand(const D2RL::PluginContext* context, std::string_view command) -> bool;

}
