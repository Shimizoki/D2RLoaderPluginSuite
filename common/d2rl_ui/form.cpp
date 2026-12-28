#include "form.hpp"

#include <d2rl_ui/game_art.hpp>
#include <d2rl_ui/sprite.hpp>

#include <algorithm>
#include <ranges>
#include <utility>

namespace d2rl_ui::form {

namespace {

constexpr const char* DividerArt  = R"(PauseMenu\Divider)";
constexpr const char* DividerFile = "data/hd/global/ui/pausemenu/divider.sprite";
constexpr const char* CardArt    = R"(PANEL\Loot_Filter\Slot_Large_List)";
constexpr const char* CardFile   = "data/hd/global/ui/panel/loot_filter/slot_large_list.sprite";
// $StyleSettingsTitle of the Options menu, which does not wrap.
constexpr const char* TitleStyle = R"({"fontColor":"$FontColorGoldYellow","pointSize":"$XLargeFontSize","alignment":{"h":"left","v":"center"},"options":{"lineWrap":true}})";

struct ControlSize {
	int preferred, least, height;
};

auto SizeOf(const Node& node) -> ControlSize {
	switch (node.kind) {
	case Node::Kind::Slider:
		return { node.valueWidth + Scaled(slider::Width, theme::SliderScale), node.valueWidth + Scaled(slider::Width, theme::SliderMinScale), Scaled(slider::Height, theme::SliderScale) };
	case Node::Kind::Select: return { d2rl_ui::Dropdown::Width, 360, d2rl_ui::Dropdown::Height };
	case Node::Kind::Action: {
		const int width = Scaled(SmallButton.width, theme::ButtonScale);
		return { width, width, Scaled(SmallButton.height, theme::ButtonScale) };
	}
	case Node::Kind::Text: return { 0, 0, 0 };
	case Node::Kind::Value: return { theme::ValueWidth, theme::ValueWidth, theme::Row };
	default: return { d2rl_ui::Checkbox::Size, d2rl_ui::Checkbox::Size, d2rl_ui::Checkbox::Size };
	}
}

auto Both(const When& first, const When& second) -> bool { return (!first || first()) && (!second || second()); }

// Put after the control, so that it is above it.
auto Shade(const std::string& name, const Box& box) -> std::string {
	return Element("RectangleWidget", name, Fields(box).Raw("color", "[0,0,0," + Number(theme::DisabledShade) + "]").Bool("visible", false));
}

auto Leaf(Node::Kind kind, std::string id, std::string label) -> Node {
	Node node;
	node.kind  = kind;
	node.id    = std::move(id);
	node.label = std::move(label);
	return node;
}

}

auto Section(std::string title, std::vector<Node> rows) -> Node {
	Node node     = Leaf(Node::Kind::Section, {}, std::move(title));
	node.children = std::move(rows);
	return node;
}

auto Group(int columns, std::vector<Node> rows) -> Node {
	Node node     = Leaf(Node::Kind::Group, {}, {});
	node.columns  = std::max(1, columns);
	node.children = std::move(rows);
	return node;
}

auto Toggle(std::string id, std::string label, Bool value) -> Node {
	Node node = Leaf(Node::Kind::Toggle, std::move(id), std::move(label));
	node.flag = std::move(value);
	return node;
}

auto Slider(std::string id, std::string label, const Range& range, d2rl_ui::Slider::Format format, Int value) -> Node {
	Node node   = Leaf(Node::Kind::Slider, std::move(id), std::move(label));
	node.range  = range;
	node.format = std::move(format);
	node.number = std::move(value);
	return node;
}

auto Select(std::string id, std::string label, std::vector<std::string> items, Int value) -> Node {
	Node node   = Leaf(Node::Kind::Select, std::move(id), std::move(label));
	node.items  = std::move(items);
	node.number = std::move(value);
	return node;
}

auto Action(std::string id, std::string label, std::string button, std::function<void()> action) -> Node {
	Node node   = Leaf(Node::Kind::Action, std::move(id), std::move(label));
	node.button = std::move(button);
	node.action = std::move(action);
	return node;
}

auto Value(std::string id, std::string label, std::function<std::string()> text) -> Node {
	Node node = Leaf(Node::Kind::Value, std::move(id), std::move(label));
	node.text = std::move(text);
	return node;
}

auto Text(std::string id, std::string text) -> Node { return Leaf(Node::Kind::Text, std::move(id), std::move(text)); }

Form::Form(std::string id, const Box& box, std::vector<Node> nodes, const Metrics& metrics) : id_(std::move(id)), box_(box), metrics_(metrics) {
	// Sections and, in them, rows and groups of rows. Rows outside of a section are in one without a title.
	const auto addEntry = [&](Block& block, Node& node) {
		Entry entry;
		if (node.kind == Node::Kind::Group) {
			entry.columns = node.columns;
			entry.visible = node.visible;
			entry.enabled = node.enabled;
			for (Node& child : node.children) entry.rows.push_back({ .node = std::move(child) });
		} else {
			entry.rows.push_back({ .node = std::move(node) });
		}
		block.entries.push_back(std::move(entry));
	};
	bool loose = false; // the last block takes rows without a section
	for (Node& node : nodes) {
		const bool section = node.kind == Node::Kind::Section;
		if (section || !loose) {
			Block block;
			block.name = id_ + "_Section" + std::to_string(blocks_.size());
			if (section) {
				block.title   = node.label;
				block.visible = node.visible;
				block.enabled = node.enabled;
			}
			blocks_.push_back(std::move(block));
		}
		loose = !section;
		if (!section) addEntry(blocks_.back(), node);
		else for (Node& child : node.children) addEntry(blocks_.back(), child);
	}

	Layout();
}

void Form::SetTranslation(std::function<Words(const std::string&)> translate) {
	translate_ = std::move(translate);
	Layout();
}

auto Form::Translated(const std::string& key) const -> Words { return translate_ && !key.empty() ? translate_(key) : Words { key, key }; }

void Form::Layout() {
	// The inline rows of a form share one column for their controls, as wide as the widest of them.
	int column = 0;
	for (Block& block : blocks_) {
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) {
				const ControlSize size    = SizeOf(row.node);
				const bool        leading = row.node.kind == Node::Kind::Toggle && entry.columns > 1;
				row.name                  = id_ + "_" + row.node.id;
				row.width                 = box_.width / entry.columns;
				const flex::Fit fit       = flex::Resolve(row.width - (row.node.card ? theme::CardPadding : 0), size.preferred, size.least);
				row.variant               = row.node.layout.value_or(leading ? flex::Variant::Leading : fit.variant);
				if (row.variant == flex::Variant::Inline && entry.columns == 1 && row.node.kind != Node::Kind::Text) column = std::max(column, fit.width);
			}
		}
	}
	for (Block& block : blocks_) {
		if (!block.title.empty()) {
			const int lines  = flex::Lines(Translated(block.title).text, box_.width, theme::TitleCharWidth, theme::TitleWideCharWidth);
			block.headHeight = metrics_.head + (lines - 1) * theme::TitleLineHeight;
			block.head.emplace(block.name, Box { box_.x, box_.y, box_.width, block.headHeight });
		}
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) Build(row, entry.columns == 1 ? column : 0);
		}
	}
	// A form can be a global object, made while the DLL loads. Asking for visibility then can crash the load.
	Arrange(false);
}

