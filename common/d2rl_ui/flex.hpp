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

// The lines that a text takes in a box of this width, by counting characters. An "@" key of a string table counts as
// one line, because its text is not known.
constexpr auto Lines(std::string_view text, int width) -> int {
	if (text.starts_with('@')) return 1;
	const auto fit   = static_cast<size_t>(std::max(1, width / theme::CharWidth));
	int        lines = 1;
	size_t     used  = 0;
	for (size_t start = 0; start < text.size();) {
		const size_t end    = std::min(text.find(' ', start), text.size());
		const size_t length = end - start;
		if (used > 0 && used + 1 + length > fit) {
			++lines;
			used = length;
		} else {
			used += (used > 0 ? 1 : 0) + length;
		}
		start = end + 1;
	}
	return lines;
}

// A row is never lower than its text.
constexpr auto TextHeight(int lines, int least) -> int { return std::max(least, lines * theme::LineHeight + 2 * theme::LabelPad); }

}
