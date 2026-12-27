#include "window.hpp"

#include <cstring>

namespace d2rl_ui {

namespace {

auto ReadFile(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* path) -> std::vector<uint8_t> {
	constexpr auto                  Done = D2RL::Resources::Result::Success;
	constexpr uint64_t              Most = 16 * 1024 * 1024;
	D2RL::Resources::GameFileHandle file = D2RL::Resources::InvalidGameFileHandle;
	if (resources->openGameFile(context, path, &file) != Done) return {};
	std::vector<uint8_t> bytes;
	uint64_t             size = 0;
	if (resources->getGameFileSize(context, file, &size) == Done && size <= Most) {
		bytes.resize(static_cast<size_t>(size));
		for (uint64_t done = 0; done < size;) {
			uint32_t read = 0;
			if (resources->readGameFile(context, file, done, bytes.data() + done, static_cast<uint32_t>(size - done), &read) != Done || read == 0) {
				bytes.clear();
				break;
			}
			done += read;
		}
	}
	(void)resources->closeGameFile(context, file);
	return bytes;
}

// Registers a picture and its half size, and returns its name for a layout. Empty, with a line in the log, on failure.
auto Register(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const std::string& id, const std::string& file, const Bitmap& picture) -> std::string {
	const std::string          base = "data/hd/global/ui/d2rloader/" + id + "/" + file;
	const std::string          paths[] { base + ".sprite", base + ".lowend.sprite" };
	const std::vector<uint8_t> files[] { EncodeSprite(picture), EncodeSprite(HalfSize(picture)) };
	for (int i = 0; i < 2; ++i) {
		const D2RL::Resources::ResourceRegistration resource {
			.structSize = D2RL::Resources::ResourceRegistrationSize,
			.path       = paths[i].c_str(),
			.bytes      = files[i].data(),
			.byteCount  = files[i].size(),
		};
		D2RL::Resources::RegistrationHandle handle = D2RL::Resources::InvalidHandle;
		const auto                          result = resources->registerResource(context, &resource, &handle);
		if (result != D2RL::Resources::Result::Success) {
			context->LogError(("Windows: could not register " + paths[i] + ". Result " + std::to_string(static_cast<uint32_t>(result))).c_str());
			return {};
		}
	}
	return "D2RLoader\\" + id + "\\" + file;
}

// False, with a line in the log, if this D2RLoader cannot read game files.
auto CanRead(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) -> bool {
	if (resources->serviceSize >= D2RL::ResourceServiceCloseGameFileFieldEnd && resources->openGameFile != nullptr && resources->getGameFileSize != nullptr
	    && resources->readGameFile != nullptr && resources->closeGameFile != nullptr) {
		return true;
	}
	context->LogError("Windows: this D2RLoader cannot read game files.");
	return false;
}

// Calls `callback` on the UI thread when the client has started and the game's archives are open, so that the art can
// be made before a panel needs it. If this cannot be registered, the art is made on first use.
void AtStartup(const D2RL::PluginContext* context, D2RL::Lifecycle::StartupCallback callback, void* userData) {
	const D2RL::LifecycleService* lifecycle = nullptr;
	if (context->QueryService(&lifecycle) != D2RL::ServiceQueryResult::Success
	    || !D2RL::HasLifecycleServiceField(lifecycle, D2RL::LifecycleServiceRegisterStartupListenerFieldEnd) || lifecycle->registerStartupListener == nullptr) {
		return;
	}
	const D2RL::Lifecycle::StartupListener listener { .structSize = D2RL::Lifecycle::StartupListenerSize, .callback = callback, .userData = userData };
	D2RL::Lifecycle::ListenerHandle        handle = D2RL::Lifecycle::InvalidHandle; // D2RLoader removes it on unload
	if (lifecycle->registerStartupListener(context, &listener, &handle) != D2RL::Lifecycle::Result::Success) {
		context->LogWarn("Windows: could not register for the end of startup. The art is made on first use.");
	}
}

}

auto Windows::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	context_   = context;
	resources_ = resources;
	id_        = pluginId;
	return CanRead(context, resources);
}

auto Windows::Ready() -> bool {
	if (art_.Loaded()) return true;
	if (context_ == nullptr) return false;
	const Bitmap art = DecodeSprite(ReadFile(context_, resources_, art_.Style().art));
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
	const std::string name = Register(context_, resources_, id_, file, picture);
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
	AtStartup(context, [](const D2RL::PluginContext*, const D2RL::Lifecycle::StartupEvent*, void* self) noexcept { (void)static_cast<WindowImage*>(self)->Make(); }, this);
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
	if (!CanRead(context, resources)) return;
	context_   = context;
	resources_ = resources;
	id_        = pluginId;
	AtStartup(context, [](const D2RL::PluginContext*, const D2RL::Lifecycle::StartupEvent*, void* self) noexcept { (void)static_cast<ArtPiece*>(self)->Make(); }, this);
}

auto ArtPiece::Json() const -> std::string { return Element("ImageWidget", name_, Fields(box_).Text("filename", R"(PANEL\Waypoints\Waypoints_Base)").Bool("visible", false)); }

auto ArtPiece::Make() -> bool {
	if (sprite_.empty()) {
		if (context_ == nullptr) return false;
		const Bitmap art = DecodeSprite(ReadFile(context_, resources_, art_));
		if (left_ < 0 || top_ < 0 || left_ + box_.width > art.width || top_ + box_.height > art.height) {
			context_->LogError((std::string("Windows: the game's ") + art_ + " could not be read, or is smaller than this plugin expects.").c_str());
			return false;
		}
		Bitmap piece(box_.width, box_.height);
		for (int y = 0; y < piece.height; ++y) std::memcpy(piece.At(0, y), art.At(left_, top_ + y), static_cast<size_t>(piece.width) * 4);
		const std::string file = name_ + "_" + std::to_string(left_) + "_" + std::to_string(top_) + "_" + std::to_string(box_.width) + "x" + std::to_string(box_.height);
		sprite_                = Register(context_, resources_, id_, file, piece);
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