// Makes the control and the label of a row, at places relative to the row.
void Form::Build(Row& row, int controlColumn) {
	const Node&       node = row.node;
	const ControlSize size = SizeOf(node);
	const int         pad  = node.card ? theme::CardPadding : 0;
	const flex::Fit   fit  = flex::Resolve(row.width - pad, size.preferred, size.least);
	const Words       words = Translated(node.label);
	const auto        lines = [&](int width) { return node.labelLines > 0 ? node.labelLines : flex::Lines(words.text, width); };
	row.children.clear();

	// The place of the control: its left side, top, and width.
	int width = std::min(fit.width, size.preferred), x = 0, y = 0;
	Box label {};
	if (node.kind == Node::Kind::Text) {
		row.height = std::max(44, lines(row.width) * theme::LineHeight + 6);
		label      = { 0, 0, row.width, row.height };
	} else if (row.variant == flex::Variant::Leading) {
		label        = { pad + theme::LeadingText, 0, row.width - pad - theme::LeadingText, 0 };
		row.height   = flex::TextHeight(lines(label.width), node.card ? theme::CardHeight : std::min(theme::RowDense, metrics_.row));
		label.height = row.height;
		x            = pad;
		y            = (row.height - size.height) / 2;
	} else if (row.variant == flex::Variant::Stacked) {
		width        = std::min(size.preferred, row.width - pad - theme::Indent);
		label        = { pad, 0, row.width - pad, std::max(theme::FieldOffset, lines(row.width - pad) * theme::LineHeight + 16) };
		x            = pad + theme::Indent;
		y            = label.height;
		row.height   = label.height + size.height + theme::StackedPad;
	} else {
		// In a group, a control is at the right side of its cell.
		const int column = controlColumn > 0 ? controlColumn : fit.width;
		const int left   = row.width - column; // of the control column
		width            = std::min(width, column);
		x                = left + (column - width) / 2;
		label            = { pad, 0, x - theme::ColumnGap - pad, 0 };
		row.height       = flex::TextHeight(lines(label.width), node.card ? theme::CardHeight : metrics_.row);
		label.height     = row.height;
		y                = (row.height - size.height) / 2;
	}

	row.place.emplace(row.name + "Row", Box { box_.x, box_.y, row.width, row.height });
	if (node.card) row.children.push_back(Element("ImageWidget", row.name + "Card", Fields(Box { 0, 0, row.width, theme::CardHeight }).Text("filename", CardArt).Bool("visible", false)));
	row.children.push_back(Element("TextBoxWidget", row.name + "Label", Fields(label).Text("text", words.ref).Raw("style", node.kind == Node::Kind::Text
	    ? R"({"fontColor":"$FontColorWhite","pointSize":"$SmallFontSize","alignment":{"h":"left","v":"center"},"options":{"lineWrap":true}})"
	    : R"("$StyleSettingsText")")));
	// The SDK cannot change the color of a text, so the gray one is a second text box.
	Fields off(label);
	off.Text("text", words.ref).Raw("style", R"({"fontColor":"$FontColorGray","pointSize":"$MediumFontSize","spacing":"$ReducedSpacing","alignment":{"h":"left","v":"center"},"options":{"lineWrap":true}})").Bool("visible", false);
	row.children.push_back(Element("TextBoxWidget", row.name + "LabelOff", off));
	if (node.title) {
		row.title.emplace(row.name + "Label");
		row.titleOff.emplace(row.name + "LabelOff");
	}

	switch (node.kind) {
	case Node::Kind::Toggle:
		row.checkbox.emplace(row.name, x, y, Translated(node.tooltip).ref);
		row.children.push_back(row.checkbox->Json());
		break;
	case Node::Kind::Slider: {
		const int   track = std::min(Scaled(slider::Width, theme::SliderScale), width - node.valueWidth);
		const float scale = static_cast<float>(track) / slider::Width;
		const int   left  = row.variant == flex::Variant::Inline ? x + (width - node.valueWidth - track) / 2 : x;
		row.slider.emplace(row.name, Position { left + node.valueWidth, y, scale }, node.range, node.format, Translated(node.tooltip).ref, node.valueWidth);
		row.children.push_back(row.slider->Json());
		// The value on the left, too.
		row.children.push_back(Shade(row.name + "Shade", { left, y, node.valueWidth + Scaled(slider::Width, scale), Scaled(slider::Height, scale) }));
		break;
	}
	case Node::Kind::Select: {
		std::vector<std::string> items;
		for (const std::string& item : node.items) items.push_back(Translated(item).ref);
		row.dropdown.emplace(row.name, x, y, std::move(items), width);
		row.dropdown->SetTooltip(Translated(node.tooltip).ref);
		row.children.push_back(row.dropdown->Json());
		row.children.push_back(Shade(row.name + "Shade", { x, y, width, d2rl_ui::Dropdown::Height }));
		break;
	}
	case Node::Kind::Action:
		row.button.emplace(row.name, Translated(node.button).ref, Position { x, y, theme::ButtonScale }, SmallButton);
		row.children.push_back(row.button->Json());
		break;
	case Node::Kind::Value:
		row.value.emplace(row.name);
		row.children.push_back(Element("TextBoxWidget", row.name, Fields(Box { x, y, width, size.height }).Text("text", "").Text("style", "$StyleSettingsNumeric")));
		break;
	default: break;
	}
}

