// The row of buttons at the bottom of a panel (design/text-box): centered, all of one width, the main action first.
//
//   ui::PanelShell Shell { Name, spec, { .title = ..., .footer = ui::SmallButton.height } };
//   ui::Footer     Bottom { Shell.FooterBox(), ui::SmallButton,
//       { { "Apply", Text.Ref("Apply"), Text.Get("Apply") }, { "Back", Text.Ref("Back"), Text.Get("Back") } } };
//
//   Bottom.Fit(art, ui::button_art::Small); // before Json(), for long words in any language
//   layout.Add(Bottom.Json());
//   Bottom.Bind(ui, panel);                 // after every open
//
// A click sends the name of the button, as for a Button.
#pragma once

#include "button.hpp"
#include "button_art.hpp"
#include "card_art.hpp"
#include "layout.hpp"
#include "shell_model.hpp"
#include "ui.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace d2rl_ui {

struct FooterButton {
	std::string name;
	std::string label;      // a text or a string reference
	std::string words = {}; // the words that the label shows, to measure them. Empty keeps the width of the art
};

class Footer {
public:
	// `room` is PanelShell::FooterBox(), or any box of the height of the buttons.
	Footer(const Box& room, const ButtonStyle& style, std::vector<FooterButton> buttons);

	// Makes the buttons as wide as the words need, from the art of the style. Call it again when the words change.
	void Fit(const card_art::Source& source, const button_art::Art& art);
	void SetWords(std::string_view name, std::string words); // before Fit

	auto Json() const -> std::string;
	void Bind(const Ui& ui, WidgetHandle panel);
	void SetEnabled(const Ui& ui, std::string_view name, bool enabled, bool clickable = true);

	// Of all rows. More than the room's when the buttons do not fit one row, and the rows then go up.
	auto Height() const -> int;

private:
	void Place(const ButtonStyle& style, const std::vector<Box>& places);

	Box                       room_;
	ButtonStyle               style_;
	std::vector<FooterButton> items_;
	std::vector<Box>          places_;
	std::vector<Button>       buttons_;
};

}
