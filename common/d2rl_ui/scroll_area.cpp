#include "scroll_area.hpp"

#include <algorithm>

namespace d2rl_ui {

auto ScrollArea::Json(const std::vector<std::string>& content, int contentHeight) const -> std::string {
	const bool  scrolls = contentHeight > box_.height;
	const int   width   = ContentWidth();
	const int   height  = std::max(contentHeight, box_.height);
	const auto  columns = R"([{"width":)" + std::to_string(width) + R"(,"alignment":{"h":"left","v":"top"}}])";
	// A table of one row, as high as the content.
	const auto table = Element("TableWidget", name_ + "Table", Fields(Box { 0, 0, width, height }).Raw("columns", columns).Int("rowHeight", height),
	    { R"({"type":"TableRowWidget","name":)" + Quote(name_ + "TableRow") + R"(,"children":[)" + Container(name_ + "Content", { 0, 0, width, height }, content) + "]}" });
	Fields view(Box { 0, 0, width, box_.height });
	if (scrolls) view.Text("scrollControllerName", name_ + "Controller");
	const auto clip = Element("ClipViewWidget", name_ + "Clip", Fields(Box { box_.x, box_.y, width, box_.height }).Bool("clipMouseInput", true),
	    { Element("ScrollViewWidget", name_ + "View", view, { table }) });
	if (!scrolls) return clip;
	const Box bar { box_.x + box_.width - scroll::Width, box_.y, scroll::Width, box_.height };
	return clip + "," + ScrollGroove(name_ + "Groove", bar) + "," + Element("ScrollControllerWidget", name_ + "Controller",
	    Fields(Box { bar.x + scroll::PartX, bar.y + scroll::TopInset, scroll::PartWidth, bar.height - scroll::TopInset - scroll::BottomInset })
	        .Text("upArrowFilepath", R"(FrontEnd\HD\Final\FrontEnd_ScrollUpBtn)")
	        .Text("downArrowFilepath", R"(FrontEnd\HD\Final\FrontEnd_ScrollDownBtn)")
	        .Text("barFilepath", R"(PauseMenu\VerticalIndicator)")
	        .Text("viewName", name_ + "View")
	        .Text("wheelScrollSound", "cursor_scroll_hd")
	        .Text("buttonScrollSound", "cursor_scroll_hd"));
}

void ScrollArea::Bind(const Ui& ui, WidgetHandle panel) {
	ui_   = ui;
	view_ = ui.Find(panel, name_ + "Clip");
}

auto ScrollArea::Contains(const Ui& ui, const Mouse& mouse) const -> bool {
	const auto                point = mouse.Position(ui);
	D2RL::Widgets::ScreenRect box {};
	return point && ui.widgets->getWidgetScreenRect(ui.context, view_, &box) == Ok && point->x >= box.x && point->x < box.x + box.width && point->y >= box.y && point->y < box.y + box.height;
}

auto ScrollArea::Contains(const D2RL::Widgets::Point& point) const -> bool {
	D2RL::Widgets::ScreenRect box {};
	if (!ui_ || view_ == NoItem || ui_->widgets->getWidgetScreenRect(ui_->context, view_, &box) != Ok) return false;
	return point.x >= box.x && point.x < box.x + box.width && point.y >= box.y && point.y < box.y + box.height;
}

}