void Form::Arrange(bool ask) {
	int y = 0;
	for (Block& block : blocks_) {
		const bool blockShown = !ask || !block.visible || block.visible();
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) row.shown = blockShown && (!ask || Both(entry.visible, row.node.visible));
		}
		const bool any = std::ranges::any_of(block.entries, [](const Entry& entry) { return std::ranges::any_of(entry.rows, &Row::shown); });
		if (!any) continue;
		if (y > 0) y += metrics_.gap;
		if (block.head) {
			block.head->MoveTo({ box_.x, box_.y + y, box_.width, block.headHeight });
			y += block.headHeight;
		}
		for (Entry& entry : block.entries) {
			int cell = 0, tallest = 0;
			for (Row& row : entry.rows) {
				if (!row.shown) continue;
				row.place->MoveTo({ box_.x + cell * row.width, box_.y + y, row.width, row.height });
				tallest = std::max(tallest, row.height);
				if (++cell == entry.columns) {
					y += tallest;
					cell = tallest = 0;
				}
			}
			y += tallest;
		}
	}
	height_ = y;
}

void Form::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	context_   = context;
	resources_ = resources;
	pluginId_  = pluginId;
}

auto Form::Json() const -> std::string {
	std::vector<std::string> parts;
	for (const Block& block : blocks_) {
		if (block.head) {
			parts.push_back(block.head->Json({
			    Element("TextBoxWidget", block.name + "Title", Fields(Box { 0, 0, box_.width, block.headHeight }).Text("text", Translated(block.title).ref).Raw("style", TitleStyle)),
			    Element("ImageWidget", block.name + "Divider", Fields(Box { 0, block.headHeight - 10, box_.width, theme::Divider }).Text("filename", DividerArt)),
			}));
		}
		for (const Entry& entry : block.entries) {
			for (const Row& row : entry.rows) parts.push_back(row.place->Json(row.children, row.shown));
		}
	}
	// From the bottom up, so that what opens downwards is above the rows below it.
	std::ranges::reverse(parts);
	return Join(parts);
}

