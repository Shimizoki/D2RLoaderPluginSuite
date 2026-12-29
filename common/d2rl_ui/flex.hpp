// The layout rules of the setting rows. No game or SDK dependencies.
#pragma once

#include "theme.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace d2rl_ui::flex {

enum class Variant {
	Inline,  // label left, control right
	Stacked, // label on top, control below
	Leading, // checkbox left, text right
};

struct Fit {
	Variant variant;
	int     width; // of the control
};

// A row is a label with flex 1 and a minimum width, and a control with a preferred and a least width.
constexpr auto Resolve(int width, int preferred, int least) -> Fit {
	if (width - theme::ColumnGap - preferred >= theme::LabelMin) return { Variant::Inline, preferred };
	if (width - theme::ColumnGap - least >= theme::LabelMin) return { Variant::Inline, width - theme::ColumnGap - theme::LabelMin };
	return { Variant::Stacked, std::min(preferred, width - theme::Indent) };
}

// The lines that a text takes in a box of this width, by counting characters. Chinese, Japanese and Korean characters
// are wider, and a line can break between any two of them. An "@" key of a string table counts as one line, because its
// text is not known: translate it first, as Form::Localize does.
constexpr auto Lines(std::string_view text, int width, int narrow = theme::CharWidth, int broad = theme::WideCharWidth) -> int {
	if (text.starts_with('@')) return 1;
	int  lines = 1, used = 0;
	bool space = false; // before the next word
	for (size_t i = 0; i < text.size();) {
		const auto lead = static_cast<unsigned char>(text[i]);
		if (lead == '\n') {
			++lines;
			used  = 0;
			space = false;
			++i;
			continue;
		}
		if (lead == ' ') {
			space = used > 0;
			++i;
			continue;
		}
		// One wide character, or a word of the other ones. In UTF-8, the wide scripts start at the byte 0xE2.
		const bool wide   = lead >= 0xE3;
		int        length = 0;
		do {
			const auto first = static_cast<unsigned char>(text[i]);
			i += first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : first >= 0xC0 ? 2 : 1;
			length += wide ? broad : narrow;
		} while (!wide && i < text.size() && text[i] != ' ' && text[i] != '\n' && static_cast<unsigned char>(text[i]) < 0xE3);
		const int gap = space ? narrow : 0;
		if (used > 0 && used + gap + length > width) {
			++lines;
			used = length;
		} else {
			used += gap + length;
		}
		space = false;
	}
	return lines;
}

// A row is never lower than its text.
constexpr auto TextHeight(int lines, int least) -> int { return std::max(least, lines * theme::LineHeight + 2 * theme::LabelPad); }

}
