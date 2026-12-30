// Builds D2R panel layouts (JSON) in code. No game or SDK dependencies, so tests can use it.
// The unit is the panel unit of the HD layouts. The origin of a Panel is the center of the screen.
#pragma once

#include "theme.hpp"

#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace d2rl_ui {

struct Position {
	int   x     = 0;
	int   y     = 0;
	float scale = 1.0F; // of the artwork
};

struct Box {
	int x      = 0;
	int y      = 0;
	int width  = 0;
	int height = 0;
};

// A size of the artwork at a scale, in whole units.
constexpr auto Scaled(int value, float scale) -> int { return static_cast<int>(static_cast<float>(value) * scale + 0.5F); }

// A JSON string with its quotes. Text can hold localized references such as "@d2r:strClose".
inline auto Quote(std::string_view text) -> std::string {
	std::string result = "\"";
	for (const char c : text) {
		if (c == '"' || c == '\\') {
			result += '\\';
			result += c;
		} else if (c == '\n') {
			result += "\\n";
		} else if (static_cast<unsigned char>(c) < 0x20) {
			char code[8] {};
			std::snprintf(code, sizeof(code), "\\u%04x", static_cast<unsigned>(c));
			result += code;
		} else {
			result += c;
		}
	}
	return result + '"';
}

// The same text for every C locale, so never a decimal comma.
inline auto Number(float value) -> std::string {
	char       text[32] {};
	const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
	return { text, end };
}

// The "fields" object of a widget.
class Fields {
public:
	// Artwork at its own size times the scale.
	explicit Fields(const Position& at) {
		Raw("rect", R"({"x":)" + std::to_string(at.x) + R"(,"y":)" + std::to_string(at.y) + R"(,"scale":)" + Number(at.scale) + "}");
	}

	explicit Fields(const Box& box) { Raw("rect", Json(box)); }

	auto Raw(std::string_view key, std::string_view json) -> Fields& {
		if (!text_.empty()) text_ += ',';
		text_ += Quote(key);
		text_ += ':';
		text_ += json;
		return *this;
	}
	auto Text(std::string_view key, std::string_view value) -> Fields& { return Raw(key, Quote(value)); }
	auto Int(std::string_view key, int value) -> Fields& { return Raw(key, std::to_string(value)); }
	auto Bool(std::string_view key, bool value) -> Fields& { return Raw(key, value ? "true" : "false"); }

	// The tooltip of a button, a checkbox or a dropdown. It can have several lines. Nothing for an empty text.
	auto Tooltip(std::string_view text) -> Fields& {
		if (text.empty()) return *this;
		return Text("tooltipString", text).Raw("tooltipStyle", R"({"fontStyle":{"options":{"newlineHandling":"standard"}},"showAfterDelay":true})");
	}

	auto Json() const -> std::string { return "{" + text_ + "}"; }

	static auto Json(const Box& box) -> std::string {
		return R"({"x":)" + std::to_string(box.x) + R"(,"y":)" + std::to_string(box.y) + R"(,"width":)" + std::to_string(box.width) + R"(,"height":)" + std::to_string(box.height) + "}";
	}

private:
	std::string text_;
};

inline auto Join(const std::vector<std::string>& items) -> std::string {
	std::string result;
	for (const auto& item : items) result += (result.empty() ? "" : ",") + item;
	return result;
}

inline auto Element(std::string_view type, std::string_view name, const Fields& fields, const std::vector<std::string>& children = {}) -> std::string {
	std::string json = R"({"type":)" + Quote(type) + R"(,"name":)" + Quote(name) + R"(,"fields":)" + fields.Json();
	if (!children.empty()) json += R"(,"children":[)" + Join(children) + "]";
	return json + "}";
}

// A plain widget around others. Children are relative to it. Move this instead of artwork that has a scale.
inline auto Container(std::string_view name, const Box& box, const std::vector<std::string>& children) -> std::string { return Element("Widget", name, Fields(box), children); }

inline auto Image(std::string_view name, const Position& at, std::string_view filename, int frame = 0, bool visible = true) -> std::string {
	Fields fields(at);
	fields.Text("filename", filename);
	if (frame != 0) fields.Int("frame", frame);
	if (!visible) fields.Bool("visible", false);
	return Element("ImageWidget", name, fields);
}

// From 0 to 1.
struct Color {
	float r = 0, g = 0, b = 0, a = 1;
};

// A plain rectangle of one color: the back of a panel or of a row, a line, a shade.
inline auto Rectangle(std::string_view name, const Box& box, const Color& color) -> std::string {
	return Element("RectangleWidget", name, Fields(box).Raw("color", "[" + Number(color.r) + "," + Number(color.g) + "," + Number(color.b) + "," + Number(color.a) + "]"));
}

