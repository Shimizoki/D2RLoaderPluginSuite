// The save file, the reward table and the settings. No game or SDK dependencies, so tests can use it.
//
// The save file (<character>.abs) and the IDs of claimed rewards are the same as in "Monster Kill Counter" 1.3.5 by
// yinyin333333, so the progress of a character carries over in both directions.
#pragma once

#include <d2rl_data/table.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kc {

inline constexpr uint32_t SuperUniqueBit  = 0x80000000U; // in a monster key: the rest is the hcIdx of SuperUniques
inline constexpr int      DifficultyCount = 3;
inline constexpr int      AllDifficulties = -1;

// Only A to Z, so the other bytes stay as they are. Reward hashes need this: they must not change.
inline auto AsciiLower(std::string_view text) -> std::string {
	std::string result(text);
	for (auto& c : result) {
		if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
	}
	return result;
}

inline auto Wide(std::string_view text) -> std::wstring {
	const int    size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
	std::wstring result(static_cast<size_t>(size), L'\0');
	if (size != 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
	return result;
}

// Lower case of UTF-8 text, for names in every language of the game. The same for every language of the system.
inline auto Lower(std::string_view text) -> std::string {
	if (std::ranges::none_of(text, [](char c) { return static_cast<unsigned char>(c) >= 0x80; })) return AsciiLower(text);
	const std::wstring wide = Wide(text);
	std::wstring       low(wide.size(), L'\0');
	if (LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, wide.data(), static_cast<int>(wide.size()), low.data(), static_cast<int>(low.size()), nullptr, nullptr, 0) == 0) return AsciiLower(text);
	const int   size = WideCharToMultiByte(CP_UTF8, 0, low.data(), static_cast<int>(low.size()), nullptr, 0, nullptr, nullptr);
	std::string result(static_cast<size_t>(size), '\0');
	WideCharToMultiByte(CP_UTF8, 0, low.data(), static_cast<int>(low.size()), result.data(), size, nullptr, nullptr);
	return result;
}

// The order of names: without case, and accented letters next to their plain ones.
inline auto Before(std::string_view left, std::string_view right) -> bool {
	const auto a = Wide(left), b = Wide(right);
	return CompareStringEx(LOCALE_NAME_INVARIANT, LINGUISTIC_IGNORECASE, a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), nullptr, nullptr, 0) == CSTR_LESS_THAN;
}

inline auto Trim(std::string_view text) -> std::string_view {
	const auto space = [](char c) { return c == ' ' || (c >= '\t' && c <= '\r'); };
	while (!text.empty() && space(text.front())) text.remove_prefix(1);
	while (!text.empty() && space(text.back())) text.remove_suffix(1);
	return text;
}

inline auto ParseInt(std::string_view text) -> std::optional<int> {
	text      = Trim(text);
	int value = 0;
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
	if (text.empty() || error != std::errc {} || end != text.data() + text.size()) return std::nullopt;
	return value;
}

inline auto Split(std::string_view text, char by) -> std::vector<std::string_view> {
	std::vector<std::string_view> parts;
	for (;;) {
		const auto at = text.find(by);
		parts.push_back(Trim(text.substr(0, at)));
		if (at == std::string_view::npos) return parts;
		text.remove_prefix(at + 1);
	}
}

// ---------------------------------------------------------------- progress

struct Counter {
	uint32_t monster    = 0; // not used for deaths
	uint8_t  difficulty = 0;
	bool     death      = false;

	auto operator<=>(const Counter&) const = default;
};

struct Progress {
	std::map<Counter, uint64_t> counts;
	std::set<uint64_t>          claimed;

	void Add(const Counter& counter, uint64_t amount = 1) { counts[counter] += amount; }

	// `difficulty` can be AllDifficulties.
	auto Sum(int difficulty, bool death, std::optional<uint32_t> monster = std::nullopt) const -> uint64_t {
		uint64_t sum = 0;
		for (const auto& [counter, count] : counts) {
			if (counter.death != death || (difficulty != AllDifficulties && counter.difficulty != difficulty)) continue;
			if (monster && counter.monster != *monster) continue;
			sum += count;
		}
		return sum;
	}

	void Merge(const Progress& other) {
		for (const auto& [counter, count] : other.counts) counts[counter] += count;
		claimed.insert(other.claimed.begin(), other.claimed.end());
	}
};

// ---------------------------------------------------------------- save file

