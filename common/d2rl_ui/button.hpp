#pragma once

#include "layout.hpp"
#include "placeable.hpp"
#include "ui.hpp"

#include <string>

namespace d2rl_ui {

struct ButtonStyle {
	const char* filename; // four frames: normal, pressed, disabled, hovered
	int         width;
	int         height;
	const char* sound     = "select";
	const char* textColor = "$LightButtonTextColor";
};

// Apply, Default, and Discard in the Options menu.
inline constexpr ButtonStyle OptionsButton { R"(FrontEnd\HD\Final\FrontEnd_ButtonMed)", 472, 118 };
inline constexpr ButtonStyle SmallButton { R"(FrontEnd\HD\Final\FrontEnd_ButtonSmall)", 366, 93, "cursor_menu_select_hd" };

// Two images are at the same place as the button: one is gray, and one looks like the button. Only one of the three is on
// the screen. The reasons:
//   - The SDK can change only the normal art of a button. One that is disabled by its own click still has the mouse on it,
//     so it can keep the hovered art and never look gray.
//   - A disabled button can still take the mouse wheel, for example from a dropdown list above it. An image does not.
class Button {
public:
	// A label that is too long for the button is cut with "...", and hovering shows all of it.
	Button(std::string name, std::string text, const Position& at, const ButtonStyle& style = OptionsButton);

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);

	// A disabled button is gray and takes no clicks. Without `clickable`, an enabled button keeps its normal art but does
	// not take the mouse, for example below an open dropdown list.
	void SetEnabled(const Ui& ui, bool enabled, bool clickable = true);

private:
	void ShowOnHover(const Ui& ui, WidgetHandle button) const;

	std::string name_;
	std::string text_;
	ButtonStyle style_;
	float       scale_;
	Placeable   live_;
	Placeable   still_;
	Placeable   gray_;
};

}
