#include "game_art.hpp"

#include <set>

namespace d2rl_ui::game_art {

namespace {

// The files that this plugin has registered. A name tells its content, and D2RLoader takes a path only once. The art is
// made on the UI thread only.
std::set<std::string> registered;

}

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
auto Register(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const std::string& id, const std::string& file, const Bitmap& picture, int frames) -> std::string {
	if (registered.contains(Name(id, file))) return Name(id, file); // two controls can use the same art
	const std::string          base = "data/hd/global/ui/d2rloader/" + id + "/" + file;
	const std::string          paths[] { base + ".sprite", base + ".lowend.sprite" };
	const std::vector<uint8_t> files[] { EncodeSprite(picture, frames), EncodeSprite(HalfSize(picture, frames), frames) };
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
			context->LogError(("UI art: could not register " + paths[i] + ". Result " + std::to_string(static_cast<uint32_t>(result))).c_str());
			return {};
		}
	}
	registered.insert(Name(id, file));
	return Name(id, file);
}

// False, with a line in the log, if this D2RLoader cannot read game files.
auto CanRead(const D2RL::PluginContext* context, const D2RL::ResourceService* resources) -> bool {
	if (resources->serviceSize >= D2RL::ResourceServiceCloseGameFileFieldEnd && resources->openGameFile != nullptr && resources->getGameFileSize != nullptr
	    && resources->readGameFile != nullptr && resources->closeGameFile != nullptr) {
		return true;
	}
	context->LogError("UI art: this D2RLoader cannot read game files.");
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
		context->LogWarn("UI art: could not register for the end of startup. The art is made on first use.");
	}
}

}