namespace save {

inline auto Fnv32(std::string_view bytes) -> uint32_t {
	uint32_t hash = 0x811C9DC5U;
	for (const char c : bytes) hash = (hash ^ static_cast<uint8_t>(c)) * 0x01000193U;
	return hash;
}

template <typename T>
void Put(std::string& out, T value) {
	for (size_t i = 0; i < sizeof(T); ++i) out += static_cast<char>((static_cast<uint64_t>(value) >> (8 * i)) & 0xFF);
}

template <typename T>
auto Get(std::string_view bytes, size_t at) -> T {
	uint64_t value = 0;
	for (size_t i = 0; i < sizeof(T); ++i) value |= static_cast<uint64_t>(static_cast<uint8_t>(bytes[at + i])) << (8 * i);
	return static_cast<T>(value);
}

inline constexpr size_t   HeaderSize = 28;
inline constexpr size_t   RecordSize = 16;
inline constexpr uint64_t Schema     = 0x833EA1E9FC0B2116ULL; // a fixed value in every file

inline auto Encode(const Progress& progress) -> std::string {
	std::string records;
	for (const auto& [counter, count] : progress.counts) {
		Put<uint32_t>(records, counter.death ? 0U : counter.monster);
		Put<uint32_t>(records, counter.difficulty | (counter.death ? 4U : 0U));
		Put<uint64_t>(records, count);
	}
	std::string out = "ABS1";
	Put<uint16_t>(out, 2);
	Put<uint16_t>(out, HeaderSize);
	Put<uint32_t>(out, RecordSize);
	Put<uint32_t>(out, static_cast<uint32_t>(progress.counts.size()));
	Put<uint32_t>(out, Fnv32(records));
	Put<uint64_t>(out, Schema);
	out += records;

	std::string ids;
	for (const auto id : progress.claimed) Put<uint64_t>(ids, id);
	out += "RWD6";
	Put<uint32_t>(out, static_cast<uint32_t>(progress.claimed.size()));
	Put<uint32_t>(out, Fnv32(ids));
	return out + ids;
}

// Empty if the file is damaged or has a different format. Such a file must not be overwritten.
inline auto Decode(std::string_view bytes) -> std::optional<Progress> {
	if (bytes.size() < HeaderSize || !bytes.starts_with("ABS1") || Get<uint16_t>(bytes, 4) != 2 || Get<uint16_t>(bytes, 6) != HeaderSize) return std::nullopt;
	if (Get<uint32_t>(bytes, 8) != RecordSize || Get<uint64_t>(bytes, 20) != Schema) return std::nullopt;
	const size_t count = Get<uint32_t>(bytes, 12);
	if (count > (bytes.size() - HeaderSize) / RecordSize) return std::nullopt;
	const auto records = bytes.substr(HeaderSize, count * RecordSize);
	if (Fnv32(records) != Get<uint32_t>(bytes, 16)) return std::nullopt;

	Progress progress;
	for (size_t at = 0; at < records.size(); at += RecordSize) {
		const auto meta  = Get<uint32_t>(records, at + 4);
		auto       value = Get<uint64_t>(records, at + 8);
		if ((meta & 3U) >= DifficultyCount || (meta & ~7U) != 0) return std::nullopt;
		// An older patched build of 1.3.5 kept "kills since the last claim" and "kills used by claims" in the two halves.
		if (value >> 32 != 0) value = (value & 0xFFFFFFFFULL) + (value >> 32);
		progress.counts[{ Get<uint32_t>(records, at), static_cast<uint8_t>(meta & 3U), (meta & 4U) != 0 }] += value;
	}

	const auto footer = bytes.substr(HeaderSize + records.size());
	if (footer.empty()) return progress;
	if (footer.size() < 12 || !footer.starts_with("RWD6")) return std::nullopt;
	const size_t claims = Get<uint32_t>(footer, 4);
	const auto   ids    = footer.substr(12);
	if (ids.size() != claims * 8 || Fnv32(ids) != Get<uint32_t>(footer, 8)) return std::nullopt;
	for (size_t at = 0; at < ids.size(); at += 8) progress.claimed.insert(Get<uint64_t>(ids, at));
	return progress;
}

}

// ---------------------------------------------------------------- reward table

inline constexpr int OutputCount = 3;
inline constexpr int ModCount    = 5;

struct Mod {
	std::string code, chance, param, min, max;
};

struct Output {
	std::string               item, level, playerLevel, itemLevel;
	std::array<Mod, ModCount> mods;
};

enum class Target { Monster, TotalKills, Deaths };

struct Reward {
	std::string                     id; // the Id cell
	Target                          target     = Target::Monster;
	uint32_t                        required   = 0;
	int                             difficulty = 0; // or AllDifficulties
	bool                            repeatable = false;
	std::array<Output, OutputCount> outputs;
	uint64_t                        hash = 0; // what a claim is saved as
	// Of a dynamic reward only: the kills of all these monsters count.
	std::vector<uint32_t>           monsters;
};

