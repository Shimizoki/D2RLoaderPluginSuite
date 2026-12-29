#include "card_art.hpp"

#include <d2rl_ui/game_art.hpp>
#include <d2rl_ui/sprite.hpp>

namespace d2rl_ui::card_art {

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
