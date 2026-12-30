#include "scroll_input.hpp"

#include <chrono>

namespace d2rl_ui {

namespace Input = D2RL::Input;

auto ScrollInput::Listen(const D2RL::PluginContext* context, const D2RL::InputService* input, const D2RL::WidgetService* widgets) -> bool {
	if (!D2RL::HasInputServiceField(input, D2RL::InputServiceRegisterInputListenerFieldEnd) || input->registerInputListener == nullptr) return false;
	context_ = context;
	widgets_ = widgets;
	const Input::InputListenerRegistration listener {
		.structSize = Input::InputListenerRegistrationSize,
		.stage      = Input::InputStage::First,
		.devices    = static_cast<uint32_t>(Input::InputDeviceMask::Mouse) | static_cast<uint32_t>(Input::InputDeviceMask::Controller),
		.events     = static_cast<uint32_t>(Input::InputEventMask::Wheel) | static_cast<uint32_t>(Input::InputEventMask::ControllerButton) | static_cast<uint32_t>(Input::InputEventMask::ControllerAxis),
		.callback   = OnInput,
		.userData   = this,
	};
	Input::ListenerHandle handle = Input::InvalidListenerHandle;
	return input->registerInputListener(context, &listener, &handle) == Input::Result::Success;
}

auto ScrollInput::Focused(const D2RL::PluginContext* context, int& slot) const -> List* {
	if (!D2RL::HasWidgetServiceField(widgets_, D2RL::WidgetServiceGetUiFocusFieldEnd) || widgets_->getUiFocus == nullptr) return nullptr;
	D2RL::Widgets::UiFocus focus {};
	focus.structSize = D2RL::Widgets::UiFocusSize;
	if (widgets_->getUiFocus(context, &focus) != Ok || (focus.focused.flags & D2RL::Widgets::FocusPresent) == 0) return nullptr;
	for (List* list : lists_) {
		if (!list->IsOpen()) continue;
		if (const auto found = list_model::SlotInPath(focus.focused.widgetName, list->Id())) {
			slot = *found;
			return list;
		}
	}
	return nullptr;
}

// Also true if the place of the open list is not known, so that the list can always be scrolled.
auto ScrollInput::OnDropdownList(const D2RL::PluginContext* context, const D2RL::Widgets::Point& point) const -> bool {
	WidgetHandle         list = NoItem;
	D2RL::Widgets::State state {};
	if (widgets_->findPanel(context, "DropdownListContents", &list) != Ok || widgets_->getWidgetState(context, list, &state) != Ok || !state.visible) return false;
	D2RL::Widgets::ScreenRect box {};
	if (widgets_->getWidgetScreenRect(context, list, &box) != Ok || box.width <= 0 || box.height <= 0) return true;
	return point.x >= box.x && point.x < box.x + box.width && point.y >= box.y && point.y < box.y + box.height;
}

void ScrollInput::Frame() {
	const uint64_t every = list_model::StickInterval(stick_);
	if (every == 0 || context_ == nullptr) return;
	const auto now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
	if (now - step_ < every) return;
	step_ = now;
	int   slot = 0;
	List* list = Focused(context_, slot);
	for (size_t i = 0; list == nullptr && i < lists_.size(); ++i) {
		if (lists_[i]->IsOpen()) list = lists_[i];
	}
	if (list != nullptr) (void)list->Scroll(stick_ > 0 ? -1 : 1);
}

auto __cdecl ScrollInput::OnInput(const D2RL::PluginContext* context, Input::InputEvent* event, void* self) noexcept -> Input::InputEventResult {
	using Input::InputEventResult;
	auto& input = *static_cast<ScrollInput*>(self);
	if (event == nullptr) return InputEventResult::Native;

	if (event->kind == Input::InputEventKind::Wheel) {
		const D2RL::Widgets::Point pixel { static_cast<float>(event->pointerX), static_cast<float>(event->pointerY) };
		D2RL::Widgets::Point       point {};
		if (input.widgets_->overlayToUiPoint(context, &pixel, &point) != Ok) return InputEventResult::Native;
		if (input.OnDropdownList(context, point)) return InputEventResult::Native;
		for (List* list : input.lists_) {
			if (list->Wheel(point, event->wheelSteps)) return InputEventResult::Consume;
		}
		for (const ScrollArea* area : input.areas_) {
			if (area->Contains(point)) return InputEventResult::Native;
		}
		// Elsewhere on a panel with a list, the wheel does nothing. It must not reach the game behind the panel.
		for (const List* list : input.lists_) {
			if (list->OnPanel(point)) return InputEventResult::Consume;
		}
		for (const WheelBlock* block : input.blocks_) {
			if (block->Contains(point)) return InputEventResult::Consume;
		}
		return InputEventResult::Native;
	}
	if (event->kind == Input::InputEventKind::Axis) {
		if (event->code == static_cast<uint32_t>(Input::ControllerAxis::RightStick)) input.stick_ = event->axisY;
		return InputEventResult::Native;
	}
	// Up on the first row, or down on the last one, scrolls and keeps the focus where it is.
	if (event->kind != Input::InputEventKind::Down || event->device != Input::InputDevice::Controller) return InputEventResult::Native;
	const bool up = event->code == static_cast<uint32_t>(Input::ControllerButton::DPadUp);
	if (!up && event->code != static_cast<uint32_t>(Input::ControllerButton::DPadDown)) return InputEventResult::Native;
	int   slot = 0;
	List* list = input.Focused(context, slot);
	if (list == nullptr || slot != (up ? 0 : list->Slots() - 1)) return InputEventResult::Native;
	return list->Scroll(up ? -1 : 1) ? InputEventResult::Consume : InputEventResult::Native;
}

}
