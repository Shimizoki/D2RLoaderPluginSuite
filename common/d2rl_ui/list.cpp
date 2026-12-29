#include "list.hpp"

#include "card_art.hpp"
#include "list_model.hpp"
#include "theme.hpp"

#include <utility>

namespace d2rl_ui {

namespace {

constexpr char SurfaceName[] = "WheelSurface";

}

auto WheelSurface(const Box& box) -> std::string { return Element("RectangleWidget", SurfaceName, Fields(box).Raw("color", "[0,0,0,0]")); }

void WheelBlock::Bind(const Ui& ui, WidgetHandle panel) {
	ui_      = ui;
	surface_ = ui.Find(panel, SurfaceName);
}

auto WheelBlock::Contains(const D2RL::Widgets::Point& point) const -> bool {
	D2RL::Widgets::ScreenRect box {};
	if (!ui_ || surface_ == NoItem || ui_->widgets->getWidgetScreenRect(ui_->context, surface_, &box) != Ok) return false;
	return point.x >= box.x && point.x < box.x + box.width && point.y >= box.y && point.y < box.y + box.height;
}

List::List(std::string id, const Box& box, const ListStyle& style)
    : id_(std::move(id)), box_(box), style_(style), bar_(id_ + "Bar", box.x + box.width - scroll::Width, box.y, box.height),
      empty_(id_ + "Empty", { box.x, box.y, box.width - Gutter - scroll::Width, style.rowHeight }) {
	const int slots = list_model::Slots(box.height, style.rowHeight, style.gap);
	for (int slot = 0; slot < slots; ++slot) rows_.emplace_back(SlotName(slot), SlotBox(slot));
}

auto List::SlotBox(int slot) const -> Box { return { box_.x, box_.y + slot * (style_.rowHeight + style_.gap), RowWidth(), style_.rowHeight }; }

void List::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	context_   = context;
	resources_ = resources;
	pluginId_  = pluginId;
}

auto List::Json(const RowJson& row, std::string_view empty) const -> std::string {
	// An invisible box over the whole list, to know where it is on the screen.
	std::vector<std::string> parts { Element("RectangleWidget", id_ + "Area", Fields(box_).Raw("color", "[0,0,0,0]")) };
	// Also without a text, so that Bind finds it.
	std::vector<std::string> message;
	if (!empty.empty()) message.push_back(TextBox(id_ + "EmptyText", { 0, 0, RowWidth(), style_.rowHeight }, empty, { "$FontColorWhite", "$SmallFontSize", "center" }));
	parts.push_back(empty_.Json(message, false));
	// From the bottom up, so that a control that opens downwards is over the next row.
	for (int slot = Slots() - 1; slot >= 0; --slot) {
		std::vector<std::string> children;
		if (style_.card || style_.art != nullptr) children.push_back(Image(SlotName(slot) + "Card", { 0, 0 }, R"(PANEL\Loot_Filter\Slot_Large_List)", 0, false));
		for (auto& child : row(slot, { 0, 0, RowWidth(), style_.rowHeight })) children.push_back(std::move(child));
		parts.push_back(rows_[static_cast<size_t>(slot)].Json(children, false));
	}
	parts.push_back(bar_.Json());
	return Join(parts);
}

void List::Bind(const Ui& ui, WidgetHandle panel) {
	ui_      = ui;
	covered_ = false;
	held_    = false;
	area_    = ui.Find(panel, id_ + "Area");
	surface_ = ui.Find(panel, SurfaceName);
	empty_.Bind(ui, panel);
	for (int slot = 0; slot < Slots(); ++slot) {
		rows_[static_cast<size_t>(slot)].Bind(ui, panel);
		if (style_.card) {
			card_art::Show(ui, panel, { context_, resources_, pluginId_.c_str() }, SlotName(slot) + "Card", card_art::ListItem, { 0, 0, RowWidth(), theme::CardHeight }, "list_card", sprite_);
		}
		if (style_.art != nullptr) {
			if (sprite_.empty()) sprite_ = card_art::Sprite({ context_, resources_, pluginId_.c_str() }, *style_.art, 0, RowWidth(), style_.rowHeight);
			const D2RL::Widgets::Rect rect { 0, 0, RowWidth(), style_.rowHeight };
			const WidgetHandle        target = ui.Find(panel, SlotName(slot) + "Card");
			if (!sprite_.empty() && ui.widgets->setImageSprite(ui.context, target, sprite_.c_str(), &rect) == Ok) (void)ui.widgets->setWidgetVisible(ui.context, target, true);
		}
	}
	bar_.Bind(ui, panel);
}

void List::SetCount(const Ui& ui, int count) {
	count_ = std::max(0, count);
	Refresh(ui);
}

void List::Refresh(const Ui& ui) {
	bar_.SetContent(ui, count_, Slots());
	for (int slot = 0; slot < Slots(); ++slot) {
		const auto item = ItemOf(slot);
		if (item && fill_) fill_(slot, *item);
		rows_[static_cast<size_t>(slot)].Show(ui, item.has_value());
	}
	empty_.Show(ui, count_ == 0);
}

auto List::ItemOf(int slot) const -> std::optional<int> { return list_model::ItemOf(slot, Slots(), bar_.First(), count_); }

void List::ScrollToTop(const Ui& ui) {
	bar_.Reset();
	Refresh(ui);
}

void List::EnsureVisible(const Ui& ui, int item) {
	if (bar_.Scroll(list_model::ToShow(item, bar_.First(), Slots()))) Refresh(ui);
}

auto List::Frame(const Ui& ui, const Mouse& mouse) -> bool {
	held_ = mouse.Down();
	if (covered_ || !bar_.Drag(ui, mouse)) return false;
	Refresh(ui);
	return true;
}

auto List::OnCommand(const Ui& ui, std::string_view command) -> bool {
	const int before = bar_.First();
	if (covered_) return command.starts_with(id_ + "Bar"); // a click on the dropdown list can reach an arrow
	if (!bar_.OnCommand(command)) return false;
	if (bar_.First() != before) Refresh(ui);
	return true;
}

auto List::Scroll(int rows) -> bool {
	if (!ui_ || covered_ || !bar_.Scroll(rows)) return false;
	Refresh(*ui_);
	return true;
}

auto List::Contains(WidgetHandle widget, const D2RL::Widgets::Point& point) const -> bool {
	D2RL::Widgets::ScreenRect box {};
	if (!ui_ || widget == NoItem || ui_->widgets->getWidgetScreenRect(ui_->context, widget, &box) != Ok) return false;
	return point.x >= box.x && point.x < box.x + box.width && point.y >= box.y && point.y < box.y + box.height;
}

auto List::Wheel(const D2RL::Widgets::Point& point, int steps) -> bool {
	if (!Contains(area_, point)) return false;
	// Up is positive. A press on a row keeps the wheel from moving another item under it. A covered list takes no
	// press, and may get no Frame to see the release, so it always moves.
	const int rows = style_.wheelRows > 0 ? style_.wheelRows : list_model::WheelRows(style_.rowHeight + style_.gap);
	if ((covered_ || !held_) && bar_.Scroll(-steps * rows)) Refresh(*ui_);
	return true;
}

auto List::OnPanel(const D2RL::Widgets::Point& point) const -> bool { return Contains(surface_, point); }

void List::Closed() { ui_.reset(); }

}