inline constexpr uint64_t RepeatTag = 0x5EA7ULL;

inline auto IsRepeatableId(uint64_t id) -> bool { return (id >> 48) == RepeatTag; }

// The ID that claim number `number` (from 1) of a repeatable reward is saved as.
inline auto ClaimId(uint64_t id, uint64_t number) -> uint64_t {
	uint64_t x = id + number * 0x9E3779B97F4A7C15ULL;
	x          = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
	x          = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
	return (x ^ (x >> 31)) | 1;
}

inline auto DifficultyName(int difficulty) -> const char* {
	constexpr const char* Names[] { "all", "normal", "nightmare", "hell" };
	return Names[std::clamp(difficulty + 1, 0, 3)];
}

// The hash of 1.3.5: 64-bit FNV-1a over the cells of the row, with a 0xFF after each. `line` is the line in the file.
inline auto RewardHash(const Reward& reward, size_t line) -> uint64_t {
	uint64_t   hash = 0xCBF29CE484222325ULL;
	const auto add  = [&](std::string_view text) {
		for (const char c : text) hash = (hash ^ static_cast<uint8_t>(c)) * 0x100000001B3ULL;
		hash = (hash ^ 0xFFU) * 0x100000001B3ULL;
	};
	add(std::to_string(line));
	add(AsciiLower(reward.id));
	add(std::to_string(reward.required));
	add(DifficultyName(reward.difficulty));
	add(reward.target == Target::TotalKills ? "1" : "0");
	for (const auto& output : reward.outputs) {
		add(AsciiLower(output.item));
		add(output.level);
		add(output.playerLevel);
		add(output.itemLevel);
		for (const auto& mod : output.mods) {
			add(AsciiLower(mod.code));
			add(mod.chance);
			add(mod.param);
			add(mod.min);
			add(mod.max);
		}
	}
	if (hash == 0) hash = 1;
	if (reward.repeatable) return (hash & 0xFFFFFFFFFFFFULL) | (RepeatTag << 48);
	return IsRepeatableId(hash) ? hash ^ (1ULL << 63) : hash;
}

// The claims of a dynamic reward are saved under its first monster and its difficulty, so they do not depend on the
// language of the game or on the treasure class.
inline auto DynamicId(uint32_t monster, int difficulty) -> uint64_t {
	const uint64_t key = 0xD1A0'0000'0000'0000ULL | (static_cast<uint64_t>(difficulty) << 32) | monster;
	return (ClaimId(key, 1) & 0xFFFFFFFFFFFFULL) | (RepeatTag << 48);
}

struct RewardTable {
	std::vector<Reward> rewards;
	std::string         problem;            // not empty: the file has a different format
	std::vector<size_t> skippedLines;       // rows without a usable Id, killcount, output or difficulty
};

inline auto ParseRewards(std::string_view text) -> RewardTable {
	if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
	d2rl_data::Table table(text);
	RewardTable      result;

	const auto id         = table.Column("Id");
	const auto killcount  = table.Column("killcount");
	const auto output     = table.Column("output");
	const auto difficulty = table.Column("difficulty");
	if (!table.Problem().empty()) {
		result.problem = table.Problem();
		return result;
	}

	// The other columns can be missing.
	const auto names = Split(text.substr(0, text.find('\n')), '\t');
	const auto cell = [&](size_t row, const std::string& name) -> std::string {
		const auto found = std::find(names.begin(), names.end(), name);
		return found == names.end() ? std::string {} : std::string(table.Text(row, static_cast<size_t>(found - names.begin())));
	};

	for (size_t row = 0; row < table.RowCount(); ++row) {
		Reward reward;
		reward.id        = std::string(table.Text(row, id));
		const auto kills = ParseInt(table.Text(row, killcount));
		const auto level = Lower(Trim(table.Text(row, difficulty)));
		if (reward.id.empty() && table.Text(row, output).empty()) continue;

		if (level == "nightmare") reward.difficulty = 1;
		else if (level == "hell") reward.difficulty = 2;
		else if (level == "all") reward.difficulty = AllDifficulties;
		else if (level != "normal" && !level.empty()) reward.id.clear();

		if (reward.id.empty() || !kills || *kills <= 0 || table.Text(row, output).empty()) {
			result.skippedLines.push_back(row + 2);
			continue;
		}
		reward.required   = static_cast<uint32_t>(*kills);
		reward.target     = Lower(reward.id) == "total" ? Target::TotalKills : Lower(reward.id) == "deaths" ? Target::Deaths : Target::Monster;
		reward.repeatable = ParseInt(cell(row, "repeatable")).value_or(0) > 0;

		constexpr const char* Prefixes[] { "", "b ", "c " };
		constexpr const char* Outputs[] { "output", "output b", "output c" };
		for (int i = 0; i < OutputCount; ++i) {
			auto&             out    = reward.outputs[static_cast<size_t>(i)];
			const std::string prefix = Prefixes[i];
			out.item        = cell(row, Outputs[i]);
			out.level       = cell(row, prefix + "lvl");
			out.playerLevel = cell(row, prefix + "plvl");
			out.itemLevel   = cell(row, prefix + "ilvl");
			for (int m = 0; m < ModCount; ++m) {
				const std::string mod = prefix + "mod " + std::to_string(m + 1);
				out.mods[static_cast<size_t>(m)] = { cell(row, mod), cell(row, mod + " chance"), cell(row, mod + " param"), cell(row, mod + " min"), cell(row, mod + " max") };
			}
		}
		reward.hash = RewardHash(reward, row + 2);
		result.rewards.push_back(std::move(reward));
	}
	return result;
}

