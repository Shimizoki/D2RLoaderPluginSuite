#include "dropdown_scrollbar.hpp"

#include <cmath>
#include <cstdio>
#include <utility>

namespace d2rl_ui {

namespace {

constexpr float MaxDistance = 60; // from the dropdown to the top of its list, in panel units

}

void DropdownScrollbar::Correct(const Ui& ui, WidgetHandle list, const D2RL::Widgets::ScreenRect& box, float scale) {
	if (ignore_ || scale <= 0) return;
	if (!found_) {
		constexpr const char* Names[] { "ScrollBarBackground", "ScrollController" };
		for (size_t i = 0; i < parts_.size(); ++i) {
			parts_[i].widget = ui.Find(list, Names[i]);
			if (parts_[i].widget == NoItem || ui.widgets->getWidgetRect(ui.context, parts_[i].widget, &parts_[i].original) != Ok) {
				ignore_ = true;
				return;
			}
		}
	}

	D2RL::Widgets::ScreenRect track {};
	D2RL::Widgets::ScreenRect bar {};
	if (ui.widgets->getWidgetScreenRect(ui.context, parts_[0].widget, &track) != Ok || ui.widgets->getWidgetScreenRect(ui.context, parts_[1].widget, &bar) != Ok) return;
	const float right = box.x + box.width;
	if (!found_ && (track.x < box.x || track.x > right || std::abs(track.y - box.y - box.height) > MaxDistance * scale)) return; // the list of a different dropdown, or not ready yet
	found_ = true;

	// The track goes to the right edge of the list, and the rest to the center of the track.
	// D2R puts the parts back in every update, so this must run in every update too.
	const float trackX = right - track.width;
	const float barX   = trackX + (track.width - bar.width) / 2;
	const float barY   = track.y + (track.height - bar.height) / 2;
	if (++updates_ == 10) {
		char text[160] {};
		std::snprintf(text, sizeof(text), "Scrollbar of the dropdown: the track is still off by %.1f, the bar by %.1f and %.1f units.", (trackX - track.x) / scale, (barX - bar.x) / scale, (barY - bar.y) / scale);
		ui.context->LogInfo(text);
	}
	Move(ui, parts_[0], trackX - track.x, 0, scale);
	Move(ui, parts_[1], barX - bar.x, barY - bar.y, scale);
}

void DropdownScrollbar::Restore(const Ui& ui) {
	if (std::exchange(found_, false)) {
		for (const auto& part : parts_) (void)ui.widgets->setWidgetRect(ui.context, part.widget, &part.original);
	}
	ignore_  = false;
	updates_ = 0;
}

// Moves a part by a distance on the screen.
void DropdownScrollbar::Move(const Ui& ui, const Part& part, float x, float y, float scale) const {
	x /= scale;
	y /= scale;
	// The place can be between two units, so less than one unit is close enough. Otherwise the part would never rest.
	if (std::abs(x) < 1 && std::abs(y) < 1) return;
	D2RL::Widgets::Rect rect {};
	if (ui.widgets->getWidgetRect(ui.context, part.widget, &rect) != Ok) return;
	rect.x += static_cast<int32_t>(std::lround(x));
	rect.y += static_cast<int32_t>(std::lround(y));
	(void)ui.widgets->setWidgetRect(ui.context, part.widget, &rect);
}

}
