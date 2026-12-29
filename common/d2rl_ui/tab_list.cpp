#include "tab_list.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace d2rl_ui {

namespace {

constexpr int         Offscreen     = 10'000; // as Placeable does it
constexpr const char* LabelSuffix[] = { "Text", "GrayText", "ActiveText" };

auto Label(const std::string& name, int width, int height, const std::string& text, const char* color, const char* size) -> std::string {
	return TextBox(name, { 0, 0, width, height }, text, { color, size, "center" });
}

auto Picture(const std::string& name, const Box& box, const std::string& sprite, int frame = 0) -> std::string {
	return Element("ImageWidget", name, Fields(box).Text("filename", sprite).Int("frame", frame));
}

}

TabList::TabList(std::string name, std::vector<std::string> texts, int x, int y, int width, int height)
    : name_(std::move(name)), x_(x), y_(y), width_(width), height_(std::max(height, TabArt::MinHeight)) {
	const int count = static_cast<int>(texts.size());
	for (int i = 0; i < count; ++i) {
		// With `shown` tabs on the screen, tab i can be at any slot that leaves room for the tabs on both sides of it.
		std::set<int> widths;
		for (int shown = 1; shown <= count; ++shown) {
			const auto parts = SplitWidths(width_, shown);
			for (int slot = std::max(0, shown - (count - i)); slot <= std::min(i, shown - 1); ++slot) widths.insert(parts[static_cast<size_t>(slot)]);
		}
		Item item { std::move(texts[static_cast<size_t>(i)]), true, true, {} };
		for (const int w : widths) {
			const std::string command = name_ + "_" + std::to_string(i) + "_" + std::to_string(w);
			const Box         box { x_, y_, w, Height() };
			item.variants.push_back({ w, command, { command + "Idle", box }, { command + "Gray", box }, { command + "On", box } });
		}
		items_.push_back(std::move(item));
	}
	if (!items_.empty()) chosen_ = 0;
	Arrange();
}

void TabList::AddSprites(TabSprites& sprites) const {
	for (const Item& item : items_) {
		for (const Variant& variant : item.variants) sprites.Add(variant.width, height_);
	}
}

void TabList::SetPanel(const Box& panel) {
	for (size_t i = 0; i < items_.size(); ++i) items_[i].page.emplace(name_ + "_" + std::to_string(i) + "_Page", panel);
}

auto TabList::PageJson(size_t tab, const std::vector<std::string>& children) const -> std::string {
	if (tab >= items_.size() || !items_[tab].page) return {};
	return items_[tab].page->Json(children, chosen_ == tab);
}

auto TabList::Json(const TabSprites& sprites, const std::vector<std::string>& panel) const -> std::string {
	std::vector<std::string> below, above;
	for (size_t i = 0; i < items_.size(); ++i) {
		const Item& item = items_[i];
		for (const Variant& v : item.variants) {
			const Box         all { 0, 0, v.width, Height() };
			const std::string buttons = sprites.Buttons(v.width, height_);
			// The text is its own widget, so that it can change while the panel is open.
			below.push_back(v.idle.Json({ Element("ButtonWidget", v.command,
			                                  Fields(Position { 0, 0 })
			                                      .Text("filename", buttons)
			                                      .Int("normalFrame", TabArt::Normal)
			                                      .Int("pressedFrame", TabArt::Pressed)
			                                      .Int("disabledFrame", TabArt::Disabled)
			                                      .Int("hoveredFrame", TabArt::Hovered)
			                                      .Text("sound", "cursor_menu_select_hd")),
			                                Label(v.command + LabelSuffix[0], v.width, height_, item.text, "$TabsInactiveTextColor", textSize_) },
			    false));
			below.push_back(v.gray.Json({ Picture(v.command + "GrayImage", all, buttons, TabArt::Disabled), Label(v.command + LabelSuffix[1], v.width, height_, item.text, "$FontColorGrey", textSize_) }, false));
			above.push_back(v.active.Json({ Picture(v.command + "ActiveImage", all, sprites.Active(v.width, height_)),
			                                  Label(v.command + LabelSuffix[2], v.width, height_, item.text, "$TabsActiveTextColor", textSize_),
			                                  Picture(v.command + "Marker", { TabArt::MarkerX(v.width), TabArt::MarkerY(height_), TabArt::MarkerWidth, TabArt::MarkerHeight }, sprites.Marker()) },
			    false));
		}
	}
	// The active tabs last, so that nothing covers the marker. All start off the screen until Bind().
	below.insert(below.end(), panel.begin(), panel.end());
	below.insert(below.end(), above.begin(), above.end());
	return Join(below);
}

