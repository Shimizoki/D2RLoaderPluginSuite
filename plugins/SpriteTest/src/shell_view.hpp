// The samples of the panel shell (design/panel-shell), one view each, with the default padding. A faint box shows the
// body, and its texts sit at its edges. "Next" goes to the next sample, "Done" back to the windows. On every sample the
// wheel should do nothing, also over the closed dropdown, and still scroll the list of the last one.
#pragma once

#include <d2rl_ui/d2rl_ui.hpp>

#include <D2RLPlugin/api.h>

namespace shell_view {

inline constexpr int Count = 4;

void Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::InputService* input, const D2RL::WidgetService* widgets, const char* pluginId);
auto Layout(int sample) -> std::string;
void Bind(int sample, const d2rl_ui::Ui& ui, d2rl_ui::WidgetHandle panel);
void Frame(int sample, const d2rl_ui::Ui& ui);
void Closed(int sample);

// Handles the tabs and the list of a sample. Returns false if the command is not from one.
auto OnCommand(int sample, const d2rl_ui::Ui& ui, std::string_view command) -> bool;

}
