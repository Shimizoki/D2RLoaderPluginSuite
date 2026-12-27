#include "tab_sprites.hpp"

#include "game_art.hpp"

namespace d2rl_ui {

namespace {

auto FileName(const char* kind, int width, int height) -> std::string {
	return "tab" + std::to_string(TabArt::Version) + "_" + kind + "_" + std::to_string(width) + "x" + std::to_string(height);
}

auto MarkerName() -> std::string { return "tab" + std::to_string(TabArt::Version) + "_marker"; }

}

auto TabSprites::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	if (!game_art::CanRead(context, resources)) return false;
	context_   = context;
	resources_ = resources;
	id_        = pluginId;
	game_art::AtStartup(context, [](const D2RL::PluginContext*, const D2RL::Lifecycle::StartupEvent*, void* self) noexcept { (void)static_cast<TabSprites*>(self)->Make(); }, this);
	return true;
}

auto TabSprites::Make() -> bool {
	if (made_) return true;
	if (context_ == nullptr) return false;
	if (!art_.Loaded() && !art_.Load(DecodeSprite(game_art::ReadFile(context_, resources_, TabArt::File), true))) {
		context_->LogError((std::string("UI art: the game's ") + TabArt::File + " could not be read, or is not the picture that this plugin knows.").c_str());
		return false;
	}
	for (const auto& [width, height] : sizes_) {
		if (game_art::Register(context_, resources_, id_, FileName("button", width, height), art_.Buttons(width, height), TabArt::States).empty()) return false;
		if (game_art::Register(context_, resources_, id_, FileName("active", width, height), art_.Active(width, height)).empty()) return false;
	}
	if (game_art::Register(context_, resources_, id_, MarkerName(), art_.Marker()).empty()) return false;
	context_->LogInfo(("UI art: made the tabs of " + std::to_string(sizes_.size()) + " sizes.").c_str());
	made_ = true;
	return true;
}

auto TabSprites::Buttons(int width, int height) const -> std::string { return game_art::Name(id_, FileName("button", width, height)); }
auto TabSprites::Active(int width, int height) const -> std::string { return game_art::Name(id_, FileName("active", width, height)); }
auto TabSprites::Marker() const -> std::string { return game_art::Name(id_, MarkerName()); }

}