void TabList::Bind(const Ui& ui, WidgetHandle panel) {
	bound_ = true;
	for (Item& item : items_) {
		if (item.page) item.page->Bind(ui, panel);
		for (Variant& v : item.variants) {
			v.idle.Bind(ui, panel);
			v.gray.Bind(ui, panel);
			v.active.Bind(ui, panel);
			(void)ui.Connect(panel, v.command);
			for (size_t state = 0; state < 3; ++state) v.labels[state] = ui.Find(panel, v.command + LabelSuffix[state]);
		}
	}
	for (size_t i = 0; i < items_.size(); ++i) SetText(ui, i, items_[i].text); // the layout can be older than the text
	Apply(ui);
}

auto TabList::OnCommand(const Ui& ui, std::string_view command) -> std::optional<size_t> {
	for (size_t i = 0; i < items_.size(); ++i) {
		for (const Variant& v : items_[i].variants) {
			if (command != v.command) continue;
			Choose(ui, i);
			return i;
		}
	}
	return std::nullopt;
}

void TabList::Choose(const Ui& ui, size_t tab) {
	if (!Usable(tab)) return;
	chosen_ = tab;
	Apply(ui);
}

auto TabList::Step(const Ui& ui, int direction) -> bool {
	if (!chosen_) return false;
	const size_t count = items_.size();
	const size_t move  = direction < 0 ? count - 1 : 1;
	for (size_t tab = (*chosen_ + move) % count; tab != *chosen_; tab = (tab + move) % count) {
		if (!Usable(tab)) continue;
		Choose(ui, tab);
		return true;
	}
	return false;
}

void TabList::SetShown(const Ui& ui, size_t tab, bool shown) {
	if (tab >= items_.size()) return;
	items_[tab].shown = shown;
	Apply(ui);
}

void TabList::SetEnabled(const Ui& ui, size_t tab, bool enabled) {
	if (tab >= items_.size()) return;
	items_[tab].enabled = enabled;
	Apply(ui);
}

void TabList::SetText(const Ui& ui, size_t tab, std::string text) {
	if (tab >= items_.size()) return;
	items_[tab].text = std::move(text);
	for (const Variant& v : items_[tab].variants) {
		for (const WidgetHandle label : v.labels) {
			if (label != NoItem) (void)ui.widgets->setText(ui.context, label, items_[tab].text.c_str());
		}
	}
}

void TabList::Arrange() {
	const auto shown = static_cast<int>(std::count_if(items_.begin(), items_.end(), [](const Item& item) { return item.shown; }));
	const auto parts = SplitWidths(width_, shown);
	size_t     slot  = 0;
	int        x     = x_;
	for (Item& item : items_) {
		if (!item.shown) continue;
		const int width = parts[slot++];
		for (Variant& v : item.variants) {
			if (v.width != width) continue;
			const Box box { x, y_, width, Height() };
			v.idle.MoveTo(box);
			v.gray.MoveTo(box);
			v.active.MoveTo(box);
		}
		x += width;
	}
}

void TabList::Apply(const Ui& ui) {
	if (!chosen_ || !Usable(*chosen_)) {
		// The nearest usable tab, to the right first.
		const size_t from = chosen_.value_or(0);
		chosen_.reset();
		for (size_t distance = 0; distance < items_.size() && !chosen_; ++distance) {
			if (Usable(from + distance)) chosen_ = from + distance;
			else if (distance <= from && Usable(from - distance)) chosen_ = from - distance;
		}
	}
	Arrange();
	if (!bound_) return;

	const auto shown = static_cast<int>(std::count_if(items_.begin(), items_.end(), [](const Item& item) { return item.shown; }));
	const auto parts = SplitWidths(width_, shown);
	size_t     slot  = 0;
	for (size_t i = 0; i < items_.size(); ++i) {
		Item&     item  = items_[i];
		const int width = item.shown ? parts[slot++] : Offscreen;
		if (item.page) item.page->Show(ui, chosen_ == i);
		for (Variant& v : item.variants) {
			const bool here   = v.width == width;
			const bool active = here && chosen_ == i;
			v.idle.Show(ui, here && item.enabled && !active);
			v.gray.Show(ui, here && !item.enabled);
			v.active.Show(ui, active);
		}
	}
}

}
