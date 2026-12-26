#include "button.hpp"

#include <utility>
#include <vector>

namespace d2rl_ui {

namespace {

constexpr int NormalFrame   = 0;
constexpr int PressedFrame  = 1;
constexpr int DisabledFrame = 2;
constexpr int HoveredFrame  = 3;
constexpr int TextSize      = 32; // $MediumLargeFontSize, as a number because it can have a scale

auto BoxOf(const Position& at, const ButtonStyle& style) -> Box { return { at.x, at.y, Scaled(style.width, at.scale), Scaled(style.height, at.scale) }; }

}

Button::Button(std::string name, std::string text, const Position& at, const ButtonStyle& style)
    : name_(std::move(name)), text_(std::move(text)), style_(style), scale_(at.scale), live_(name_ + "Live", BoxOf(at, style)), still_(name_ + "Still", BoxOf(at, style)), gray_(name_ + "Gray", BoxOf(at, style)) {}

auto Button::Json() const -> std::string {
	const Position at { 0, 0, scale_ };
	// The image of a button with its text, which is the same as $StyleFEButtonText.
	const auto picture = [&](const std::string& name, int frame) -> std::vector<std::string> {
		const std::string style = R"({"fontColor":)" + Quote(style_.textColor) + R"(,"pointSize":)" + std::to_string(Scaled(TextSize, scale_)) + R"(,"dropShadow":"$DefaultDropShadow","spacing":"$MinimumSpacing","alignment":{"h":"center","v":"center"}})";
		return { Image(name + "Image", at, style_.filename, frame), Element("TextBoxWidget", name + "Label", Fields(BoxOf(at, style_)).Text("text", text_).Raw("style", style)) };
	};
	return Join({
	    gray_.Json(picture(name_ + "Gray", DisabledFrame), false),
	    still_.Json(picture(name_ + "Still", NormalFrame), false),
	    live_.Json({ Element("ButtonWidget", name_,
	        Fields(at)
	            .Text("filename", style_.filename)
	            .Int("normalFrame", NormalFrame)
	            .Int("pressedFrame", PressedFrame)
	            .Int("disabledFrame", DisabledFrame)
	            .Int("hoveredFrame", HoveredFrame)
	            .Text("textString", text_)
	            .Text("text/style", "$StyleFEButtonText")
	            .Text("textColor", style_.textColor)
	            .Text("sound", style_.sound)) }),
	});
}

void Button::Bind(const Ui& ui, WidgetHandle panel) {
	live_.Bind(ui, panel);
	still_.Bind(ui, panel);
	gray_.Bind(ui, panel);
	(void)ui.Connect(panel, name_);
}

void Button::SetEnabled(const Ui& ui, bool enabled, bool clickable) {
	live_.Show(ui, enabled && clickable);
	still_.Show(ui, enabled && !clickable);
	gray_.Show(ui, !enabled);
}

}
