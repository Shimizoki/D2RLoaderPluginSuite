#include "border_sprites.hpp"

#include "game_art.hpp"

namespace d2rl_ui {

namespace {

auto FileName(BorderStyle style, int width, int height) -> std::string {
	const char* kind = style == BorderStyle::Gold ? "gold" : style == BorderStyle::Stone ? "stone" : "inlay";
	return "border" + std::to_string(BorderArt::Version) + "_" + kind + "_" + std::to_string(width) + "x" + std::to_string(height);
}

}

auto BorderSprites::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	if (!game_art::CanRead(context, resources)) return false;
	context_   = context;
	resources_ = resources;
	id_        = pluginId;
	game_art::AtStartup(context, [](const D2RL::PluginContext*, const D2RL::Lifecycle::StartupEvent*, void* self) noexcept { (void)static_cast<BorderSprites*>(self)->Make(); }, this);
	return true;
}

auto BorderSprites::Make() -> bool {
	if (made_) return true;
	if (context_ == nullptr) return false;
	BorderArt   art; // the pictures are large, so they are not kept
	const char* loaded = nullptr;
	for (const auto& [style, width, height] : borders_) { // in the order of the styles, so each picture is read once
		if (loaded != BorderArt::FileOf(style)) {
			loaded = BorderArt::FileOf(style);
			if (!art.Load(style, DecodeSprite(game_art::ReadFile(context_, resources_, loaded)))) {
				context_->LogError((std::string("UI art: the game's ") + loaded + " could not be read, or is not the picture that this plugin knows.").c_str());
				return false;
			}
		}
		if (game_art::Register(context_, resources_, id_, FileName(style, width, height), art.Build(style, width, height)).empty()) return false;
	}
	context_->LogInfo(("UI art: made " + std::to_string(borders_.size()) + " borders.").c_str());
	made_ = true;
	return true;
}

auto BorderSprites::Image(BorderStyle style, const std::string& name, const Box& box) const -> std::string {
	return Element("ImageWidget", name, Fields(box).Text("filename", game_art::Name(id_, FileName(style, box.width, box.height))));
}

}
