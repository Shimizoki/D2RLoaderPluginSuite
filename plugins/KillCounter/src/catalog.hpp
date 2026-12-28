// The monsters of the game with their places, and the filters of the list. No game or SDK dependencies.
#pragma once

#include "model.hpp"

#include <d2rl_data/json.hpp>

#include <functional>

namespace kc {

enum class Kind { Normal, SuperUnique, Boss };

struct Monster {
	uint32_t      key = 0;
	std::string   code; // the MonStats Id, or the SuperUniques name
	std::string   name; // as the game shows it
	std::string   group; // monsters with the same one are one row: the English name in lower case, so it does not change with the language
	std::vector<std::string> aliases; // the name in every language, in lower case
	Kind          kind     = Kind::Normal;
	uint8_t       acts     = 0; // bit 1 to 5
	bool          excluded = false;
	bool          noRepeat = false; // has no dynamic reward
	std::array<std::string, DifficultyCount> treasure; // treasure class of each difficulty
	std::set<int> levels; // rows of Catalog::levels
};

struct Level {
	int         id  = 0;
	int         act = 1;
	std::string name; // as the game shows it
	std::string raw;  // as in the table
	std::vector<std::string> aliases; // the name in every language, in lower case
};

// Shown text of a string key, or an empty text.
using Strings = std::function<std::string(std::string_view key)>;

// The game puts the gender of a name in front of it in some languages, such as "[fs]".
inline auto PlainName(std::string_view text) -> std::string {
	if (text.starts_with('[')) {
		if (const auto end = text.find(']'); end != std::string_view::npos) text.remove_prefix(end + 1);
	}
	return std::string(text.substr(0, text.find('[')));
}

// The names of one string key in every language of the game.
struct Names {
	std::string              english;
	std::vector<std::string> all; // lower case, without repeats
};
using NameTable = std::map<std::string, Names, std::less<>>;

// Adds the wanted keys of one string file of the game (data/local/lng/strings). The first file with a key gives the English.
inline void ReadNames(std::string_view file, const std::set<std::string, std::less<>>& wanted, NameTable& out) {
	const auto root = d2rl_data::json::Parse(file);
	if (!root) return;
	for (const auto& entry : root->items) {
		const auto* key = entry.Get("Key");
		if (key == nullptr || !wanted.contains(key->text)) continue;
		auto& names = out[key->text];
		for (const auto& [language, value] : entry.members) {
			if (value.kind != d2rl_data::json::Value::Kind::String || language == "Key") continue;
			const auto name = PlainName(value.text);
			if (name.empty()) continue;
			if (language == "enUS" && names.english.empty()) names.english = name;
			if (auto low = Lower(name); std::find(names.all.begin(), names.all.end(), low) == names.all.end()) names.all.push_back(std::move(low));
		}
	}
}

namespace detail {

// The tables give only the act of these, their place is in the map files. {superunique hcIdx, level Id}
inline constexpr std::pair<int, int> UniquePlaces[] {
	{ 0, 3 }, { 1, 18 }, { 2, 9 }, { 3, 4 }, { 4, 5 }, { 5, 38 }, { 6, 25 }, { 7, 30 }, { 9, 33 }, { 10, 49 }, { 11, 60 }, { 12, 61 }, { 13, 43 }, { 14, 59 }, { 15, 64 },
	{ 16, 54 }, { 17, 44 }, { 18, 74 }, { 19, 66 }, { 19, 67 }, { 19, 68 }, { 19, 69 }, { 19, 70 }, { 19, 71 }, { 19, 72 }, { 20, 28 }, { 21, 85 }, { 22, 91 }, { 23, 78 },
	{ 24, 94 }, { 25, 92 }, { 26, 83 }, { 27, 83 }, { 28, 102 }, { 29, 83 }, { 30, 102 }, { 31, 102 }, { 36, 108 }, { 37, 108 }, { 38, 108 }, { 39, 39 }, { 40, 8 },
	{ 41, 107 }, { 42, 110 }, { 43, 120 }, { 44, 120 }, { 45, 120 }, { 47, 115 }, { 48, 110 }, { 49, 111 }, { 50, 111 }, { 51, 112 }, { 52, 121 }, { 53, 119 }, { 56, 111 },
	{ 59, 114 }, { 60, 124 }, { 61, 131 }, { 62, 131 }, { 63, 131 }, { 64, 131 }, { 65, 131 },
};
// {MonStats row, level Id}, only if the tables do not place the monster
inline constexpr std::pair<int, int> BossPlaces[] {
	{ 156, 37 }, { 211, 73 }, { 242, 102 }, { 243, 108 }, { 256, 105 }, { 267, 17 }, { 544, 132 }, { 572, 131 }, { 573, 131 }, { 704, 136 }, { 705, 136 }, { 706, 135 },
	{ 707, 133 }, { 708, 134 }, { 709, 136 }, { 745, 137 }, { 746, 137 }, { 747, 137 }, { 748, 137 }, { 749, 137 }, { 750, 137 },
};

// The rows as the game numbers them: without the "Expansion" line.
inline auto Rows(const d2rl_data::Table& table, size_t column) -> std::vector<size_t> {
	std::vector<size_t> rows;
	for (size_t row = 0; row < table.RowCount(); ++row) {
		const auto first = table.Text(row, column);
		if (first != "Expansion" && !first.empty()) rows.push_back(row);
	}
	return rows;
}

}

struct GameTables {
	std::string monstats, superuniques, levels, monpreset; // the last three can be empty
	// String files of the game with the names of monsters and levels. Without them a name counts in one language only.
	std::array<std::string, 7> names {};
};

class Catalog {
public:
	std::vector<Monster> monsters; // MonStats in row order, then the superuniques
	std::vector<Level>   levels;

