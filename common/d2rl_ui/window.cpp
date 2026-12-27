#include "window.hpp"
#include "game_art.hpp"

#include <cstring>

namespace d2rl_ui {

auto Windows::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	context_   = context;
	resources_ = resources;
	id_        = pluginId;
	return game_art::CanRead(context, resources);
}

auto Windows::Ready() -> bool {
	if (art_.Loaded()) return true;
	if (context_ == nullptr) return false;
	const Bitmap art = DecodeSprite(game_art::ReadFile(context_, resources_, art_.Style().art));
	if (art.pixels.empty() || !art_.Load(art)) {
		context_->LogError((std::string("Windows: the game's ") + art_.Style().art + " could not be read, or is not the picture that this plugin knows.").c_str());
		return false;
	}
	return true;
}

auto Windows::Sprite(int width, int height, uint32_t seed, std::span<const int> slots) -> std::string {
	std::string file = art_.Style().name + std::to_string(FrameArt::Version) + "_" + std::to_string(width) + "x" + std::to_string(height) + "_" + std::to_string(seed);
	for (const int slot : slots) file += "_" + std::to_string(slot);
	if (const auto found = made_.find(file); found != made_.end()) return found->second;

	if (!Ready()) return {};
	const Bitmap picture = art_.Build(width, height, seed, slots);
	if (picture.pixels.empty()) {
		if (context_ != nullptr) context_->LogError(("Windows: cannot make " + file + ".").c_str());
		return {};
	}
	const std::string name = game_art::Register(context_, resources_, id_, file, picture);
	if (name.empty()) return {};
	return made_[file] = name;
}

auto SlotButton(const Box& window, const FrameStyle& style, int middle) -> Position {
	// From the corner of the button art to its middle, as it is on the screen.
	constexpr int MiddleX = 41, MiddleY = 35;
	return { window.x + middle - MiddleX, window.y + style.mount.y - MiddleY };
}

WindowImage::WindowImage(std::string name, const Box& box, const FrameStyle& style, uint32_t seed, std::vector<int> slots)
    : name_(std::move(name)), box_(box), seed_(seed), slots_(std::move(slots)), windows_(style) {}

auto WindowImage::Json() const -> std::string { return Element("ImageWidget", name_, Fields(box_).Text("filename", R"(PANEL\Modals\Modal_BG_XL)")); }

auto WindowImage::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	if (!windows_.Load(context, resources, pluginId)) return false;
	game_art::AtStartup(context, [](const D2RL::PluginContext*, const D2RL::Lifecycle::StartupEvent*, void* self) noexcept { (void)static_cast<WindowImage*>(self)->Make(); }, this);
	return true;
}

auto WindowImage::Make() -> std::string { return windows_.Sprite(box_.width, box_.height, seed_, slots_); }

void WindowImage::Bind(const Ui& ui, WidgetHandle panel) {
	const std::string sprite = Make();
	if (sprite.empty()) return; // the log says why
	const D2RL::Widgets::Rect rect { box_.x, box_.y, box_.width, box_.height };
	if (ui.widgets->setImageSprite(ui.context, ui.Find(panel, name_), sprite.c_str(), &rect) != Ok) ui.context->LogWarn(("Could not show the window of " + name_ + ".").c_str());
}

void ArtPiece::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) {
	if (!game_art::CanRead(context, resources)) return;
	context_   = context;
	resources_ = resources;
	id_        = pluginId;
	game_art::AtStartup(context, [](const D2RL::PluginContext*, const D2RL::Lifecycle::StartupEvent*, void* self) noexcept { (void)static_cast<ArtPiece*>(self)->Make(); }, this);
}

auto ArtPiece::Json() const -> std::string { return Element("ImageWidget", name_, Fields(box_).Text("filename", R"(PANEL\Waypoints\Waypoints_Base)").Bool("visible", false)); }

auto ArtPiece::Make() -> bool {
	if (sprite_.empty()) {
		if (context_ == nullptr) return false;
		const Bitmap art = DecodeSprite(game_art::ReadFile(context_, resources_, art_));
		if (left_ < 0 || top_ < 0 || left_ + box_.width > art.width || top_ + box_.height > art.height) {
			context_->LogError((std::string("Windows: the game's ") + art_ + " could not be read, or is smaller than this plugin expects.").c_str());
			return false;
		}
		Bitmap piece(box_.width, box_.height);
		for (int y = 0; y < piece.height; ++y) std::memcpy(piece.At(0, y), art.At(left_, top_ + y), static_cast<size_t>(piece.width) * 4);
		const std::string file = name_ + "_" + std::to_string(left_) + "_" + std::to_string(top_) + "_" + std::to_string(box_.width) + "x" + std::to_string(box_.height);
		sprite_                = game_art::Register(context_, resources_, id_, file, piece);
	}
	return !sprite_.empty();
}

void ArtPiece::Bind(const Ui& ui, WidgetHandle panel) {
	if (!Make()) return; // the log says why
	const D2RL::Widgets::Rect rect { box_.x, box_.y, box_.width, box_.height };
	const WidgetHandle        widget = ui.Find(panel, name_);
	if (ui.widgets->setImageSprite(ui.context, widget, sprite_.c_str(), &rect) != Ok || ui.widgets->setWidgetVisible(ui.context, widget, true) != Ok) {
		ui.context->LogWarn(("Could not show " + name_ + ".").c_str());
	}
}

}
