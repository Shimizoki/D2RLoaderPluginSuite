// Tells if a plugin still fits the running game and D2RLoader. It never compares versions or builds: only a missing
// function or a file with a different format makes a plugin out of date. Needs PluginSDK 0.6.0.
//
// To use this in a plugin of this repository, add this to its CMakeLists.txt:
//   target_link_libraries(my_plugin PRIVATE d2rl_validate)
//
// There are three moments for a check, because not everything is known at load:
//   1. At load: ask for all services and exports, then leave if Passed() is false. The log has everything that is missing.
//        Check.Service(context, Panels, D2RL::PanelServiceClosePanelFieldEnd, "panel service");
//        if (!Check.Passed(context)) return false;
//   2. After the game loaded its tables: File() names a file and the function that reads it, and Watch() starts the
//      checks. The files cannot be read before that, and then it is too late to refuse the load. So until all files are
//      fine, Ok() is false and the plugin must do nothing.
//   3. At any time: Fail() for something that arrives later, for example a packet with an unknown format.
#pragma once

#include <D2RLPlugin/api.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace d2rl_validate {

// The fields that Watch() needs, for Service().
inline constexpr uint32_t ResourceFields  = D2RL::ResourceServiceCloseGameFileFieldEnd;
inline constexpr uint32_t ThreadFields    = D2RL::ThreadServiceRequiredSize;
inline constexpr uint32_t LifecycleFields = D2RL::LifecycleServiceRequiredSize;

struct Services {
	const D2RL::LifecycleService* lifecycle = nullptr;
	const D2RL::ThreadService*    threads   = nullptr;
	const D2RL::ResourceService*  resources = nullptr;
};

// Reads a whole game file, with the changes of the active mod. Empty if that is not possible.
auto ReadGameFile(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* path) -> std::optional<std::string>;

class Plugin {
public:
	// Reads the text of a file and returns what does not fit, or an empty text.
	using Reader = std::function<std::string(const std::string& text)>;
	using Done   = std::function<void(const D2RL::PluginContext* context)>;

	explicit Plugin(std::string name) : name_(std::move(name)) {}
	Plugin(const Plugin&)                    = delete;
	auto operator=(const Plugin&) -> Plugin& = delete;

	// Gets a service that the plugin needs. `fields` is the end of the last field that it uses, from the SDK header of the
	// service. The pointer is null if the service does not fit.
	template <typename T>
	void Service(const D2RL::PluginContext* context, const T*& service, uint32_t fields, const char* name) {
		if (!Query(context, service, fields)) missing_.emplace_back(name);
	}

	// The same for a service that the plugin can work without. `effect` is for the log.
	template <typename T>
	void OptionalService(const D2RL::PluginContext* context, const T*& service, uint32_t fields, const char* effect) {
		if (!Query(context, service, fields)) context->LogWarn(effect);
	}

	// Gets a documented export of a loaded module, such as D2RCore.dll, by its name.
	template <typename Function>
	void Export(Function& function, const char* module, const char* name) {
		function = reinterpret_cast<Function>(FindExport(module, name));
		if (function == nullptr) missing_.emplace_back(name);
	}

	void Require(bool exists, const char* name) {
		if (!exists) missing_.emplace_back(name);
	}

	// False if something from above is missing. Then return false from D2RLoaderLoadPlugin.
	auto Passed(const D2RL::PluginContext* context) const -> bool;

	// A game file that the plugin needs. Without it or with a different format, Ok() stays false.
	void File(std::string path, Reader reader);

	// A game file that the plugin can work without. A problem only goes to the log, together with `effect`.
	void OptionalFile(std::string path, Reader reader, std::string effect);

	// Checks the files after every load of the game's tables, in the order of the calls to File(). `done` runs after that on
	// the UI thread, if a file changed. Nothing runs during a game, so the data of the plugin does not change there.
	// Call this once at load.
	auto Watch(const D2RL::PluginContext* context, const Services& services, bool(__cdecl* inGame)() noexcept, Done done) -> bool;

	// The plugin found a problem itself. This stays until the game restarts. Any thread, but not with a lock that a log
	// call must not have.
	void Fail(const D2RL::PluginContext* context, const std::string& problem);

	// False if the plugin must do nothing. Any thread.
	auto Ok() const -> bool { return ok_; }

	// The reason for the player, or an empty text. Any thread.
	auto Problem() const -> std::string;

private:
	struct GameFile {
		std::string                path;
		Reader                     reader;
		std::optional<std::string> effect; // empty if the plugin needs the file
		std::optional<std::string> text;   // from the last check
	};

	template <typename T>
	static auto Query(const D2RL::PluginContext* context, const T*& service, uint32_t fields) -> bool {
		if (context->QueryService(&service) == D2RL::ServiceQueryResult::Success && service != nullptr && service->serviceVersion == T::AbiVersion && service->serviceSize >= fields) return true;
		service = nullptr;
		return false;
	}

	static auto FindExport(const char* module, const char* name) -> void*;
	static void __cdecl OnTablesLoaded(const D2RL::PluginContext* context, const D2RL::Lifecycle::DataTablesLoadedEvent* event, void* plugin) noexcept;
	static void __cdecl OnUiThread(const D2RL::PluginContext* context, void* plugin) noexcept;

	void CheckFiles(const D2RL::PluginContext* context);
	void Update(); // the caller holds lock_

	std::string              name_;
	std::vector<std::string> missing_;
	std::vector<GameFile>    files_;
	Services                 services_;
	bool(__cdecl* inGame_)() noexcept = nullptr;
	Done             done_;
	bool             checked_ = false; // UI thread only
	std::atomic_bool ok_      = true;

	mutable std::mutex lock_; // for the texts below. No calls to the SDK while it is held
	std::string        fileProblem_;
	std::string        ownProblem_;
};

}