	// Returns what does not fit in monstats.txt, or an empty text.
	static auto Build(const GameTables& files, const Strings& strings, const std::vector<std::string>& excluded, Catalog& out,
	    const std::vector<std::string>& noRepeat = {}) -> std::string {
		out = {};
		d2rl_data::Table mon(files.monstats);
		const auto       monId   = mon.Column("Id");
		const auto       nameStr = mon.Column("NameStr");
		const auto       boss    = mon.Column("boss");
		if (!mon.Problem().empty()) return mon.Problem();

		const auto shown = [&](std::string_view key, std::string_view fallback) {
			auto text = key.empty() ? std::string {} : PlainName(strings(key));
			return text.empty() ? std::string(fallback) : text;
		};

		std::set<std::string, std::less<>> wanted;
		const auto                         want = [&](const std::string& text, const char* column) {
			d2rl_data::Table probe(text);
			const auto       index = probe.Column(column);
			if (!probe.Problem().empty()) return;
			for (size_t row = 0; row < probe.RowCount(); ++row) wanted.emplace(probe.Text(row, index));
		};
		want(files.monstats, "NameStr");
		if (!files.superuniques.empty()) want(files.superuniques, "Name");
		if (!files.levels.empty()) want(files.levels, "LevelName");
		NameTable names;
		for (const auto& file : files.names) {
			if (!file.empty()) ReadNames(file, wanted, names);
		}
		const auto named = [&](Monster& monster, std::string_view key) {
			monster.name      = shown(key, monster.code);
			const auto  found = names.find(key);
			const auto  low   = Lower(monster.name);
			const bool  known = found != names.end() && !found->second.english.empty();
			monster.group     = known ? Lower(found->second.english) : low;
			if (found != names.end()) monster.aliases = found->second.all;
			if (std::find(monster.aliases.begin(), monster.aliases.end(), low) == monster.aliases.end()) monster.aliases.push_back(low);
		};

		std::map<std::string, size_t> byCode;
		const auto                    monRows = detail::Rows(mon, monId);
		for (const size_t row : monRows) {
			Monster monster;
			monster.key  = static_cast<uint32_t>(out.monsters.size());
			monster.code = std::string(mon.Text(row, monId));
			named(monster, mon.Text(row, nameStr));
			monster.kind = mon.Int(row, boss).value_or(0) != 0 ? Kind::Boss : Kind::Normal;
			byCode.emplace(Lower(monster.code), out.monsters.size());
			out.monsters.push_back(std::move(monster));
		}
		const size_t monsterCount = out.monsters.size();
		// The treasure classes are optional: without them there are only no dynamic rewards.
		for (int difficulty = 0; difficulty < DifficultyCount; ++difficulty) {
			constexpr const char* Columns[] { "TreasureClass", "TreasureClass(N)", "TreasureClass(H)" };
			d2rl_data::Table probe(files.monstats);
			const auto       column = probe.Column(Columns[difficulty]);
			if (!probe.Problem().empty()) continue;
			for (size_t i = 0; i < monRows.size(); ++i) out.monsters[i].treasure[static_cast<size_t>(difficulty)] = mon.Text(monRows[i], column);
		}

		std::map<std::string, size_t> uniqueByName;
		std::vector<std::pair<size_t, size_t>> made; // superunique, its base monster
		if (!files.superuniques.empty()) {
			d2rl_data::Table uni(files.superuniques);
			const auto       name = uni.Column("Superunique");
			const auto       key  = uni.Column("Name");
			const auto       base = uni.Column("Class");
			const auto       hc   = uni.Column("hcIdx");
			if (uni.Problem().empty()) {
				for (const size_t row : detail::Rows(uni, name)) {
					const auto index = uni.Int(row, hc);
					if (!index || *index < 0) continue;
					Monster monster;
					monster.key  = SuperUniqueBit | static_cast<uint32_t>(*index);
					monster.code = std::string(uni.Text(row, name));
					named(monster, uni.Text(row, key));
					monster.kind = Kind::SuperUnique;
					uniqueByName.emplace(Lower(monster.code), out.monsters.size());
					if (const auto found = byCode.find(Lower(uni.Text(row, base))); found != byCode.end()) made.emplace_back(out.monsters.size(), found->second);
					for (int difficulty = 0; difficulty < DifficultyCount; ++difficulty) {
						constexpr const char* Columns[] { "TC", "TC(N)", "TC(H)" };
						d2rl_data::Table probe(files.superuniques);
						const auto       column = probe.Column(Columns[difficulty]);
						if (probe.Problem().empty()) monster.treasure[static_cast<size_t>(difficulty)] = uni.Text(row, column);
					}
					out.monsters.push_back(std::move(monster));
				}
			}
		}

		out.ReadLevels(files.levels, shown, byCode);
		for (auto& level : out.levels) {
			if (const auto found = names.find(level.raw); found != names.end()) level.aliases = found->second.all;
		}

		const auto place = [&](Monster& monster, int levelId) {
			for (size_t l = 0; l < out.levels.size(); ++l) {
				if (out.levels[l].id == levelId) monster.levels.insert(static_cast<int>(l));
			}
		};
		for (auto& monster : out.monsters) {
			if ((monster.key & SuperUniqueBit) == 0) continue;
			for (const auto& [hc, level] : detail::UniquePlaces) {
				if ((monster.key & ~SuperUniqueBit) == static_cast<uint32_t>(hc)) place(monster, level);
			}
		}
		for (const auto& [unique, base] : made) out.monsters[base].levels.insert(out.monsters[unique].levels.begin(), out.monsters[unique].levels.end());
		for (const auto& [row, level] : detail::BossPlaces) {
			if (static_cast<size_t>(row) < monsterCount && out.monsters[static_cast<size_t>(row)].levels.empty()) place(out.monsters[static_cast<size_t>(row)], level);
		}

		// Minions and spawned monsters appear wherever their leader does.
		std::vector<std::pair<size_t, size_t>> follows;
		for (const char* column : { "minion1", "minion2", "spawn" }) {
			d2rl_data::Table probe(files.monstats);
			const auto       index = probe.Column(column);
			if (!probe.Problem().empty()) continue;
			for (size_t i = 0; i < monRows.size(); ++i) {
				const auto found = byCode.find(Lower(mon.Text(monRows[i], index)));
				if (found != byCode.end() && found->second != i) follows.emplace_back(i, found->second);
			}
		}
		for (bool changed = true; changed;) {
			changed = false;
			for (const auto& [leader, follower] : follows) {
				auto&      to     = out.monsters[follower].levels;
				const auto before = to.size();
				to.insert(out.monsters[leader].levels.begin(), out.monsters[leader].levels.end());
				changed = changed || to.size() != before;
			}
		}

		for (auto& monster : out.monsters) {
			for (const int l : monster.levels) monster.acts |= static_cast<uint8_t>(1U << out.levels[static_cast<size_t>(l)].act);
		}
		out.ReadPresets(files.monpreset, byCode, uniqueByName);

		out.Mark(excluded, &Monster::excluded);
		out.Mark(noRepeat, &Monster::noRepeat);
		return {};
	}

