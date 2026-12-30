#include "footer.hpp"

#include <algorithm>
#include <utility>

namespace d2rl_ui {

namespace {

// Closer to the corner ornaments than a button on its own, so that three fit the body of a side panel.
constexpr int LabelPadding = 40;

}

Footer::Footer(const Box& room, const ButtonStyle& style, std::vector<FooterButton> buttons) : room_(room), style_(style), items_(std::move(buttons)) {
	Place(style_, shell::FooterPlaces(room_, static_cast<int>(items_.size()), style_.width, 0));
}

void Footer::SetWords(std::string_view name, std::string words) {
	for (auto& item : items_) {
		if (item.name == name) item.words = std::move(words);
	}
}

void Footer::Fit(const card_art::Source& source, const button_art::Art& art) {
	int label = 0;
	for (const auto& item : items_) {
		if (!item.words.empty()) label = std::max(label, button_art::Width(source, art, item.words, LabelPadding));
	}
	const int count  = static_cast<int>(items_.size());
	auto      places = shell::FooterPlaces(room_, count, art.style.width, label);
	if (places.empty()) return;
	const ButtonStyle style = button_art::Sized(source, art, places.front().width);
	// Without the art there is only the game's own width.
	if (style.width != places.front().width) places = shell::FooterPlaces(room_, count, style.width, 0);
	Place(style, places);
}

void Footer::Place(const ButtonStyle& style, const std::vector<Box>& places) {
	places_ = places;
	buttons_.clear();
	for (size_t i = 0; i < items_.size() && i < places_.size(); ++i) buttons_.emplace_back(items_[i].name, items_[i].label, Position { places_[i].x, places_[i].y }, style);
}

auto Footer::Json() const -> std::string {
	std::vector<std::string> parts;
	for (const auto& button : buttons_) parts.push_back(button.Json());
	return Join(parts);
}

void Footer::Bind(const Ui& ui, WidgetHandle panel) {
	for (auto& button : buttons_) button.Bind(ui, panel);
}

void Footer::SetEnabled(const Ui& ui, std::string_view name, bool enabled, bool clickable) {
	for (size_t i = 0; i < buttons_.size(); ++i) {
		if (items_[i].name == name) buttons_[i].SetEnabled(ui, enabled, clickable);
	}
}

auto Footer::Height() const -> int { return places_.empty() ? 0 : room_.y + room_.height - places_.front().y; }

}
