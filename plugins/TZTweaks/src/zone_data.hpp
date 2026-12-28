// Turns desecratedzones.json and levels.txt into tz::GameData. No game or SDK dependencies, so tests can use it.
//
// Values can be different in every mod and every game version, and the plugin uses them as they are. Only a field that
// is missing or has a different type is a problem, because then the plugin does not know the format anymore.
#pragma once

#include "zones.hpp"

#include <d2rl_data/json_fields.hpp>
#include <d2rl_data/table.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tz {

struct ParsedZones {
	GameData    data;
	std::string problem; // the field that does not fit, or empty
};

struct ParsedLevels {
	AreaLevelMap levels;
	std::string  problem;
};

// The display names of the stock zones, in the order of the game. A mod can have other zones: see TitleOf.
inline constexpr std::pair<std::string_view, std::string_view> StockNames[] {
	{ "Act1-BloodMoor", "Blood Moor" },
	{ "Act1-ColdPlains", "Cold Plains" },
	{ "Act1-BurialGrounds", "Burial Grounds" },
	{ "Act1-Tristram", "Stony Field / Tristram" },
	{ "Act1-DarkWood", "Dark Wood" },
	{ "Act1-Tower", "Black Marsh / Tower" },
	{ "Act1-Monastery", "Tamoe / Pit" },
	{ "Act1-Jail", "Barracks / Jail" },
	{ "Act1-Catacombs", "Cathedral / Catacombs" },
	{ "Act1-MooMooFarm", "Moo Moo Farm" },
	{ "Act2-Sewers", "Lut Gholein Sewers" },
	{ "Act2-RockyWaste", "Rocky Waste" },
	{ "Act2-DryHills", "Dry Hills" },
	{ "Act2-FarOasis", "Far Oasis" },
	{ "Act2-LostCity", "Lost City" },
	{ "Act2-ArcaneSanctuary", "Arcane Sanctuary" },
	{ "Act2-TalRashas", "Tal Rasha's Tombs" },
	{ "Act3-SpiderForest", "Spider Forest" },
	{ "Act3-GreatMarsh", "Great Marsh" },
	{ "Act3-FlayerJungle", "Flayer Jungle" },
	{ "Act3-Kurast", "Kurast" },
	{ "Act3-Travincal", "Travincal" },
	{ "Act3-DuranceOfHate", "Durance of Hate" },
	{ "Act4_OuterSteppes", "Outer Steppes" },
	{ "Act4-RiverOfFlame", "River of Flame" },
	{ "Act4-ChaosSanctuary", "Chaos Sanctuary" },
	{ "Act5-BloodyFoothils", "Bloody Foothills" },
	{ "Act5-ArreatPlateau", "Arreat Plateau" },
	{ "Act5-CrystallinePassage", "Crystalline Passage" },
	{ "Act5-GlacialTrail", "Glacial Trail" },
	{ "Act5-FrozenTundra", "Frozen Tundra" },
	{ "Act5-AncientsWay", "Ancients' Way" },
	{ "Act5-Halls", "Nihlathak's Halls" },
	{ "Act5-WorldstoneKeep", "Worldstone Keep" },
};

// The parts of the shown name of a stock zone, joined with " / ". A "d2r:" part is the name of a level in the game, so it
// has every language of the game. The other parts are in strings.json. A zone of a mod has no parts.
inline auto NameKeys(std::string_view id) -> std::vector<std::string_view> {
	static const std::pair<std::string_view, std::vector<std::string_view>> Keys[] {
		{ "Act1-BloodMoor", { "d2r:Blood Moor" } },
		{ "Act1-ColdPlains", { "d2r:Cold Plains" } },
		{ "Act1-BurialGrounds", { "d2r:Burial Grounds" } },
		{ "Act1-Tristram", { "d2r:Stony Field", "d2r:Tristram" } },
		{ "Act1-DarkWood", { "d2r:Dark Wood" } },
		{ "Act1-Tower", { "ZoneTower" } },
		{ "Act1-Monastery", { "ZoneMonastery" } },
		{ "Act1-Jail", { "ZoneJail" } },
		{ "Act1-Catacombs", { "ZoneCatacombs" } },
		{ "Act1-MooMooFarm", { "d2r:Moo Moo Farm" } },
		{ "Act2-Sewers", { "ZoneSewers" } },
		{ "Act2-RockyWaste", { "d2r:Rocky Waste" } },
		{ "Act2-DryHills", { "d2r:Dry Hills" } },
		{ "Act2-FarOasis", { "d2r:Far Oasis" } },
		{ "Act2-LostCity", { "d2r:Lost City" } },
		{ "Act2-ArcaneSanctuary", { "d2r:Arcane Sanctuary" } },
		{ "Act2-TalRashas", { "ZoneTombs" } },
		{ "Act3-SpiderForest", { "d2r:Spider Forest" } },
		{ "Act3-GreatMarsh", { "d2r:Great Marsh" } },
		{ "Act3-FlayerJungle", { "d2r:Flayer Jungle" } },
		{ "Act3-Kurast", { "ZoneKurast" } },
		{ "Act3-Travincal", { "d2r:Travincal" } },
		{ "Act3-DuranceOfHate", { "ZoneDurance" } },
		{ "Act4_OuterSteppes", { "d2r:Outer Steppes" } },
		{ "Act4-RiverOfFlame", { "d2r:River of Flame" } },
		{ "Act4-ChaosSanctuary", { "d2r:Chaos Sanctum" } },
		{ "Act5-BloodyFoothils", { "d2r:Bloody Foothills" } },
		{ "Act5-ArreatPlateau", { "d2r:Arreat Plateau" } },
		{ "Act5-CrystallinePassage", { "d2r:Crystalized Cavern Level 1" } },
		{ "Act5-GlacialTrail", { "d2r:Crystalized Cavern Level 2" } },
		{ "Act5-FrozenTundra", { "d2r:Tundra Wastelands" } },
		{ "Act5-AncientsWay", { "d2r:Glacial Caves Level 1" } },
		{ "Act5-Halls", { "ZoneHalls" } },
		{ "Act5-WorldstoneKeep", { "ZoneKeep" } },
	};
	for (const auto& [zone, keys] : Keys) {
		if (zone == id) return keys;
	}
	return {};
}