// How often a reward was claimed. Claims of a repeatable reward are saved as 1..n with no gaps.
inline auto Claims(const Progress& progress, const Reward& reward) -> uint64_t {
	if (!reward.repeatable) return progress.claimed.contains(reward.hash) ? 1 : 0;
	uint64_t count = 0;
	while (progress.claimed.contains(ClaimId(reward.hash, count + 1))) ++count;
	return count;
}

struct RewardState {
	uint64_t have    = 0; // kills that count for the next claim
	bool     claimed = false; // never true for a repeatable reward
	bool     ready   = false;
};

// `monster` is the key of the monster of the row. It is empty if the game has no monster with that name.
inline auto StateOf(const Progress& progress, const Reward& reward, std::optional<uint32_t> monster) -> RewardState {
	RewardState state;
	if (reward.target == Target::TotalKills) state.have = progress.Sum(reward.difficulty, false);
	else if (reward.target == Target::Deaths) state.have = progress.Sum(reward.difficulty, true);
	else if (!reward.monsters.empty()) {
		for (const auto key : reward.monsters) state.have += progress.Sum(reward.difficulty, false, key);
	} else if (monster) state.have = progress.Sum(reward.difficulty, false, monster);

	const auto claims = Claims(progress, reward);
	if (reward.repeatable) {
		const uint64_t used = claims * reward.required;
		state.have          = state.have > used ? state.have - used : 0;
	} else {
		state.claimed = claims != 0;
	}
	state.ready = !state.claimed && state.have >= reward.required;
	return state;
}

// Records one claim. Call it only after the items were given.
inline void Claim(Progress& progress, const Reward& reward) {
	progress.claimed.insert(reward.repeatable ? ClaimId(reward.hash, Claims(progress, reward) + 1) : reward.hash);
}

// ---------------------------------------------------------------- one output cell

// The syntax of a cube recipe output, "tc=Name", or "gld,amount=N".
struct ItemRequest {
	std::string treasureClass; // if not empty, the rest is not used
	std::string code;
	int         quality  = 2; // the game's item quality, 2 is normal
	int         sockets  = 0;
	int         copies   = 1; // qty=
	int         amount   = 0; // amount=, a stack size or gold. 0 = the game's default
	bool        ethereal = false;
};

inline auto ParseOutput(std::string_view text) -> std::optional<ItemRequest> {
	text = Trim(text);
	if (text.size() >= 2 && text.front() == '"' && text.back() == '"') text = Trim(text.substr(1, text.size() - 2));
	ItemRequest request;
	if (Lower(text.substr(0, 3)) == "tc=") {
		request.treasureClass = std::string(Trim(text.substr(3)));
		if (request.treasureClass.empty()) return std::nullopt;
		return request;
	}

	const auto parts = Split(text, ',');
	request.code     = std::string(parts.front());
	if (request.code.empty() || request.code.size() > 4) return std::nullopt;
	for (size_t i = 1; i < parts.size(); ++i) {
		const auto word  = Lower(parts[i]);
		const auto equal = word.find('=');
		const auto key   = word.substr(0, equal);
		const auto value = equal == std::string::npos ? std::nullopt : ParseInt(std::string_view(word).substr(equal + 1));
		constexpr std::string_view Qualities[] { "low", "nor", "hiq", "mag", "set", "rar", "uni", "crf" };
		if (const auto found = std::find(std::begin(Qualities), std::end(Qualities), word); found != std::end(Qualities)) {
			request.quality = static_cast<int>(found - std::begin(Qualities)) + 1;
		} else if (word == "eth") {
			request.ethereal = true;
		} else if (key == "sock" && value && *value >= 0 && *value <= 6) {
			request.sockets = *value;
		} else if (key == "qty" && value && *value > 0 && *value <= 100) {
			request.copies = *value;
		} else if (key == "amount" && value && *value > 0) {
			request.amount = *value;
		} else {
			return std::nullopt;
		}
	}
	return request;
}

