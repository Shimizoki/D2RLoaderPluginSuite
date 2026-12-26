#include "report.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>

namespace report {

namespace {

constexpr uint64_t MaxSize = 64ULL * 1024 * 1024; // the game can run for days

std::mutex                      Lock;
std::ofstream                   File;
uint64_t                        Size    = 0;
bool                            Enabled = false;
std::map<std::string, uint64_t> Counters;

}

auto Open(const D2RL::PluginContext* context) -> std::string {
	wchar_t    folder[1024] {};
	uint32_t   needed = 0;
	const auto* api   = context->GetApi();
	if (api == nullptr || api->apiSize < D2RL::PluginApiGetStoragePathFieldEnd || api->getStoragePath == nullptr) return {};
	if (api->getStoragePath(context, D2RL::Storage::Kind::PluginData, folder, static_cast<uint32_t>(std::size(folder)), &needed) != D2RL::Storage::Result::Success) return {};

	std::error_code             error;
	const std::filesystem::path path = std::filesystem::path(folder) / "drop-log.tsv";
	std::filesystem::create_directories(path.parent_path(), error);
	std::filesystem::rename(path, std::filesystem::path(folder) / "drop-log.previous.tsv", error); // there is none the first time

	const std::scoped_lock lock(Lock);
	File.open(path, std::ios::binary | std::ios::trunc);
	if (!File) return {};
	const auto text = path.u8string();
	return { text.begin(), text.end() };
}

void SetEnabled(bool enabled) {
	const std::scoped_lock lock(Lock);
	Enabled = enabled;
}

void Line(const std::string& text) {
	const std::scoped_lock lock(Lock);
	if (!Enabled || !File.is_open() || Size > MaxSize) return;
	Size += text.size() + 1;
	File << text << '\n';
	File.flush(); // so that a crash does not lose the last lines
}

void Count(const std::string& what) {
	const std::scoped_lock lock(Lock);
	++Counters[what];
}

auto Summary() -> std::string {
	const std::scoped_lock lock(Lock);
	std::string            text;
	for (const auto& [what, count] : Counters) text += what + ": " + std::to_string(count) + "\n";
	return text.empty() ? "Nothing yet.\n" : text;
}

}