// A picture of the game at another width. D2R does not fit it to the box of the widget, so this cuts it and does not
// stretch it. The widget keeps what it has if the picture can't be read.
void Form::CutArt(const Ui& ui, WidgetHandle panel, const std::string& widget, const char* file, const Box& place, const std::string& name, std::string& sprite) const {
	if (sprite.empty()) {
		if (context_ == nullptr || !game_art::CanRead(context_, resources_)) return;
		const std::vector<uint8_t> bytes = game_art::ReadFile(context_, resources_, file);
		const Bitmap               sheet = DecodeSprite(bytes, true);
		const int                  frame = bytes.size() < SpriteHeaderSize ? 0 : bytes[6] | (bytes[7] << 8);
		const Bitmap               cut   = sheet.height == place.height ? CutEnds(sheet, frame, place.width) : Bitmap {};
		if (cut.width == 0) {
			ui.context->LogWarn(("No art for " + widget + ": the picture could not be read, or is not the expected size.").c_str());
			return;
		}
		sprite = game_art::Register(context_, resources_, pluginId_, name + "_" + std::to_string(place.width), cut);
		if (sprite.empty()) return;
	}
	const D2RL::Widgets::Rect rect { place.x, place.y, place.width, place.height };
	const WidgetHandle        target = ui.Find(panel, widget);
	if (ui.widgets->setImageSprite(ui.context, target, sprite.c_str(), &rect) != Ok || ui.widgets->setWidgetVisible(ui.context, target, true) != Ok) {
		ui.context->LogWarn(("Could not show the art of " + widget).c_str());
	}
}