// ---------------------------------------------------------------- settings

struct Settings {
	bool                     rewards = true;
	std::vector<std::string> excluded; // lower case
	// Monsters with no dynamic reward, because they cannot be killed again and again.
	std::vector<std::string> noRepeat { "izual", "ancientbarb1", "ancientbarb2", "ancientbarb3" };
};

// Reads the keys of this plugin from its TOML config. A section header is not needed.
inline auto ParseSettings(std::string_view text) -> Settings {
	std::string clean; // without comments
	for (bool quoted = false, comment = false; const char c : text) {
		if (c == '\n') comment = quoted = false;
		else if (c == '"') quoted = !quoted;
		else if (c == '#' && !quoted) comment = true;
		if (!comment) clean += c;
	}

	const auto value = [&](std::string_view key) -> std::string_view {
		std::string_view rest = clean;
		for (auto at = rest.find(key); at != std::string_view::npos; at = rest.find(key, at + 1)) {
			auto after = Trim(rest.substr(at + key.size()));
			if (after.starts_with('=') && (at == 0 || (rest[at - 1] == ' ' || rest[at - 1] == '\t' || rest[at - 1] == '\n' || rest[at - 1] == '\r'))) return Trim(after.substr(1));
		}
		return {};
	};

	Settings settings;
	settings.rewards = !value("rewards_enabled").starts_with("false");
	const auto names = [&](std::string_view key, std::vector<std::string>& into) {
		auto list = value(key);
		if (!list.starts_with('[')) return; // the key is missing: keep the default
		into.clear();
		list = list.substr(1, list.find(']') - 1);
		for (auto open = list.find('"'); open != std::string_view::npos; open = list.find('"')) {
			list.remove_prefix(open + 1);
			const auto close = list.find('"');
			if (close == std::string_view::npos) break;
			into.push_back(Lower(list.substr(0, close)));
			list.remove_prefix(close + 1);
		}
	};
	names("excluded_monsters", settings.excluded);
	names("dynamic_repeatable_exclude", settings.noRepeat);
	return settings;
}

// A list of names as the panel shows and takes it: divided by commas or new lines.
inline auto ParseNames(std::string_view text) -> std::vector<std::string> {
	std::vector<std::string> names;
	std::string              name;
	const auto               end = [&] {
		auto clean = Lower(Trim(name));
		if (!clean.empty() && std::find(names.begin(), names.end(), clean) == names.end()) names.push_back(std::move(clean));
		name.clear();
	};
	for (const char c : text) {
		if (c == ',' || c == '\n' || c == '\r') end();
		else if (c != '"' && c != '\\' && c != ']') name += c; // these would break the config file
	}
	end();
	return names;
}

inline auto JoinNames(const std::vector<std::string>& names) -> std::string {
	std::string text;
	for (const auto& name : names) text += (text.empty() ? "" : ", ") + name;
	return text;
}

// The whole config file, for what the panel saves.
inline auto FormatSettings(const Settings& settings) -> std::string {
	const auto list = [](const std::vector<std::string>& names) {
		std::string text = "[";
		for (size_t i = 0; i < names.size(); ++i) text += (i == 0 ? "\n\t\"" : i % 8 == 0 ? ",\n\t\"" : ", \"") + names[i] + "\"";
		return text + (names.empty() ? "]" : "\n]");
	};
	std::string text = "# The panel key is set in the Controls menu of D2RLoader. It has none by default.\n";
	text += "# The panel writes this file. These settings are in its Settings tab.\n[kill_counter]\n";
	text += std::string("rewards_enabled = ") + (settings.rewards ? "true" : "false") + "\n";
	text += "# Monsters with no dynamic repeatable reward, because they cannot be killed again and again.\n";
	text += "dynamic_repeatable_exclude = " + list(settings.noRepeat) + "\n";
	text += "# Monsters that are not counted: MonStats Id, superunique name, shown name, or row number.\n";
	text += "excluded_monsters = " + list(settings.excluded) + "\n";
	return text;
}

}
