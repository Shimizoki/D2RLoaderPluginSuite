#include "button_art.hpp"

#include "button_build.hpp"
#include "font_metrics.hpp"
#include "game_art.hpp"
#include "theme.hpp"

#include <map>
#include <string>

namespace d2rl_ui::button_art {

namespace {

constexpr int TextSize = 32; // as in button.cpp

}

auto Sized(const card_art::Source& source, const Art& art, int width) -> ButtonStyle {
	// ButtonStyle points at its name, which must stay.
	static std::map<std::string, std::string> names;
	if (width == art.style.width || source.context == nullptr) return art.style;
	const std::string file = "btn3_" + std::string(art.key) + "_" + std::to_string(width);
	auto found = names.find(file);
	if (found == names.end()) {
		if (!game_art::CanRead(source.context, source.resources)) return art.style;
		const std::vector<uint8_t> bytes = game_art::ReadFile(source.context, source.resources, art.file);
		const Bitmap               all   = DecodeSprite(bytes, true);
		if (all.width == 0) return art.style;
		const int frames = bytes[20], frame = card::FrameWidth(all.width, bytes[6] | (bytes[7] << 8), frames);
		Bitmap    sheet(width * frames, all.height);
		for (int i = 0; i < frames; ++i) {
			const Bitmap built = button::SliceWidth(card::Frame(all, frame, frames, i), art.cap, width);
			if (built.width == 0) return art.style;
			for (int y = 0; y < built.height; ++y) std::copy_n(built.At(0, y), static_cast<size_t>(width) * 4, sheet.At(i * width, y));
		}
		const std::string name = game_art::Register(source.context, source.resources, source.pluginId, file, sheet, frames);
		if (name.empty()) return art.style;
		found = names.emplace(file, name).first;
	}
	ButtonStyle style = art.style;
	style.filename    = found->second.c_str();
	style.width       = width;
	return style;
}

auto SmallReject(const card_art::Source& source) -> RemoveArt {
	constexpr int     Size = 46, Side = 8;
	static std::string name;
	const RemoveArt    scaled { RejectArt.filename, 0.84F, RejectArt.hoveredFrame, RejectArt.pressedFrame };
	if (name.empty()) {
		if (source.context == nullptr || !game_art::CanRead(source.context, source.resources)) return scaled;
		const std::vector<uint8_t> bytes = game_art::ReadFile(source.context, source.resources, "data/hd/global/ui/lobby/friendslist/friendslist_rejectinvite_button.sprite");
		const Bitmap               all   = DecodeSprite(bytes, true);
		if (all.width == 0) return scaled;
		const int frame = bytes[6] | (bytes[7] << 8), frames = bytes[20];
		Bitmap    sheet(Size * frames, Size);
		for (int i = 0; i < frames; ++i) {
			const Bitmap built = CutAround(card::Frame(all, frame, frames, i), Side, Size, Size);
			if (built.width == 0) return scaled;
			for (int y = 0; y < Size; ++y) std::copy_n(built.At(0, y), static_cast<size_t>(Size) * 4, sheet.At(i * Size, y));
		}
		name = game_art::Register(source.context, source.resources, source.pluginId, "reject1_46", sheet, frames);
		if (name.empty()) return scaled;
	}
	return { name.c_str(), 1.0F, RejectArt.hoveredFrame, RejectArt.pressedFrame };
}

auto TextWidth(const card_art::Source& source, std::string_view label) -> int {
	static FontMetrics font;
	if (!font.Loaded() && source.context != nullptr && game_art::CanRead(source.context, source.resources)) {
		font = FontMetrics(game_art::ReadFile(source.context, source.resources, "data/hd/ui/fonts/exocetblizzardot-medium.otf"));
	}
	// Without the font, a guess: most letters are about two thirds of an em.
	const float ems = font.Loaded() ? font.Width(label) : FontMetrics {}.Width(label);
	return static_cast<int>(ems * TextSize * theme::UnitsPerPoint + 0.5f);
}

auto Width(const card_art::Source& source, const Art& art, std::string_view label, int padding) -> int {
	const int text = TextWidth(source, label);
	return std::max(text + 2 * padding, 2 * art.cap + 64);
}

}
