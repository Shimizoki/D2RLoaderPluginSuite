#include "card_art.hpp"

#include <d2rl_ui/game_art.hpp>
#include <d2rl_ui/sprite.hpp>

#include <map>

namespace d2rl_ui::card_art {

namespace {

struct Sheet {
	Bitmap picture;
	int    width  = 0; // of one frame
	int    frames = 0;
};

// The art that has been read, by its file. Art is made on the UI thread only.
auto Read(const Source& source, const char* file) -> const Sheet* {
	static std::map<std::string, Sheet> sheets;
	if (const auto found = sheets.find(file); found != sheets.end()) return &found->second;
	if (source.context == nullptr || !game_art::CanRead(source.context, source.resources)) return nullptr;
	const std::vector<uint8_t> bytes = game_art::ReadFile(source.context, source.resources, file);
	Sheet                      sheet { DecodeSprite(bytes, true) };
	if (sheet.picture.width == 0) {
		source.context->LogWarn((std::string("No row art: could not read ") + file).c_str());
		return nullptr;
	}
	sheet.width  = bytes[6] | (bytes[7] << 8);
	sheet.frames = bytes[20] | (bytes[21] << 8);
	return &sheets.emplace(file, std::move(sheet)).first->second;
}

}

auto Frames(const Source& source, const card::Art& art) -> int {
	const Sheet* sheet = Read(source, art.file);
	return sheet == nullptr ? 0 : sheet->frames;
}

auto Sprite(const Source& source, const card::Art& art, int frame, int width, int height, const card::Options& options) -> std::string {
	// The name tells the picture: D2R takes a path only once.
	const std::string name = "card2_" + std::string(art.key) + "_" + std::to_string(frame) + "_" + std::to_string(width) + "x" + std::to_string(height)
	    + "_" + std::to_string(options.seed) + "_" + std::to_string(options.wellWidth) + "_" + std::to_string(options.title);
	const Sheet*      sheet = Read(source, art.file);
	if (sheet == nullptr) return {};
	Bitmap lined;
	if (art.lineFile != nullptr) {
		if (const Sheet* other = Read(source, art.lineFile); other != nullptr) lined = card::Frame(other->picture, other->width, other->frames, frame);
	}
	const Bitmap built = card::Build(card::Frame(sheet->picture, sheet->width, sheet->frames, frame), art, width, height, options, lined.width > 0 ? &lined : nullptr);
	if (built.width == 0) {
		source.context->LogWarn(("No row art: " + name + " cannot be built from the picture.").c_str());
		return {};
	}
	return game_art::Register(source.context, source.resources, source.pluginId, name, built);
}

void Show(const Ui& ui, WidgetHandle panel, const Source& source, const std::string& widget, const char* file, const Box& place, const std::string& name, std::string& sprite) {
	if (sprite.empty()) {
		if (source.context == nullptr || !game_art::CanRead(source.context, source.resources)) return;
		const std::vector<uint8_t> bytes = game_art::ReadFile(source.context, source.resources, file);
		const Bitmap               sheet = DecodeSprite(bytes, true);
		const int                  frame = bytes.size() < SpriteHeaderSize ? 0 : bytes[6] | (bytes[7] << 8);
		const Bitmap               cut   = sheet.height == place.height ? CutEnds(sheet, frame, place.width) : Bitmap {};
		if (cut.width == 0) {
			ui.context->LogWarn(("No art for " + widget + ": the picture could not be read, or is not the expected size.").c_str());
			return;
		}
		sprite = game_art::Register(source.context, source.resources, source.pluginId, name + "_" + std::to_string(place.width), cut);
		if (sprite.empty()) return;
	}
	const D2RL::Widgets::Rect rect { place.x, place.y, place.width, place.height };
	const WidgetHandle        target = ui.Find(panel, widget);
	if (ui.widgets->setImageSprite(ui.context, target, sprite.c_str(), &rect) != Ok || ui.widgets->setWidgetVisible(ui.context, target, true) != Ok) {
		ui.context->LogWarn(("Could not show the art of " + widget).c_str());
	}
}

}
