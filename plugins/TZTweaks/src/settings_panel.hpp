// The main panel: force a zone, level cap, zone length, and the zone, with Apply, Default, and Discard.
// UI thread only.
#pragma once

#include "app.hpp"

#include <string>
#include <string_view>

namespace settings_panel {

inline constexpr char Id[]   = "TZPanel";
inline constexpr char Name[] = "shimizoki-tz-tweaks/TZPanel";
inline constexpr char Path[] = "data/global/ui/layouts/shimizoki-tz-tweaks/TZPanelhd.json";

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input); // once, when the plugin loads
auto BuildLayout() -> std::string;

// Call this after every open. keepDraft is for the way back from the zone list, so changes without Apply are not lost there.
void Bind(const D2RL::PluginContext* context, ui::WidgetHandle panel, bool keepDraft);
void Refresh();
void OnFrame();  // the mouse and the dropdown list, in every UI update while the panel is open
void OnClosed();

// Returns false if the command is not from this panel.
auto OnCommand(const D2RL::PluginContext* context, std::string_view command) -> bool;

// Changes without Apply. They stay when the panel closes. `open` tells if the panel is open now.
auto HasChanges(bool open) -> bool;
void ApplyChanges(const D2RL::PluginContext* context);
void DiscardChanges(bool open);
void AskInStatus(bool on); // the status line asks about the changes, if the native popup cannot

}