void Form::SetItems(std::string_view row, std::vector<std::string> items) {
	const std::string name = id_ + "_" + std::string(row);
	for (Block& block : blocks_) {
		for (Entry& entry : block.entries) {
			for (Row& each : entry.rows) {
				if (each.name != name || !each.dropdown) continue;
				each.node.items = std::move(items);
				Layout();
				return;
			}
		}
	}
}

void Form::Reformat() {
	for (Block& block : blocks_) {
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) {
				if (row.slider) row.slider->SetRange(row.range.value_or(row.node.range));
			}
		}
	}
}

auto Form::MouseOnList(const Ui& ui, const Mouse& mouse) const -> bool {
	for (const Block& block : blocks_) {
		for (const Entry& entry : block.entries) {
			for (const Row& row : entry.rows) {
				if (row.shown && row.dropdown && row.dropdown->MouseOnList(ui, mouse)) return true;
			}
		}
	}
	return false;
}

void Form::Bind(const Ui& ui, WidgetHandle panel) {
	listOpen_ = false;
	held_     = false;
	for (Block& block : blocks_) {
		if (block.head) {
			block.head->Bind(ui, panel);
			CutArt(ui, panel, block.name + "Divider", DividerFile, { 0, block.headHeight - 10, box_.width, theme::Divider }, "form_divider", block.divider);
		}
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) {
				row.place->Bind(ui, panel);
				row.label    = ui.Find(panel, row.name + "Label");
				row.labelOff = ui.Find(panel, row.name + "LabelOff");
				if (row.slider || row.dropdown) row.shade = ui.Find(panel, row.name + "Shade");
				row.enabled.reset();
				row.range.reset();
				if (row.title) row.title->Bind(ui, panel);
				if (row.titleOff) row.titleOff->Bind(ui, panel);
				if (row.checkbox) row.checkbox->Bind(ui, panel);
				if (row.slider) row.slider->Bind(ui, panel);
				if (row.dropdown) row.dropdown->Bind(ui, panel);
				if (row.button) row.button->Bind(ui, panel);
				if (row.value) row.value->Bind(ui, panel);
				if (row.node.card) CutArt(ui, panel, row.name + "Card", CardFile, { 0, 0, row.width, theme::CardHeight }, "form_card", row.sprite);
			}
		}
	}
	Refresh(ui);
	// Long translations make rows higher. Say so, because the rows below are then out of the panel.
	if (height_ > box_.height) ui.context->LogWarn(("The rows of " + id_ + " are " + std::to_string(height_ - box_.height) + " px higher than their place.").c_str());
}