	auto Find(uint32_t key) const -> const Monster* {
		if ((key & SuperUniqueBit) == 0) return key < monsters.size() && monsters[key].key == key ? &monsters[key] : nullptr;
		const auto found = std::find_if(monsters.begin(), monsters.end(), [&](const Monster& m) { return m.key == key; });
		return found == monsters.end() ? nullptr : &*found;
	}

	// The monster of a reward row: a MonStats Id, a superunique name, or a shown name. The id and the English name go
	// first, so the answer is the same in every language. Then the name in any language.
	auto Resolve(std::string_view id) const -> const Monster* {
		const auto wanted = Lower(Trim(id));
		for (const auto& monster : monsters) {
			if (Lower(monster.code) == wanted) return &monster;
		}
		for (const auto& monster : monsters) {
			if (monster.group == wanted) return &monster;
		}
		for (const auto& monster : monsters) {
			if (std::find(monster.aliases.begin(), monster.aliases.end(), wanted) != monster.aliases.end()) return &monster;
		}
		return nullptr;
	}

	// The level of a zone filter: a key of the table, or a name in any language (older versions saved the shown name).
	auto Zone(std::string_view zone) const -> const Level* {
		for (const auto& level : levels) {
			if (level.raw == zone) return &level;
		}
		for (const auto& level : levels) {
			if (level.name == zone) return &level;
		}
		const auto low = Lower(zone);
		for (const auto& level : levels) {
			if (std::find(level.aliases.begin(), level.aliases.end(), low) != level.aliases.end()) return &level;
		}
		return nullptr;
	}

private:
	// Sets the flag of the monsters that a list names. A name in a different language counts only if nothing else has the
	// same text.
	void Mark(const std::vector<std::string>& values, bool Monster::* flag) {
		for (const auto& value : values) {
			const auto number = ParseInt(value);
			bool       found  = false;
			for (auto& monster : monsters) {
				if (value == Lower(monster.code) || value == monster.group || (number && static_cast<uint32_t>(*number) == monster.key)) monster.*flag = found = true;
			}
			if (found) continue;
			for (auto& monster : monsters) {
				if (std::find(monster.aliases.begin(), monster.aliases.end(), value) != monster.aliases.end()) monster.*flag = true;
			}
		}
	}

