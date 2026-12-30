#include "button.hpp"

#include "button_art.hpp"
#include "strings.hpp"

#include <utility>
#include <vector>

namespace d2rl_ui {

namespace {

constexpr int NormalFrame   = 0;
constexpr int PressedFrame  = 1;
constexpr int DisabledFrame = 2;
constexpr int HoveredFrame  = 3;
constexpr int TextSize      = 32; // $MediumLargeFontSize, as a number because it can have a scale
constexpr int LabelInset    = 32; // the frame of the art at each end, which a label must not cover

auto BoxOf(const Position& at, const ButtonStyle& style) -> Box { return { at.x, at.y, Scaled(style.width, at.scale), Scaled(style.height, at.scale) }; }

}

Button::Button(std::string name, std::string text, const Position& at, const ButtonStyle& style)
    : name_(std::move(name)), text_(std::move(text)), style_(style), scale_(at.scale), live_(name_ + "Live", BoxOf(at, style)), still_(name_ + "Still", BoxOf(at, style)), gray_(name_ + "Gray", BoxOf(at, style)) {}

auto Button::Json() const -> std::string {
	const Position at { 0, 0, scale_ };
	const Box      all   = BoxOf(at, style_);
	const Box      inner = { Scaled(LabelInset, scale_), 0, all.width - 2 * Scaled(LabelInset, scale_), all.height };
	const std::string size = R"("pointSize":)" + std::to_string(Scaled(TextSize, scale_)) + R"(,"spacing":"$MinimumSpacing","alignment":{"h":"center","v":"center"}})";
	// The visible label, which is like $StyleFEButtonText. It is cut at the frame of the art: a button cannot be made
	// taller, so there is no second line.
	const auto label = [&](const std::string& name) {
		const std::string style = R"({"fontColor":)" + Quote(style_.textColor) + R"(,"dropShadow":"$DefaultDropShadow",)" + size;
		return Element("TextBoxWidget", name + "Label", Fields(inner).Text("text", text_).Raw("style", style).Bool("truncateWithEllipsis", true));
	};
	// The image of a button with its label.
	const auto picture = [&](const std::string& name, int frame) -> std::vector<std::string> {
		return { Image(name + "Image", at, style_.filename, frame), label(name) };
	};
	return Join({
	    gray_.Json(picture(name_ + "Gray", DisabledFrame), false),
	    still_.Json(picture(name_ + "Still", NormalFrame), false),
	    // The widget's own text cannot be seen (textColor), since it is cut only at the edge of the art. As for a
	    // dropdown, it stays so that D2R can show all of a long one on hover.
	    live_.Json({ Element("ButtonWidget", name_,
	                     Fields(at)
	                         .Text("filename", style_.filename)
	                         .Int("normalFrame", NormalFrame)
	                         .Int("pressedFrame", PressedFrame)
	                         .Int("disabledFrame", DisabledFrame)
	                         .Int("hoveredFrame", HoveredFrame)
	                         .Text("textString", text_)
	                         .Raw("text/style", "{" + size)
	                         .Bool("text/truncateWithEllipsis", true)
	                         .Raw("textColor", "[0,0,0,0]")
	                         .Raw("tooltipStyle", R"({"showAfterDelay":true})") // Bind() gives a cut label its tooltip
	                         .Text("sound", style_.sound)),
	        label(name_ + "Live") }),
	});
}

void Button::Bind(const Ui& ui, WidgetHandle panel) {
	live_.Bind(ui, panel);
	still_.Bind(ui, panel);
	gray_.Bind(ui, panel);
	ShowOnHover(ui, ui.Connect(panel, name_));
}

// A label that is cut gets all of it as its tooltip. It is measured here, after an open, because the font of the game
// cannot be read while the plugins load.
void Button::ShowOnHover(const Ui& ui, WidgetHandle button) const {
	if (button == NoItem || ui.context == nullptr || !D2RL::HasWidgetServiceField(ui.widgets, D2RL::WidgetServiceSetTooltipTextFieldEnd) || ui.widgets->setTooltipText == nullptr) return;
	const std::string label = LoadedStrings != nullptr ? LoadedStrings->Shown(text_) : text_;
	if (label.starts_with("@")) return; // a reference that cannot be looked up
	const D2RL::ResourceService* resources = nullptr;
	if (ui.context->QueryService(&resources) != D2RL::ServiceQueryResult::Success) return;
	const int room = style_.width - 2 * LabelInset; // without the scale, as is the text
	if (button_art::TextWidth({ ui.context, resources, ui.target }, label) > room) (void)ui.widgets->setTooltipText(ui.context, button, label.c_str());
}

void Button::SetEnabled(const Ui& ui, bool enabled, bool clickable) {
	live_.Show(ui, enabled && clickable);
	still_.Show(ui, enabled && !clickable);
	gray_.Show(ui, !enabled);
}

}
