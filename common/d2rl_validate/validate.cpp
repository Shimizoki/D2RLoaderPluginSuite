#include "validate.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <utility>

namespace d2rl_validate {

namespace {

constexpr uint64_t MaxFileBytes = 64 * 1024 * 1024;

auto FileName(const std::string& path) -> std::string { return path.substr(path.find_last_of('/') + 1); }

}

auto ReadGameFile(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const char* path) -> std::optional<std::string> {
	constexpr auto                  Ok   = D2RL::Resources::Result::Success;
	D2RL::Resources::GameFileHandle file = D2RL::Resources::InvalidGameFileHandle;
	if (resources->openGameFile(context, path, &file) != Ok) return std::nullopt;
	std::optional<std::string> text;
	uint64_t                   size = 0;
	if (resources->getGameFileSize(context, file, &size) == Ok && size <= MaxFileBytes) {
		text.emplace(static_cast<size_t>(size), '\0');
		for (uint64_t done = 0; done < size;) {
			uint32_t read = 0;
			if (resources->readGameFile(context, file, done, text->data() + done, static_cast<uint32_t>(size - done), &read) != Ok || read == 0) {
				text.reset();
				break;
			}
			done += read;
		}
	}
	(void)resources->closeGameFile(context, file);
	return text;
}

auto Plugin::FindExport(const char* module, const char* name) -> void* {
	const HMODULE loaded = GetModuleHandleA(module);
	return loaded != nullptr ? reinterpret_cast<void*>(GetProcAddress(loaded, name)) : nullptr;
}

auto Plugin::Passed(const D2RL::PluginContext* context) const -> bool {
	if (missing_.empty()) return true;
	std::string list;
	for (const auto& name : missing_) list += (list.empty() ? "" : ", ") + name;
	context->LogError((name_ + " does not fit this D2RLoader. One of them is out of date. Missing: " + list + ".").c_str());
	return false;
}

void Plugin::File(std::string path, Reader reader) { files_.push_back({ std::move(path), std::move(reader), std::nullopt, std::nullopt }); }

void Plugin::OptionalFile(std::string path, Reader reader, std::string effect) { files_.push_back({ std::move(path), std::move(reader), std::move(effect), std::nullopt }); }

auto Plugin::Watch(const D2RL::PluginContext* context, const Services& services, bool(__cdecl* inGame)() noexcept, Done done) -> bool {
	services_ = services;
	inGame_   = inGame;
	done_     = std::move(done);
	{
		const std::scoped_lock guard(lock_);
		fileProblem_ = "Waiting for the files of the game.";
		Update();
	}
	const D2RL::Lifecycle::DataTablesLoadedListener listener {
		.structSize = D2RL::Lifecycle::DataTablesLoadedListenerSize,
		.callback   = OnTablesLoaded,
		.userData   = this,
	};
	D2RL::Lifecycle::ListenerHandle handle = D2RL::Lifecycle::InvalidHandle;
	return services.lifecycle->registerDataTablesLoadedListener(context, &listener, &handle) == D2RL::Lifecycle::Result::Success;
}

void Plugin::Fail(const D2RL::PluginContext* context, const std::string& problem) {
	{
		const std::scoped_lock guard(lock_);
		if (!ownProblem_.empty()) return; // the first one is the cause
		ownProblem_ = "Out of date: " + problem + ".";
		Update();
	}
	context->LogError((name_ + " is out of date and does nothing now: " + problem + ".").c_str());
}

auto Plugin::Problem() const -> std::string {
	const std::scoped_lock guard(lock_);
	return ownProblem_.empty() ? fileProblem_ : ownProblem_;
}

void Plugin::Update() { ok_ = ownProblem_.empty() && fileProblem_.empty(); }

// The tables can load on a different thread.
void __cdecl Plugin::OnTablesLoaded(const D2RL::PluginContext* context, const D2RL::Lifecycle::DataTablesLoadedEvent*, void* plugin) noexcept {
	if (static_cast<Plugin*>(plugin)->services_.threads->runOnUiThread(context, OnUiThread, plugin) == D2RL::Threads::Result::Success) return;
	context->LogError("Could not queue the check of the game files.");
}

void __cdecl Plugin::OnUiThread(const D2RL::PluginContext* context, void* plugin) noexcept { static_cast<Plugin*>(plugin)->CheckFiles(context); }

void Plugin::CheckFiles(const D2RL::PluginContext* context) {
	if (inGame_ != nullptr && inGame_()) return;
	bool changed = !std::exchange(checked_, true);
	for (auto& file : files_) {
		auto text = ReadGameFile(context, services_.resources, file.path.c_str());
		changed   = changed || text != file.text;
		file.text = std::move(text);
	}
	if (!changed) return;

	std::string problem;
	for (const auto& file : files_) {
		const auto name   = FileName(file.path);
		const auto reason = file.text ? file.reader(*file.text) : std::string();
		if (file.text && reason.empty()) continue;
		const auto text = file.text ? "Out of date: " + name + " has a new format, " + reason + "." : "Could not read " + name + ".";
		if (file.effect) {
			context->LogWarn((text + " " + *file.effect).c_str());
			continue;
		}
		context->LogError((text + " " + name_ + " does nothing now.").c_str());
		if (problem.empty()) problem = text;
	}
	{
		const std::scoped_lock guard(lock_);
		fileProblem_ = problem;
		Update();
	}
	if (done_) done_(context);
}

}
