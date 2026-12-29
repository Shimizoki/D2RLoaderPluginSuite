// The text of a plugin in the language of the game. D2RLoader resolves "@plugin-id:Key" in layouts. Text that the code
// sets on a widget needs Get, because setText shows such a reference as it is.
//
// A plugin has its strings in src/strings.json, as an array of { "Key": "...", "enUS": "...", "deDE": "..." }, and embeds
// the file with this line in its plugin.rc:   SHIMIZOKI_STRINGS RCDATA "strings.json"
// English is needed. It fills every language without a translation, because the game shows "string not found" for one.
// {0}, {1} and so on stand for values, so that a translation can put them in a different order.
#pragma once

#include "layout.hpp"

#include <d2rl_data/json.hpp>
#include <d2rl_data/names.hpp>

#include <D2RLPlugin/api.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <array>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace d2rl_ui {

namespace strings {

inline constexpr std::array<const char*, 13> Languages { "enUS", "zhTW", "deDE", "esES", "frFR", "itIT", "koKR", "plPL", "esMX", "jaJP", "ptBR", "ruRU", "zhCN" };

struct Table {
	std::string                                     json;    // for D2RLoader, with every language
	std::map<std::string, std::string, std::less<>> english; // by key
	std::string                                     problem; // not empty: the files cannot be used
};

// Puts the value n in the place of each {n}. A {n} without a value stays.
inline auto Fill(std::string_view pattern, std::initializer_list<std::string_view> values) -> std::string {
	std::string result;
	for (size_t i = 0; i < pattern.size(); ++i) {
		if (pattern[i] == '{' && i + 2 < pattern.size() && pattern[i + 2] == '}' && pattern[i + 1] >= '0' && static_cast<size_t>(pattern[i + 1] - '0') < values.size()) {
			result += values.begin()[pattern[i + 1] - '0'];
			i += 2;
		} else {
			result += pattern[i];
		}
	}
	return result;
}

inline auto Placeholders(std::string_view text) -> std::set<char> {
	std::set<char> found;
	for (size_t i = 0; i + 2 < text.size(); ++i) {
		if (text[i] == '{' && text[i + 2] == '}' && text[i + 1] >= '0' && text[i + 1] <= '9') found.insert(text[i + 1]);
	}
	return found;
}

// Checks the files and adds the English text for every missing language.
inline auto Merge(std::initializer_list<std::string_view> files) -> Table {
	Table      table;
	const auto fail = [&](const std::string& what) {
		table.problem = what;
		return table;
	};
	std::vector<std::string> records;
	for (const auto file : files) {
		// The JSON reader does not decode these.
		if (file.find("\\u") != std::string_view::npos) return fail("write the character itself and not \\u");
		const auto root = d2rl_data::json::Parse(file);
		if (!root || root->kind != d2rl_data::json::Value::Kind::Array) return fail("not a JSON array");
		for (const auto& entry : root->items) {
			const auto* key     = entry.Get("Key");
			const auto* english = entry.Get("enUS");
			if (key == nullptr || key->text.empty()) return fail("an entry has no Key");
			if (english == nullptr || english->kind != d2rl_data::json::Value::Kind::String) return fail(key->text + " has no enUS text");
			if (!table.english.emplace(key->text, english->text).second) return fail(key->text + " is there twice");
			for (const auto& [name, value] : entry.members) {
				bool known = name == "Key";
				for (const char* language : Languages) known = known || name == language;
				if (!known) return fail(key->text + " has the unknown language " + name);
				if (name != "Key" && Placeholders(value.text) != Placeholders(english->text)) return fail(key->text + " has other values in " + name + " than in enUS");
			}
			std::string record = R"({"Key":)" + Quote(key->text);
			for (const char* language : Languages) {
				const auto* text = entry.Get(language);
				record += ',' + Quote(language) + ':' + Quote(text != nullptr ? text->text : english->text);
			}
			records.push_back(record + '}');
		}
	}
	table.json = "[" + Join(records) + "]";
	return table;
}

}

class Strings;

// The strings of this DLL, set by Load. A control uses it to get the text of a reference that its layout holds.
inline const Strings* LoadedStrings = nullptr;

class Strings {
public:
	explicit Strings(const char* pluginId) : id_(pluginId) {}

	// Registers the embedded strings.json. Call this at load, before any layout. `localization` can be null: then Get has
	// only the English text.
	auto Load(const D2RL::PluginContext* context, const D2RL::ResourceService* resources, const D2RL::LocalizationService* localization) -> bool {
		LoadedStrings = this;
		context_      = context;
		localization_ = localization;
		table_        = strings::Merge({ Embedded() });
		if (!table_.problem.empty()) {
			context->LogError(("strings.json: " + table_.problem).c_str());
			return false;
		}
		const std::string                           path = std::string("data/local/lng/strings/d2rloader/") + id_ + "/strings.json";
		const D2RL::Resources::ResourceRegistration resource {
			.structSize = D2RL::Resources::ResourceRegistrationSize,
			.path       = path.c_str(),
			.bytes      = table_.json.data(),
			.byteCount  = static_cast<decltype(D2RL::Resources::ResourceRegistration::byteCount)>(table_.json.size()),
		};
		D2RL::Resources::RegistrationHandle handle = D2RL::Resources::InvalidHandle;
		return resources->registerResource(context, &resource, &handle) == D2RL::Resources::Result::Success;
	}

	auto Has(std::string_view key) const -> bool { return table_.english.find(key) != table_.english.end(); }

	// For a layout.
	auto Ref(std::string_view key) const -> std::string { return "@" + std::string(id_) + ":" + std::string(key); }

	// For text that the code sets. A key of this plugin, with its values.
	auto Get(std::string_view key, std::initializer_list<std::string_view> values = {}) const -> std::string {
		const auto english = table_.english.find(key);
		return strings::Fill(Lookup(key, english == table_.english.end() ? key : std::string_view(english->second)), values);
	}

	// The text behind what a layout shows: a reference to this plugin or to the game, or else the text itself.
	auto Shown(std::string_view item) const -> std::string {
		const std::string own = Ref("");
		if (item.starts_with(own)) return Get(item.substr(own.size()));
		if (item.starts_with("@d2r:")) return Game(item.substr(1), item.substr(5));
		return std::string(item);
	}

	// A text of the game, for example "d2r:Akara".
	auto Game(std::string_view key, std::string_view fallback) const -> std::string { return d2rl_data::PlainName(Lookup(key, fallback)); }

private:
	auto Lookup(std::string_view key, std::string_view fallback) const -> std::string {
		char       text[1024] {};
		const auto name = std::string(key);
		if (localization_ == nullptr || localization_->getStringByKey(context_, name.c_str(), text, sizeof(text), nullptr) != D2RL::Localization::Result::Success) return std::string(fallback);
		return text;
	}

	// The file in the resources of the DLL that has this code, or an empty text.
	static auto Embedded() -> std::string_view {
		static const char here   = 0;
		HMODULE           module = nullptr;
		if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&here), &module)) return {};
		const HRSRC found = FindResourceW(module, L"SHIMIZOKI_STRINGS", reinterpret_cast<LPCWSTR>(RT_RCDATA));
		if (found == nullptr) return {};
		const HGLOBAL loaded = LoadResource(module, found);
		if (loaded == nullptr) return {};
		return { static_cast<const char*>(LockResource(loaded)), SizeofResource(module, found) };
	}

	const char*                     id_;
	const D2RL::PluginContext*      context_      = nullptr;
	const D2RL::LocalizationService* localization_ = nullptr;
	strings::Table                  table_;
};

}
