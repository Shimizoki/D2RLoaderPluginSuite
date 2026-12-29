// Calls a function when a shoulder button of a controller goes down, for example to switch tabs (TabList::Step).
// Not tested with a controller yet.
#pragma once

#include <D2RLPlugin/api.h>

#include <functional>

namespace d2rl_ui {

class Bumpers {
public:
	// -1 for the left button, +1 for the right one. Return true to keep the press from the game, so return false while
	// your panel is closed. Runs on the UI thread.
	using Handler = std::function<bool(int direction)>;

	// Call once when the plugin loads. The object must live as long as the plugin. False if D2RLoader has no listener.
	auto Listen(const D2RL::PluginContext* context, const D2RL::InputService* input, Handler handler) -> bool;

private:
	static auto __cdecl OnInput(const D2RL::PluginContext* context, D2RL::Input::InputEvent* event, void* self) noexcept -> D2RL::Input::InputEventResult;

	Handler handler_;
};

}
