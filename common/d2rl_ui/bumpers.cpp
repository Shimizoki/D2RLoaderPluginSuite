#include "bumpers.hpp"

#include <cstdint>
#include <utility>

namespace d2rl_ui {

namespace Input = D2RL::Input;

auto Bumpers::Listen(const D2RL::PluginContext* context, const D2RL::InputService* input, Handler handler) -> bool {
	if (!D2RL::HasInputServiceField(input, D2RL::InputServiceRegisterInputListenerFieldEnd) || input->registerInputListener == nullptr) return false;
	handler_ = std::move(handler);
	const Input::InputListenerRegistration listener {
		.structSize = Input::InputListenerRegistrationSize,
		.stage      = Input::InputStage::First,
		.devices    = static_cast<uint32_t>(Input::InputDeviceMask::Controller),
		.events     = static_cast<uint32_t>(Input::InputEventMask::ControllerButton),
		.callback   = OnInput,
		.userData   = this,
	};
	Input::ListenerHandle handle = Input::InvalidListenerHandle;
	return input->registerInputListener(context, &listener, &handle) == Input::Result::Success;
}

auto __cdecl Bumpers::OnInput(const D2RL::PluginContext*, Input::InputEvent* event, void* self) noexcept -> Input::InputEventResult {
	if (event == nullptr || event->kind != Input::InputEventKind::Down) return Input::InputEventResult::Native;
	const bool left = event->code == static_cast<uint32_t>(Input::ControllerButton::LeftBumper);
	if (!left && event->code != static_cast<uint32_t>(Input::ControllerButton::RightBumper)) return Input::InputEventResult::Native;
	return static_cast<Bumpers*>(self)->handler_(left ? -1 : 1) ? Input::InputEventResult::Consume : Input::InputEventResult::Native;
}

}
