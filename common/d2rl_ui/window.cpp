#include "window.hpp"

namespace d2rl_ui {

namespace {

auto ReadFile(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* path) -> std::vector<uint8_t> {
	constexpr auto                  Ok   = D2RL::Resources::Result::Success;
	constexpr uint64_t              Most = 16 * 1024 * 1024;
	D2RL::Resources::GameFileHandle file = D2RL::Resources::InvalidGameFileHandle;
	if (resources->openGameFile(context, path, &file) != Ok) return {};
	std::vector<uint8_t> bytes;
	uint64_t             size = 0;
	if (resources->getGameFileSize(context, file, &size) == Ok && size <= Most) {
		bytes.resize(static_cast<size_t>(size));
		for (uint64_t done = 0; done < size;) {
			uint32_t read = 0;
			if (resources->readGameFile(context, file, done, bytes.data() + done, static_cast<uint32_t>(size - done), &read) != Ok || read == 0) {
				bytes.clear();
				break;
			}
			done += read;
		}
	}
	(void)resources->closeGameFile(context, file);
	return bytes;
}

}

auto Windows::Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* pluginId) -> bool {
	context_   = context;
	resources_ = resources;
	id_        = pluginId;
	if (resources->serviceSize < D2RL::ResourceServiceCloseGameFileFieldEnd || resources->openGameFile == nullptr || resources->getGameFileSize == nullptr
	    || resources->readGameFile == nullptr || resources->closeGameFile == nullptr) {
		context->LogError("Windows: this D2RLoader cannot read game files.");
		return false;
	}
	return true;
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
	const std::string          base = "data/hd/global/ui/d2rloader/" + id_ + "/" + file;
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
		const auto                          result = resources_->registerResource(context_, &resource, &handle);
		if (result != D2RL::Resources::Result::Success) {
			context_->LogError(("Windows: could not register " + paths[i] + ". Result " + std::to_string(static_cast<uint32_t>(result))).c_str());
			return {};
		}
	}
	return made_[file] = "D2RLoader\\" + id_ + "\\" + file;
}

}
