#include "profiles.hpp"

#include "app.hpp"

#include <d2rl_plugin/config_watch.hpp>

#include <algorithm>
#include <map>

namespace profiles {

namespace {

namespace fs = std::filesystem;

store::Store        Files;
std::vector<Plugin> List;
std::string         Name; // of the character of this game

// plugins.txt: one "file=0" or "file=1" line for each choice of the player.
auto Choices() -> std::map<std::string, bool> {
	std::map<std::string, bool> out;
	const auto                  text = store::Read(Files.data / "plugins.txt").value_or("");
	for (const auto line : overlay::Lines(text)) {
		if (const auto eq = line.rfind('='); eq != std::string_view::npos) out[std::string(line.substr(0, eq))] = line.substr(eq + 1) == "1";
	}
	return out;
}

void SaveChoice(const D2RL::PluginContext* context, const std::string& file, bool managed) {
	auto choices  = Choices();
	choices[file] = managed;
	std::string text;
	for (const auto& [name, on] : choices) text += name + (on ? "=1\n" : "=0\n");
	if (!store::Write(Files.data / "plugins.txt", text)) context->LogWarn("Could not save the list of plugins.");
}

// A plugin says that it loads a changed settings file with a service (d2rl_plugin/config_watch.hpp).
auto Supports(const D2RL::PluginContext* context, const std::string& id) -> bool {
	D2RL::PluginCommunication::ServiceLease<d2rl_plugin::ConfigHotReload> lease; // released at the end
	return D2RL::PluginCommunication::Acquire(context, app::Communication, id.c_str(), d2rl_plugin::ConfigHotReloadService, d2rl_plugin::ConfigHotReloadVersion,
	           sizeof(d2rl_plugin::ConfigHotReload), &lease)
	    == D2RL::PluginCommunication::Result::Success;
}

// The name of each loaded plugin, by its id.
auto Names(const D2RL::PluginContext* context) -> std::map<std::string, std::string> {
	std::map<std::string, std::string> names;
	(void)app::Communication->forEachPlugin(
	    context,
	    [](const D2RL::PluginCommunication::PluginListEntry* entry, void* out) noexcept {
		    try {
			    if (entry->id != nullptr && entry->name != nullptr) (*static_cast<std::map<std::string, std::string>*>(out))[entry->id] = entry->name;
		    } catch (...) {
		    }
		    return true;
	    },
	    &names, nullptr);
	return names;
}

void ApplyOne(const D2RL::PluginContext* context, const Plugin& plugin) {
	if (plugin.managed && !Files.Apply(Name, plugin.file)) context->LogWarn(("Cannot use a profile with " + plugin.file + ". It keeps the normal settings.").c_str());
}

void ApplyAll(const D2RL::PluginContext* context) {
	if (!Files.Own(Name)) return;
	for (const auto& plugin : List) ApplyOne(context, plugin);
	context->LogInfo(("Applied the profile of " + Name + ".").c_str());
}

void RestoreAll(const D2RL::PluginContext* context) {
	if (Files.AppliedFiles().empty()) return;
	if (Files.RestoreAll()) context->LogInfo("Restored the normal settings.");
	else context->LogError("Could not restore all of the normal settings. They are still in the bases folder.");
}

auto LocalName(const D2RL::PluginContext* context) -> std::string {
	D2RL::UnitHandle unit {};
	if (app::Units->getLocalPlayer(context, &unit) != D2RL::Units::Result::Success) return {};
	D2RL::Units::PlayerInfo info { .structSize = D2RL::Units::PlayerInfoSize };
	if (app::Units->getPlayerInfo(context, unit, &info) != D2RL::Units::Result::Success) return {};
	info.name[D2RL::Units::MaxPlayerNameBytes - 1] = '\0';
	return info.name;
}

void __cdecl OnGameplay(const D2RL::PluginContext* context, const D2RL::Lifecycle::GameplayEvent* event, void*) noexcept {
	try {
		if (event->kind == D2RL::Lifecycle::GameplayEventKind::GameLeft) {
			RestoreAll(context);
			Name.clear();
			app::Dirty = true;
			return;
		}
		if (!Name.empty()) return;
		Name = LocalName(context);
		if (Name.empty()) return; // a later event knows it
		app::Dirty = true;
		if (Files.Active() != Name) RestoreAll(context);
		ApplyAll(context);
	} catch (...) {
		context->LogError("Character Profiles failed on a game event.");
	}
}

auto DataFolder(const D2RL::PluginContext* context) -> fs::path {
	wchar_t     folder[1024] {};
	uint32_t    needed = 0;
	const auto* api    = context->GetApi();
	if (api == nullptr || api->apiSize < D2RL::PluginApiGetStoragePathFieldEnd || api->getStoragePath == nullptr) return {};
	if (api->getStoragePath(context, D2RL::Storage::Kind::PluginData, folder, static_cast<uint32_t>(std::size(folder)), &needed) != D2RL::Storage::Result::Success) return {};
	return folder;
}

}

auto Register(const D2RL::PluginContext* context, const D2RL::LifecycleService* lifecycle) -> bool {
	if (context->pluginConfigPath == nullptr) return false;
	Files = { fs::path(context->pluginConfigPath).parent_path(), DataFolder(context) };
	if (Files.data.empty()) return false;

	RestoreAll(context); // the game closed or crashed with a profile in the settings files

	using Kind = D2RL::Lifecycle::GameplayEventKind;
	for (const Kind kind : { Kind::GameJoined, Kind::LocalPlayerReady, Kind::ActChanged, Kind::LevelChanged, Kind::GameLeft }) {
		const D2RL::Lifecycle::GameplayEventListener listener {
			.structSize = D2RL::Lifecycle::GameplayEventListenerSize,
			.kind       = kind,
			.callback   = OnGameplay,
		};
		D2RL::Lifecycle::ListenerHandle handle {};
		if (lifecycle->registerGameplayEventListener(context, &listener, &handle) != D2RL::Lifecycle::Result::Success) return false;
	}
	return true;
}

// The settings file of a plugin has the name of its id.
auto Detect(const D2RL::PluginContext* context) -> bool {
	const auto          choices = Choices();
	const auto          names   = Names(context);
	std::vector<Plugin> found;
	std::error_code     error;
	for (fs::directory_iterator it(Files.config, error), end; !error && it != end; it.increment(error)) {
		if (it->path().extension() != ".toml") continue;
		const auto        utf8 = it->path().filename().u8string();
		const std::string file(utf8.begin(), utf8.end());
		const std::string id = file.substr(0, file.size() - 5);
		if (id == "d2rloader" || id == app::PluginId) continue;
		const auto name      = names.find(id);
		const bool supported = name != names.end() && Supports(context, id);
		const auto choice    = choices.find(file);
		found.push_back({ file, name != names.end() ? name->second : id, supported, choice != choices.end() ? choice->second : supported });
	}
	std::ranges::sort(found, {}, &Plugin::name);
	if (found == List) return false;
	List = std::move(found);
	return true;
}

auto Plugins() -> const std::vector<Plugin>& { return List; }
auto Character() -> const std::string& { return Name; }
auto Own() -> bool { return Files.Own(Name); }
auto Changes(size_t plugin) -> size_t { return List[plugin].managed ? Files.Changes(Name, List[plugin].file) : 0; }

void SetOwn(const D2RL::PluginContext* context, bool own) {
	if (Name.empty() || own == Own()) return;
	if (own) {
		if (Files.Enable(Name)) ApplyAll(context);
		else context->LogError("Could not make the profile folder.");
	} else if (!Files.Disable(Name)) {
		context->LogError("Could not switch the profile off.");
	}
	app::Dirty = true;
}

void SetManaged(const D2RL::PluginContext* context, size_t plugin, bool managed) {
	auto& entry = List[plugin];
	if (entry.managed == managed) return;
	entry.managed = managed;
	SaveChoice(context, entry.file, managed);
	if (managed) ApplyOne(context, entry);
	else if (!Files.Restore(entry.file)) context->LogError(("Could not restore " + entry.file + ".").c_str());
	app::Dirty = true;
}

void Reset(const D2RL::PluginContext* context) {
	if (Name.empty()) return;
	if (!Files.Reset(Name)) context->LogError("Could not reset all of the settings of the character.");
	app::Dirty = true;
}

}
