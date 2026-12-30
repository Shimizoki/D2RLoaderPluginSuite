// Buttons of the game's art at any width, at their own height: D2R scales a picture by its width, which would make it
// lower and its text smaller.
#pragma once

#include "button.hpp"
#include "card_art.hpp"
#include "icon_button.hpp"

#include <string_view>

namespace d2rl_ui::button_art {

struct Art {
	const char* key;  // part of the name of a built sprite
	const char* file;
	ButtonStyle style; // the game's own button
	int         cap;   // columns at each end that are kept
};

inline constexpr Art Small { "small", "data/hd/global/ui/frontend/hd/final/frontend_buttonsmall.sprite", SmallButton, 64 };
inline constexpr Art Medium { "med", "data/hd/global/ui/frontend/hd/final/frontend_buttonmed.sprite", OptionsButton, 64 };
inline constexpr Art Modal { "modal", "data/hd/global/ui/panel/modals/modalbutton.sprite", { R"(PANEL\Modals\ModalButton)", 531, 102, "cursor_menu_select_hd" }, 64 };

// The style of a button of this width, for Button. Built on first use. The game's own button if the art cannot be read
// or the width cannot be made, so compare its width.
auto Sized(const card_art::Source& source, const Art& art, int width) -> ButtonStyle;

// The friends list's reject button with less red around its X, 46 x 46, for a low row. Built on first use. The game's
// own button, scaled to about that size, if the art cannot be read.
auto SmallReject(const card_art::Source& source) -> RemoveArt;

// The width of a label (UTF-8) itself at the size of button text, without a scale.
auto TextWidth(const card_art::Source& source, std::string_view label) -> int;

// The width that holds a label (UTF-8) at the size of button text, with `padding` from each end of the button to it.
inline constexpr int LabelPadding = 56;
auto Width(const card_art::Source& source, const Art& art, std::string_view label, int padding = LabelPadding) -> int;

}