inline auto StockIndex(std::string_view id) -> size_t {
	return static_cast<size_t>(std::find_if(std::begin(StockNames), std::end(StockNames), [&](const auto& entry) { return entry.first == id; }) - std::begin(StockNames));
}

// "Act2-LostCity" has the act 2. Without such a start, the level tells the act.
inline auto ActOf(std::string_view id, int level) -> int {
	if (id.size() > 3 && id.starts_with("Act") && id[3] >= '1' && id[3] <= '5') return id[3] - '0';
	constexpr int LastLevels[] { 39, 74, 102, 108 };
	int           act = 1;
	for (const int last : LastLevels) act += level > last ? 1 : 0;
	return act;
}

inline auto TitleOf(std::string_view id) -> std::string {
	if (const auto index = StockIndex(id); index < std::size(StockNames)) return std::string(StockNames[index].second);
	const auto  start = id.starts_with("Act") ? id.find_first_of("-_") : std::string_view::npos;
	const auto  name  = start == std::string_view::npos || start + 1 >= id.size() ? id : id.substr(start + 1);
	std::string title;
	for (const char c : name) {
		const bool upper = std::isupper(static_cast<unsigned char>(c)) != 0;
		if (upper && !title.empty() && std::islower(static_cast<unsigned char>(title.back())) != 0) title += ' ';
		title += c == '_' || c == '-' ? ' ' : c;
	}
	return title;
}

// `now` is the UTC time as "2026-12-25 18:00:00". A file can have several configurations for different times.
inline auto ParseZones(std::string_view text, std::string_view now) -> ParsedZones {
	d2rl_data::json::Document document(text);
	GameData                  data;
	const auto                configs = document.Root().Get("desecrated_zones");
	const auto                list    = configs.Items();
	if (list.empty()) configs.Reject("is empty");
	if (!document.Problem().empty()) return { {}, document.Problem() };

	auto config = list.front();
	for (const auto& item : list) {
		const auto start = item.Has("start_time_utc") ? item.Get("start_time_utc").Text() : std::string();
		const auto end   = item.Has("end_time_utc") ? item.Get("end_time_utc").Text() : std::string();
		if (!start.empty() && start <= now && (end.empty() || now < end)) config = item;
	}

	const auto length = config.Get("zone_duration_minutes");
	data.minutes      = length.Int();
	if (data.minutes < 1) length.Reject("is below 1");
	if (config.Has("break_duration_minutes")) data.minutes += std::max(config.Get("break_duration_minutes").Int(), 0);

	constexpr const char* Versions[] { "expansion", "rotw" };
	constexpr const char* Difficulties[] { "normal", "nightmare", "hell" };
	for (size_t version = 0; version < 2; ++version) {
		for (size_t difficulty = 0; difficulty < 3; ++difficulty) {
			const auto limits = config.Get("game_difficulties").Get(Versions[version]).Get(Difficulties[difficulty]).Get("defaults");
			const int  low    = limits.Get("bound_incl_min").Int();
			data.bounds[version][difficulty] = { low, std::max(low, limits.Get("bound_incl_max").Int()), limits.Get("boost_level").Int() };
		}
	}

	const auto zones = config.Get("zones");
	for (const auto& item : zones.Items()) {
		const auto id = item.Get("id").Text();
		if (id.empty()) item.Get("id").Reject("is empty");
		Zone zone { id, TitleOf(id), 0, {} };
		for (const auto& entry : item.Get("levels").Items()) {
			zone.levels.push_back({ entry.Get("level_id").Int(), entry.Has("waypoint_level_id") ? entry.Get("waypoint_level_id").Int() : 0 });
		}
		const bool known = std::any_of(data.zones.begin(), data.zones.end(), [&](const Zone& other) { return other.id == zone.id; });
		if (zone.levels.empty() || known) continue;
		zone.act = ActOf(zone.id, zone.levels.front().id);
		data.zones.push_back(std::move(zone));
	}
	if (data.zones.empty()) zones.Reject("has no zone with levels");
	if (!document.Problem().empty()) return { {}, document.Problem() };
	std::stable_sort(data.zones.begin(), data.zones.end(), [](const Zone& a, const Zone& b) { return std::pair(a.act, StockIndex(a.id)) < std::pair(b.act, StockIndex(b.id)); });
	return { std::move(data), {} };
}

// The monster levels by level ID: the MonLvlEx columns of levels.txt.
inline auto ParseAreaLevels(std::string_view text) -> ParsedLevels {
	d2rl_data::Table table(text);
	const size_t     id = table.Column("Id");
	const size_t     levels[] { table.Column("MonLvlEx"), table.Column("MonLvlEx(N)"), table.Column("MonLvlEx(H)") };
	if (!table.Problem().empty()) return { {}, table.Problem() };
	ParsedLevels result;
	for (size_t row = 0; row < table.RowCount(); ++row) {
		const auto number = [&](size_t difficulty) { return table.Int(row, levels[difficulty]).value_or(0); };
		if (const auto level = table.Int(row, id)) result.levels[*level] = { number(0), number(1), number(2) };
	}
	return result;
}

}