	template <typename Shown>
	void ReadLevels(const std::string& text, const Shown& shown, const std::map<std::string, size_t>& byCode) {
		if (text.empty()) return;
		d2rl_data::Table table(text);
		const auto       name = table.Column("Name");
		const auto       id   = table.Column("Id");
		const auto       act  = table.Column("Act");
		const auto       key  = table.Column("LevelName");
		if (!table.Problem().empty()) return;

		std::vector<size_t> lists;
		const auto          add = [&](const std::string& column) {
			d2rl_data::Table probe(text);
			const auto       index = probe.Column(column);
			if (probe.Problem().empty()) lists.push_back(index);
		};
		for (const char* prefix : { "mon", "nmon", "umon" }) {
			for (int i = 1; i <= 25; ++i) add(prefix + std::to_string(i));
		}
		for (int i = 1; i <= 4; ++i) add("cmon" + std::to_string(i));

		for (const size_t row : detail::Rows(table, name)) {
			const auto levelId = table.Int(row, id);
			if (!levelId || *levelId == 0) continue;
			const int index = static_cast<int>(levels.size());
			levels.push_back({ *levelId, std::clamp(table.Int(row, act).value_or(0) + 1, 1, 5), shown(table.Text(row, key), table.Text(row, name)), std::string(table.Text(row, key)) });
			for (const size_t column : lists) {
				const auto cell = table.Text(row, column);
				if (cell.empty()) continue;
				if (const auto found = byCode.find(Lower(cell)); found != byCode.end()) monsters[found->second].levels.insert(index);
			}
		}
	}

