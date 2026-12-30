#include "dropdown.hpp"
#include "strings.hpp"

#include <utility>

namespace d2rl_ui {

Dropdown::Dropdown(std::string name, int x, int y, std::vector<std::string> items, int width) : name_(std::move(name)), box_ { x, y, width, Height }, items_(std::move(items)), text_(name_ + "Text") {}

void Dropdown::SetItems(std::vector<std::string> items) { items_ = std::move(items); }

void Dropdown::SetTooltip(std::string tooltip) { tooltip_ = std::move(tooltip); }

void Dropdown::SetEnabled(const Ui& ui, bool enabled) const {
	(void)ui.widgets->setWidgetEnabled(ui.context, widget_, enabled);
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, !enabled);
}

auto Dropdown::Json() const -> std::string {
	std::vector<std::string> states;
	for (const auto& item : items_) states.push_back(Quote(item));
	const std::string dropdown = Element("DropdownListWidget", name_,
	    Fields(box_)
	        .Raw("background/rect", Fields::Json({ 0, 0, box_.width, Height }))
	        .Raw("background/leftCapOffset", R"({"x":0,"y":0})")
	        .Raw("background/rightCapOffset", R"({"x":0,"y":0})")
	        .Int("pressedFrame", 1)
	        .Int("disabledFrame", 2)
	        .Int("hoveredFrame", 3)
	        .Text("focusIndicatorFilename", "Controller/HoverImages/DropDown_Hover")
	        // Its own text cannot be seen (textColor). It is still cut when too long, so that D2R shows all of it on hover.
	        .Raw("textMargin", R"({"left":24,"right":65})")
	        .Bool("text/truncateWithEllipsis", true)
	        .Raw("text/style", R"({"pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"center","v":"center"}})")
	        .Raw("textColor", "[0,0,0,0]")
	        .Raw("states", "[" + Join(states) + "]")
	        .Tooltip(tooltip_));
	// Between the left edge and the arrow.
	const std::string_view first = items_.empty() ? std::string_view() : std::string_view(items_.front());
	return dropdown + "," + TextBox(TextName(), { box_.x + 24, box_.y, box_.width - 89, Height }, first, { "$FontColorLightGold", "$MediumFontSize", "center", true })
	    + "," + Shade(name_ + "Shade", { box_.x, box_.y, box_.width, Height });
}

void Dropdown::Bind(const Ui& ui, WidgetHandle panel) {
	widget_ = ui.Connect(panel, name_, D2RL::Widgets::EventKind::DropdownChanged);
	text_.Bind(ui, panel);
	shade_ = ui.Find(panel, name_ + "Shade");
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, false);
}

void Dropdown::Show(const Ui& ui, int index) const {
	if (index < 0 || index >= static_cast<int>(items_.size())) return;
	const std::string& item = items_[static_cast<size_t>(index)];
	text_.Set(ui, LoadedStrings != nullptr ? LoadedStrings->Shown(item) : item);
}

auto Dropdown::Selected(const Ui& ui) const -> std::optional<int> {
	uint32_t index = 0;
	if (ui.widgets->getDropdownSelection(ui.context, widget_, &index) != Ok) return std::nullopt;
	Show(ui, static_cast<int>(index));
	return static_cast<int>(index);
}

auto Dropdown::Select(const Ui& ui, int index) const -> bool {
	if (index < 0) return false;
	if (Selected(ui) == index) return true;
	if (ui.widgets->setDropdownSelection(ui.context, widget_, static_cast<uint32_t>(index)) != Ok) return false;
	Show(ui, index);
	return true;
}

void Dropdown::Update(const Ui& ui) {
	if (static_cast<int>(items_.size()) * RowHeight <= ListHeight) return; // no scrollbar
	const WidgetHandle        list = OpenList(ui);
	D2RL::Widgets::ScreenRect box {};
	if (list == NoItem) scrollbar_.Restore(ui);
	else if (ui.widgets->getWidgetScreenRect(ui.context, widget_, &box) == Ok) scrollbar_.Correct(ui, list, box, box.width / static_cast<float>(box_.width));
}

void Dropdown::Closed(const Ui& ui) { scrollbar_.Restore(ui); }

auto Dropdown::IsOpen(const Ui& ui) const -> bool { return OpenList(ui) != NoItem; }

auto Dropdown::MouseOnList(const Ui& ui, const Mouse& mouse) const -> bool {
	D2RL::Widgets::ScreenRect box {};
	if (OpenList(ui) == NoItem || ui.widgets->getWidgetScreenRect(ui.context, widget_, &box) != Ok || box.width <= 0) return false;
	const auto point = mouse.Position(ui);
	if (!point) return false;
	const float bottom = box.y + box.height;
	return point->x >= box.x && point->x < box.x + box.width && point->y >= bottom && point->y < bottom + ListHeight * box.width / static_cast<float>(box_.width);
}

auto Dropdown::OpenList(const Ui& ui) -> WidgetHandle {
	WidgetHandle         list = NoItem;
	D2RL::Widgets::State state {};
	if (ui.widgets->findPanel(ui.context, "DropdownListContents", &list) != Ok || ui.widgets->getWidgetState(ui.context, list, &state) != Ok || !state.visible) return NoItem;
	return list;
}

}