void Form::Refresh(const Ui& ui) {
	Arrange();
	for (Block& block : blocks_) {
		const bool any = std::ranges::any_of(block.entries, [](const Entry& entry) { return std::ranges::any_of(entry.rows, &Row::shown); });
		if (block.head) block.head->Show(ui, any);
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) {
				row.place->Show(ui, row.shown);
				if (!row.shown) continue;
				const bool enabled = Both(block.enabled, entry.enabled) && (!row.node.enabled || row.node.enabled());
				if (row.enabled != enabled) {
					(void)ui.widgets->setWidgetVisible(ui.context, row.label, enabled);
					(void)ui.widgets->setWidgetVisible(ui.context, row.labelOff, !enabled);
					if (row.checkbox) row.checkbox->SetEnabled(ui, enabled);
					if (row.dropdown) row.dropdown->SetEnabled(ui, enabled);
					if (row.shade != NoItem) (void)ui.widgets->setWidgetVisible(ui.context, row.shade, !enabled);
					row.enabled = enabled;
				}
				if (row.title) {
					const std::string text = row.node.title();
					row.title->Set(ui, text);
					row.titleOff->Set(ui, text);
				}
				if (row.slider && row.node.limits) {
					const Range now = row.node.limits();
					if (!row.range || row.range->min != now.min || row.range->max != now.max || row.range->last != now.last) {
						row.range = now;
						row.slider->SetRange(now);
					}
				}
				if (row.slider) row.slider->SetEnabled(ui, enabled);
				if (row.button) row.button->SetEnabled(ui, enabled, !listOpen_);
				if (row.checkbox) row.checkbox->Set(ui, row.node.flag.get());
				if (row.slider) row.slider->Set(ui, row.node.number.get());
				if (row.dropdown && !listOpen_) (void)row.dropdown->Select(ui, row.node.number.get());
				if (row.value) row.value->Set(ui, row.node.text());
			}
		}
	}
}

auto Form::Frame(const Ui& ui, const Mouse& mouse) -> bool {
	auto rows = blocks_ | std::views::transform(&Block::entries) | std::views::join | std::views::transform(&Entry::rows) | std::views::join;

	const bool was = listOpen_;
	listOpen_      = false;
	for (Row& row : rows) {
		if (!row.dropdown) continue;
		row.dropdown->Update(ui);
		listOpen_ = listOpen_ || row.dropdown->IsOpen(ui);
	}
	// The press that chose from a list must not also move a slider below it.
	if (was && !listOpen_) {
		held_ = true;
		Refresh(ui);
	}
	if (!mouse.Down()) held_ = false;
	bool changed = false;
	for (Row& row : rows) {
		if (!row.shown) continue;
		const bool enabled = row.enabled.value_or(true);
		if (row.button) row.button->SetEnabled(ui, enabled, !listOpen_);
		if (!row.slider || !enabled || listOpen_ || held_) continue;
		int value = row.node.number.get();
		if (row.slider->Drag(ui, mouse, value)) {
			row.node.number.set(value);
			changed = true;
		}
	}
	if (changed) Refresh(ui);
	return changed;
}

auto Form::OnCommand(const Ui& ui, std::string_view command) -> bool {
	for (Block& block : blocks_) {
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) {
				const bool enabled = row.shown && row.enabled.value_or(true);
				if (row.slider) {
					int value = row.node.number.get();
					if (!row.slider->OnCommand(command, value)) continue;
					if (enabled) row.node.number.set(value);
				} else if (command != row.name) {
					continue;
				} else if (enabled && (row.dropdown || !listOpen_)) { // a click on a list can reach what is below it
					if (row.checkbox) row.node.flag.set(row.checkbox->Checked(ui, row.node.flag.get()));
					if (row.dropdown) {
						if (const auto selected = row.dropdown->Selected(ui)) row.node.number.set(*selected);
					}
					if (row.button && row.node.action) row.node.action();
				}
				Refresh(ui);
				return true;
			}
		}
	}
	return false;
}

void Form::Closed(const Ui& ui) {
	for (Block& block : blocks_) {
		for (Entry& entry : block.entries) {
			for (Row& row : entry.rows) {
				if (row.dropdown) row.dropdown->Closed(ui);
			}
		}
	}
}

}