	void ReadPresets(const std::string& text, const std::map<std::string, size_t>& byCode, const std::map<std::string, size_t>& uniques) {
		if (text.empty()) return;
		d2rl_data::Table table(text);
		const auto       act   = table.Column("Act");
		const auto       place = table.Column("Place");
		if (!table.Problem().empty()) return;
		for (size_t row = 0; row < table.RowCount(); ++row) {
			const auto number = table.Int(row, act).value_or(0);
			if (number < 1 || number > 5) continue;
			const auto name = Lower(table.Text(row, place));
			for (const auto* map : { &byCode, &uniques }) {
				if (const auto found = map->find(name); found != map->end()) monsters[found->second].acts |= static_cast<uint8_t>(1U << number);
			}
		}
	}
};

// ---------------------------------------------------------------- the list

enum class TypeFilter { All, Normal, SuperUnique, Boss };
enum class SortBy { None, Name, Kills };

struct View {
	TypeFilter  type = TypeFilter::All;
	int         act  = 0; // 0 = all
	std::string zone;     // key of the level in the table, empty = all
	std::string search;
	SortBy      sort       = SortBy::None;
	bool        descending = false;
};

struct Row {
	std::string name;
	uint64_t    kills = 0;
};

// The level names that exist in an act (0 = all) and have a monster, without repeats.
inline auto ZoneNames(const Catalog& catalog, int act) -> std::vector<std::string> {
	std::set<int> used;
	for (const auto& monster : catalog.monsters) used.insert(monster.levels.begin(), monster.levels.end());
	std::vector<std::string> names;
	for (const int l : used) {
		const auto& level = catalog.levels[static_cast<size_t>(l)];
		if (act != 0 && level.act != act) continue;
		if (std::find(names.begin(), names.end(), level.name) == names.end()) names.push_back(level.name);
	}
	return names;
}

// What the view keeps for a zone of the list, so it stays when the language changes.
inline auto ZoneKey(const Catalog& catalog, std::string_view zone) -> std::string {
	const auto* level = catalog.Zone(zone);
	return level != nullptr ? level->raw : std::string(zone);
}

// The name of a kept zone in the list, or an empty text.
inline auto ZoneName(const Catalog& catalog, std::string_view zone) -> std::string {
	const auto* level = zone.empty() ? nullptr : catalog.Zone(zone);
	return level != nullptr ? level->name : std::string {};
}

// The search text: words for the monster name or code, plus "act:N" and "zone:part of a name".
struct Query {
	std::string   text; // of the name
	std::string   id;
	int           act    = 0;
	bool          byZone = false;
	std::set<int> levels;
};

// Words search the name. The tags act:, zone: and id: search for something else. A tag ends at a ';', at the next tag, or
// at the end of the search. An act is one word, so words after it are a name again.
inline auto ParseQuery(const Catalog& catalog, std::string_view search) -> Query {
	enum class Tag { None, Act, Zone, Id };
	Query       query;
	Tag         tag = Tag::None;
	std::string value; // of the tag so far

	const auto add = [](std::string& to, const std::string& word) { to += (to.empty() ? "" : " ") + word; };
	const auto end = [&] {
		if (!value.empty() && tag == Tag::Zone) {
			query.byZone = true;
			for (size_t l = 0; l < catalog.levels.size(); ++l) {
				const auto& level = catalog.levels[l];
				if (Lower(level.name).find(value) != std::string::npos || Lower(level.raw).find(value) != std::string::npos
				    || std::ranges::any_of(level.aliases, [&](const std::string& name) { return name.find(value) != std::string::npos; })) {
					query.levels.insert(static_cast<int>(l));
				}
			}
		} else if (!value.empty() && tag == Tag::Id) {
			query.id = value;
		}
		tag = Tag::None;
		value.clear();
	};
	const auto word = [&](std::string text) {
		constexpr std::pair<std::string_view, Tag> Tags[] { { "act:", Tag::Act }, { "zone:", Tag::Zone }, { "id:", Tag::Id } };
		for (const auto& [prefix, found] : Tags) {
			if (!text.starts_with(prefix)) continue;
			end();
			tag = found;
			text.erase(0, prefix.size());
			break;
		}
		if (text.empty()) return;
		if (tag == Tag::Act) {
			query.act = ParseInt(text).value_or(9);
			tag       = Tag::None;
		} else {
			add(tag == Tag::None ? query.text : value, text);
		}
	};

	const std::string all = Lower(search);
	std::string       next;
	for (const char c : all) {
		if (c != ' ' && c != ';') {
			next += c;
			continue;
		}
		word(std::exchange(next, {}));
		if (c == ';') end();
	}
	word(next);
	end();
	return query;
}

// Monsters with the same English name are one row. A monster with no kills and no known place is left out, unless the
// search asks for its name or id.
inline auto BuildRows(const Catalog& catalog, const Progress& progress, int difficulty, const View& view) -> std::vector<Row> {
	const auto query = ParseQuery(catalog, view.search);
	const auto zone  = ZoneName(catalog, view.zone);

	std::map<uint32_t, uint64_t> kills;
	for (const auto& [counter, count] : progress.counts) {
		if (!counter.death && counter.difficulty == difficulty) kills[counter.monster] += count;
	}

	std::vector<Row>              rows;
	std::map<std::string, size_t> byName;
	for (const auto& monster : catalog.monsters) {
		if (monster.excluded) continue;
		if (view.type != TypeFilter::All && static_cast<int>(monster.kind) != static_cast<int>(view.type) - 1) continue;
		if (view.act != 0 && (monster.acts >> view.act & 1) == 0) continue;
		if (query.act != 0 && (query.act > 7 || (monster.acts >> query.act & 1) == 0)) continue;
		const auto inZone = [&](const auto& wanted) {
			return std::any_of(monster.levels.begin(), monster.levels.end(), [&](int l) { return wanted(l, catalog.levels[static_cast<size_t>(l)]); });
		};
		if (!view.zone.empty() && !inZone([&](int, const Level& level) { return level.name == zone && (view.act == 0 || level.act == view.act); })) continue;
		if (query.byZone && !inZone([&](int l, const Level& level) { return query.levels.contains(l) && (query.act == 0 || level.act == query.act); })) continue;
		if (!query.text.empty() && Lower(monster.name).find(query.text) == std::string::npos && monster.group.find(query.text) == std::string::npos) continue;
		if (!query.id.empty() && Lower(monster.code).find(query.id) == std::string::npos) continue;

		const auto found = kills.find(monster.key);
		const auto count = found == kills.end() ? 0 : found->second;
		if (query.text.empty() && query.id.empty() && count == 0 && monster.acts == 0) continue;

		const auto [at, added] = byName.emplace(monster.group, rows.size());
		if (added) rows.push_back({ monster.name, count });
		else rows[at->second].kills += count;
	}

	if (view.sort != SortBy::None) {
		std::stable_sort(rows.begin(), rows.end(), [&](const Row& a, const Row& b) {
			const auto& left  = view.descending ? b : a;
			const auto& right = view.descending ? a : b;
			return view.sort == SortBy::Kills ? left.kills < right.kills : Before(left.name, right.name);
		});
	}
	return rows;
}

// Kills for one dynamic reward.
inline auto DynamicKills(Kind kind) -> uint32_t { return kind == Kind::Boss ? 10 : kind == Kind::SuperUnique ? 20 : 100; }

// A repeatable reward for each difficulty of each monster, which is a roll on its treasure class. Monsters of one kind
// with the same English name are one reward, as they are one row of the list.
inline auto DynamicRewards(const Catalog& catalog) -> std::vector<Reward> {
	std::vector<Reward> rewards;
	for (int difficulty = 0; difficulty < DifficultyCount; ++difficulty) {
		std::map<std::pair<std::string, Kind>, size_t> byName;
		for (const auto& monster : catalog.monsters) {
			const auto& treasure = monster.treasure[static_cast<size_t>(difficulty)];
			if (monster.excluded || monster.noRepeat || treasure.empty()) continue;
			const auto [at, added] = byName.emplace(std::pair(monster.group, monster.kind), rewards.size());
			if (added) {
				Reward reward;
				reward.id                    = monster.code;
				reward.required              = DynamicKills(monster.kind);
				reward.difficulty            = difficulty;
				reward.repeatable            = true;
				reward.outputs[0].item       = "tc=" + treasure;
				reward.outputs[0].playerLevel = "100"; // items of the player level, also for a claim in town
				reward.hash                  = DynamicId(monster.key, difficulty);
				rewards.push_back(std::move(reward));
			}
			rewards[at->second].monsters.push_back(monster.key);
		}
	}
	return rewards;
}

}
