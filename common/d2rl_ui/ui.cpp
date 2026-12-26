#include "ui.hpp"

#include <cstddef>

namespace d2rl_ui {

auto Ui::Usable() const -> bool {
	constexpr auto Size = static_cast<uint32_t>(offsetof(D2RL::WidgetService, setButtonFrame) + sizeof(D2RL::Widgets::SetButtonFrameFn));
	return D2RL::HasWidgetServiceField(widgets, Size) && widgets->setButtonFrame != nullptr && widgets->overlayToUiPoint != nullptr;
}

auto Ui::Find(WidgetHandle panel, const std::string& name) const -> WidgetHandle {
	WidgetHandle widget = NoItem;
	if (widgets->findWidget(context, panel, name.c_str(), &widget) == Ok) return widget;
	context->LogWarn(("The panel has no widget " + name).c_str());
	return NoItem;
}

auto Ui::Connect(WidgetHandle panel, const std::string& name, D2RL::Widgets::EventKind event) const -> WidgetHandle {
	const WidgetHandle widget = Find(panel, name);
	if (widget != NoItem && widgets->setWidgetEventMessage(context, widget, event, target, name.c_str()) != Ok) context->LogWarn(("Could not connect " + name).c_str());
	return widget;
}

}