// Black over a control that is disabled, where the game's own art does not look it (theme::DisabledShade). Put it after
// the control. A layout cannot hide a rectangle, so hide it in Bind().
inline auto Shade(std::string_view name, const Box& box) -> std::string { return Rectangle(name, box, { 0, 0, 0, theme::DisabledShade }); }

// How a text looks. Take one of text_style, and change a copy of it where a place needs that.
struct TextStyle {
	const char* color = "$FontColorLightGold";
	const char* size  = "$MediumFontSize";
	const char* align = "left";
	bool        ellipsis = false; // cut a text that is too long with "..."; D2R then shows all of it on hover
	const char* face     = nullptr; // such as "Formal", for the default one of the game otherwise
	int         points   = 0;       // a size as a number, in place of `size`
	bool        wrap     = false; // more lines for a text that is too long
	const char* spacing  = "$ReducedSpacing"; // nullptr for the one of the game
	const char* named    = nullptr; // a style of the game, in place of all of the above but `ellipsis`
};

// The text styles of the panels, by what the text is.
namespace text_style {

inline constexpr TextStyle Title { "$FontColorGoldYellow", "$LargeFontSize", "center" }; // of a panel
// Over a section: $StyleSettingsTitle of the Options menu, which does not wrap.
inline constexpr TextStyle Heading { "$FontColorGoldYellow", "$XLargeFontSize", "left", false, nullptr, 0, true, nullptr };
// The name of a setting or a thing: light gold, medium. The one of the game wraps, so a box of one line takes LineLabel,
// which looks the same and ends a long text in "...".
inline constexpr TextStyle Label { .named = "$StyleSettingsText" };
inline constexpr TextStyle LineLabel { "$FontColorLightGold", "$MediumFontSize", "left", true };
inline constexpr TextStyle Value { "$FontColorWhite", "$MediumFontSize", "right" }; // a number or a state
inline constexpr TextStyle Hint { "$FontColorWhite", "$SmallFontSize", "left" }; // small text that explains
inline constexpr TextStyle Status { "$FontColorWhite", "$SmallFontSize", "center" }; // what happened, or why a list is empty
inline constexpr TextStyle CardTitle { "$FontColorGoldYellow", "$MediumFontSize", "left", true }; // the name on a card or block
inline constexpr TextStyle ColumnHeader { "$FontColorGoldYellow", "$MediumLargeFontSize", "left", true, "Formal" }; // of a Table
inline constexpr TextStyle SmallColumnHeader { "$FontColorLightGold", "$SmallFontSize", "center" }; // of a grid of samples

}

inline constexpr TextStyle TitleStyle = text_style::Title;

// The "style" field of a text.
inline auto StyleJson(const TextStyle& style) -> std::string {
	if (style.named != nullptr) return Quote(style.named);
	std::string json = "{";
	if (style.face != nullptr) json += R"("fontFace":)" + Quote(style.face) + ",";
	json += R"("fontColor":)" + Quote(style.color) + R"(,"pointSize":)" + (style.points > 0 ? std::to_string(style.points) : Quote(style.size));
	if (style.spacing != nullptr) json += R"(,"spacing":)" + Quote(style.spacing);
	json += R"(,"alignment":{"h":)" + Quote(style.align) + R"(,"v":"center"})";
	if (style.wrap) json += R"(,"options":{"lineWrap":true})";
	return json + "}";
}

inline auto TextBox(std::string_view name, const Box& box, std::string_view text, const TextStyle& style = {}) -> std::string {
	Fields fields(box);
	fields.Text("text", text).Raw("style", StyleJson(style));
	if (style.ellipsis) fields.Bool("truncateWithEllipsis", true);
	return Element("TextBoxWidget", name, fields);
}

// A panel in the center of the screen that stops clicks from reaching the game below `box`.
class PanelLayout {
public:
	PanelLayout(std::string name, std::string defaultWidget, const Box& box) : name_(std::move(name)), defaultWidget_(std::move(defaultWidget)) {
		Add(Element("ClickCatcherWidget", "InputCatcher", Fields(box)));
	}

	void Add(std::string element) { children_.push_back(std::move(element)); }

	auto Json() const -> std::string {
		return R"({"type":"Panel","name":)" + Quote(name_) + R"(,"fields":{"anchor":{"x":0.5,"y":0.5},"priority":8500,"defaultWidget":)" + Quote(defaultWidget_) + R"(},"children":[)" + Join(children_) + "]}";
	}

private:
	std::string              name_;
	std::string              defaultWidget_;
	std::vector<std::string> children_;
};

}
