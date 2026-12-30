// The mouse wheel and a controller for the lists of a plugin (design/scroll-list).
//
//   ui::ScrollInput Scrolling; // one for the plugin
//   Scrolling.Add(list);       // for each list
//   Scrolling.Listen(context, input, widgets);
//   Scrolling.Frame();         // in every UI update while a panel is open, for the right stick
//
// The controller part is not tested with a controller yet.
#pragma once

#include "list.hpp"
#include "list_model.hpp"
#include "scroll_area.hpp"

#include <vector>

namespace d2rl_ui {

class ScrollInput {
public:
	// The list must live as long as this.
	void Add(List& list) { lists_.push_back(&list); }
	void Add(WheelBlock& block) { blocks_.push_back(&block); }
	// The game scrolls this one itself, so the wheel over it goes to the game.
	void Add(ScrollArea& area) { areas_.push_back(&area); }

	// Call once when the plugin loads. The object must live as long as the plugin. False if D2RLoader has no listener;
	// the scrollbar still works then.
	auto Listen(const D2RL::PluginContext* context, const D2RL::InputService* input, const D2RL::WidgetService* widgets) -> bool;

	// The right stick scrolls the list with the focus, or the first open one.
	void Frame();

private:
	static auto __cdecl OnInput(const D2RL::PluginContext* context, D2RL::Input::InputEvent* event, void* self) noexcept -> D2RL::Input::InputEventResult;

	// True if the game must have the wheel for its open dropdown list.
	auto OnDropdownList(const D2RL::PluginContext* context, const D2RL::Widgets::Point& point) const -> bool;

	// The open list with the focus in one of its rows, and that slot.
	auto Focused(const D2RL::PluginContext* context, int& slot) const -> List*;

	const D2RL::PluginContext* context_ = nullptr;
	const D2RL::WidgetService* widgets_ = nullptr;
	std::vector<List*>         lists_;
	std::vector<WheelBlock*>   blocks_;
	std::vector<ScrollArea*>   areas_;
	float                      stick_ = 0; // the Y axis of the right stick, up is positive
	uint64_t                   step_  = 0; // the time of the last step of the stick
};

}
