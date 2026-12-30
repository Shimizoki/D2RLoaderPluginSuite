#include "text_input.hpp"

#include "dropdown.hpp"
#include "game_art.hpp"
#include "input_art.hpp"

#include <utility>

namespace d2rl_ui {

namespace {

constexpr int PadLeft = 32, PadRight = 16;

// Of the text, and of the placeholder with the alpha of the Chronicle search.
constexpr char Font[]  = R"({"fontFace":"BlizzardGlobal","alignment":{"v":"center"},"pointSize":24,"fontColor":{"r":255,"g":255,"b":255,"a":255}})";
constexpr char Faint[] = R"({"fontFace":"BlizzardGlobal","alignment":{"h":"left","v":"center"},"pointSize":24,"fontColor":{"r":255,"g":255,"b":255,"a":84}})";

auto Inside(const Ui& ui, WidgetHandle widget, const D2RL::Widgets::Point& point) -> bool {
	D2RL::Widgets::ScreenRect box {};
	return ui.widgets->getWidgetScreenRect(ui.context, widget, &box) == Ok && point.x >= box.x && point.x < box.x + box.width && point.y >= box.y && point.y < box.y + box.height;
}

}

TextInput::TextInput(std::string id, const Box& box, std::string placeholder, int maxLength)
    : id_(std::move(id)), placeholder_(std::move(placeholder)), box_(box), maxLength_(maxLength) {}

void TextInput::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	context_   = context;
	resources_ = resources;
	pluginId_  = pluginId;
}

auto TextInput::Json() const -> std::string {
	const Box text { box_.x + PadLeft, box_.y, box_.width - PadLeft - PadRight, box_.height };
	Fields    input(text);
	input.Raw("backgroundColor", R"({"r":0,"g":0,"b":0,"a":0})").Int("maxStringLength", maxLength_).Bool("canInsertNewlines", false).Bool("imeEnabled", true);
	input.Text("fontType", "12ptF").Raw("fontStyle", Font);
	return Join({
	    // The picture is set after the panel opens, when the game's files can be read.
	    Image(id_ + "Frame", { box_.x, box_.y }, R"(PANEL\Loot_Filter\LootFilter_InputSlot)", 0, false),
	    // Our own placeholder, because the game does not cut its hint to the box.
	    Element("TextBoxWidget", id_ + "Hint", Fields(text).Text("text", placeholder_).Raw("style", Faint).Bool("truncateWithEllipsis", true)),
	    Element("InputTextBoxWidget", id_, input),
	    Element("RectangleWidget", id_ + "Shade", Fields(box_).Raw("color", "[0,0,0,0.55]")),
	});
}

void TextInput::Bind(const Ui& ui, WidgetHandle panel) {
	input_   = ui.Find(panel, id_);
	frame_   = ui.Find(panel, id_ + "Frame");
	hint_    = ui.Find(panel, id_ + "Hint");
	shade_   = ui.Find(panel, id_ + "Shade");
	covered_ = false;
	if (sprite_.empty()) {
		const Bitmap slot = input_art::Slot(DecodeSprite(game_art::ReadFile(context_, resources_, input_art::SlotFile), true), box_.width, box_.height);
		if (slot.width != 0) sprite_ = game_art::Register(context_, resources_, pluginId_.c_str(), "slot_" + std::to_string(box_.width) + "x" + std::to_string(box_.height), slot);
	}
	// The picture reaches a little further than the box, for the shadow and the ornaments.
	const D2RL::Widgets::Rect rect { box_.x - input_art::MarginX / 2, box_.y - input_art::MarginY / 2, box_.width + input_art::MarginX, box_.height + input_art::MarginY };
	if (sprite_.empty() || ui.widgets->setImageSprite(ui.context, frame_, sprite_.c_str(), &rect) != Ok || ui.widgets->setWidgetVisible(ui.context, frame_, true) != Ok) {
		ui.context->LogWarn(("Text boxes: could not show the frame of " + id_).c_str());
	}
	SetEnabled(ui, true); // also hides the shade: a layout does not
	(void)ui.widgets->setInputText(ui.context, input_, value_.c_str());
	ShowHint(ui);
}

auto TextInput::Frame(const Ui& ui, const Mouse& mouse) -> bool {
	// A press on an open dropdown list is not for this box. The game can have closed the list when the press is seen.
	const bool open    = Dropdown::OpenList(ui) != NoItem;
	const bool pressed = mouse.Pressed() && !open && !covered_;
	covered_           = open;
	if (const auto point = pressed ? mouse.Position(ui) : std::nullopt) {
		// The frame is wider than the input, so a press on its edges counts too.
		if (enabled_ && Inside(ui, frame_, *point)) {
			if (D2RL::HasWidgetServiceField(ui.widgets, D2RL::WidgetServiceFocusWidgetFieldEnd)) (void)ui.widgets->focusWidget(ui.context, input_);
		} else {
			D2RL::Widgets::State state {};
			if (ui.widgets->getWidgetState(ui.context, input_, &state) == Ok && state.focused && D2RL::HasWidgetServiceField(ui.widgets, D2RL::WidgetServiceClearFocusFieldEnd)) {
				(void)ui.widgets->clearFocus(ui.context);
			}
		}
	}
	char     text[1024] {};
	uint32_t size = 0;
	if (ui.widgets->getInputText(ui.context, input_, text, sizeof(text), &size) != Ok || value_ == text) return false;
	value_ = text;
	ShowHint(ui);
	return true;
}

void TextInput::SetValue(const Ui& ui, std::string_view value) {
	value_ = value;
	(void)ui.widgets->setInputText(ui.context, input_, value_.c_str());
	ShowHint(ui);
}

void TextInput::SetEnabled(const Ui& ui, bool on) {
	enabled_ = on;
	(void)ui.widgets->setWidgetEnabled(ui.context, input_, on);
	(void)ui.widgets->setWidgetVisible(ui.context, shade_, !on);
}

void TextInput::ShowHint(const Ui& ui) const { (void)ui.widgets->setWidgetVisible(ui.context, hint_, value_.empty()); }

}
