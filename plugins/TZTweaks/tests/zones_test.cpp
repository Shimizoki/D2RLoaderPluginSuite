#include "../src/zone_data.hpp"
#include "stock_data.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

static auto Packet(const std::vector<int>& levels, int offset, int part = 1, int parts = 1) -> std::vector<uint8_t> {
	std::vector<uint8_t> bytes { 0x70, static_cast<uint8_t>(levels.size()), static_cast<uint8_t>(part), 0, static_cast<uint8_t>(parts), 0 };
	for (const int level : levels) {
		uint8_t entry[8] {};
		entry[offset] = static_cast<uint8_t>(level);
		bytes.insert(bytes.end(), entry, entry + 8);
	}
	return bytes;
}

static auto Add(tz::PacketDecoder& decoder, const std::vector<uint8_t>& packet) -> bool {
	return decoder.Add(packet.data(), packet.size());
}

static auto Replaced(std::string text, const std::string& from, const std::string& to) -> std::string {
	const auto at = text.find(from);
	CHECK(at != std::string::npos);
	return at == std::string::npos ? text : text.replace(at, from.size(), to);
}

static void Files() {
	constexpr char Now[] = "2026-12-25 18:00:00";
	const auto     text  = stock::ZonesJson();
	auto           live  = tz::ParseZones(text, Now);
	CHECK(live.problem.empty() && live.data.minutes == 30 && live.data.zones.size() == stock::Zones.size());
	for (size_t i = 0; i < live.data.zones.size() && i < stock::Zones.size(); ++i) {
		const auto& zone = live.data.zones[i];
		CHECK(zone.id == stock::Zones[i].id && zone.name == stock::Zones[i].name && zone.act == stock::Zones[i].act && zone.levels.size() == stock::Zones[i].levels.size());
	}

	for (const auto& zone : live.data.zones) CHECK(!tz::NameKeys(zone.id).empty());
	CHECK(tz::NameKeys("Act5-UberTristram").empty());

	// Different values are fine. A field that is gone or has a different type is not.
	CHECK(tz::ParseZones(Replaced(text, "\"bound_incl_max\":96", "\"bound_incl_max\":110"), Now).data.bounds[0][2].high == 110);
	CHECK(tz::ParseZones(Replaced(text, "\"zone_duration_minutes\":30", "\"zone_duration_minutes\":15"), Now).data.minutes == 15);
	for (const char* field : { "desecrated_zones", "zone_duration_minutes", "\"rotw\"", "bound_incl_min", "boost_level", "\"zones\"", "\"id\"", "\"levels\"", "level_id" }) {
		const auto broken = tz::ParseZones(Replaced(text, field, field[0] == '"' ? "\"renamed\"" : "renamed"), Now);
		CHECK(!broken.problem.empty() && broken.data.zones.empty());
	}
	CHECK(!tz::ParseZones(Replaced(text, "\"level_id\":2", "\"level_id\":\"2\""), Now).problem.empty());
	CHECK(tz::ParseZones(Replaced(text, "\"id\":\"Act1-BloodMoor\"", "\"id\":1"), Now).problem == "desecrated_zones[0].zones[0].id is not text"); // the format of old mods
	CHECK(!tz::ParseZones("", Now).problem.empty() && !tz::ParseZones(text.substr(0, text.size() - 1), Now).problem.empty());

	// Comments and trailing commas, a zone of a mod, and two configurations.
	const std::string limit  = R"({"defaults":{"bound_incl_min": 5, /* low */ "bound_incl_max": 50, "boost_level": 3,}})";
	const std::string limits = R"({"normal":)" + limit + R"(,"nightmare":)" + limit + R"(,"hell":)" + limit + "}";
	const auto config = [&](const char* start, const char* id) {
		return std::string(R"({"start_time_utc":")") + start + R"(", // when
			"zone_duration_minutes": 50, "break_duration_minutes": 10, "game_difficulties":{"expansion":)" + limits + R"(,"rotw":)" + limits + R"(},
			"zones":[{"id":")" + id + R"(","levels":[{"level_id":136},],},],})";
	};
	const auto modded = tz::ParseZones("\xEF\xBB\xBF{\"desecrated_zones\":[" + config("2022-01-01 00:00:00", "Act5-UberTristram") + "," + config("2099-01-01 00:00:00", "Later") + "]}", Now);
	CHECK(modded.problem.empty() && modded.data.minutes == 60 && modded.data.bounds[1][0].boost == 3 && modded.data.zones.size() == 1);
	CHECK(!modded.data.zones.empty() && modded.data.zones[0].name == "Uber Tristram" && modded.data.zones[0].act == 5);
	CHECK(tz::ActOf("Custom", 39) == 1 && tz::ActOf("Custom", 40) == 2 && tz::ActOf("Custom", 108) == 4 && tz::ActOf("Custom", 109) == 5);

	const auto levelsText = stock::LevelsText();
	const auto levels     = tz::ParseAreaLevels(levelsText).levels;
	CHECK(levels.size() == 133 && levels.at(2) == (std::array<int, 3> { 1, 36, 67 }) && levels.at(132) == (std::array<int, 3> { 43, 66, 85 }));
	const auto old = tz::ParseAreaLevels("Id\tMonLvlEx\n1\t2\n");
	CHECK(old.levels.empty() && old.problem == "the column MonLvlEx(N) is missing");

	// Without data nothing works, but nothing breaks.
	CHECK(tz::Zones().empty() && tz::LevelsOf(0).empty() && tz::PickZone({}, 0, 1) == -1 && !tz::FormatSettings({}).empty());
	live.data.areaLevels = levels;
	tz::SetData(std::move(live.data));
}

// Checks real files: zones_test <desecratedzones.json>...
static void RealFiles(int count, char** paths) {
	for (int i = 1; i < count; ++i) {
		std::ifstream     file(paths[i], std::ios::binary);
		const std::string text { std::istreambuf_iterator<char>(file), {} };
		const auto        parsed = tz::ParseZones(text, "2026-12-25 18:00:00");
		std::printf("%s: %zu zones, %d minutes, Hell %d-%d. %s\n", paths[i], parsed.data.zones.size(), parsed.data.minutes, parsed.data.bounds[1][2].low, parsed.data.bounds[1][2].high, parsed.problem.c_str());
	}
}

int main(int argc, char** argv) {
	RealFiles(argc, argv);
	Files();
	CHECK(tz::Zones().size() == 34);
	tz::LevelSet all;
	size_t       count = 0;
	for (size_t i = 0; i < tz::Zones().size(); ++i) {
		const auto levels = tz::LevelsOf(static_cast<int>(i));
		CHECK(tz::ZoneOf(levels) == static_cast<int>(i));
		count += levels.size();
		all.insert(levels.begin(), levels.end());
	}
	CHECK(all.size() == count); // no level is in two zones

	for (const int offset : { 0, 2, 4, 6 }) {
		tz::PacketDecoder decoder;
		tz::LevelSet      levels;
		CHECK(Add(decoder, Packet({ 100, 101, 102 }, offset)));
		CHECK(decoder.Offset() == offset);
		CHECK(decoder.Levels(levels) && levels == tz::LevelSet({ 100, 101, 102 }));
		CHECK(Add(decoder, Packet({ 100, 108 }, offset)));
		CHECK(decoder.Levels(levels) && levels == tz::LevelSet({ 100, 108 }));
		CHECK(Add(decoder, Packet({}, offset)));
		CHECK(decoder.Levels(levels) && levels.empty());
	}
	{
		tz::PacketDecoder decoder;
		tz::LevelSet      levels;
		CHECK(Add(decoder, Packet({ 100, 108 }, 0))); // not one zone, so not trusted
		CHECK(!decoder.Levels(levels));
		CHECK(!Add(decoder, Packet({ 100, 101 }, 0, 1, 2)));
		CHECK(Add(decoder, Packet({ 102 }, 0, 2, 2)));
		CHECK(decoder.Levels(levels) && levels == tz::LevelSet({ 100, 101, 102 }));
		auto bad = Packet({ 108 }, 0);
		CHECK(tz::PacketDecoder::ValidShape(bad.data(), bad.size()));
		bad.pop_back();
		CHECK(!tz::PacketDecoder::ValidShape(bad.data(), bad.size()));
		CHECK(!Add(decoder, bad));
	}

	CHECK(tz::DesecrateCommand(108, 99) == "cheat desecrate 108,-1,-1,-1,-1,99,107");
	CHECK(tz::DesecrateCommand(2, 70) == "cheat desecrate 2,-1,-1,-1,-1,70,1");
	CHECK(tz::DesecrateCommand(2, 69) == "cheat desecrate 2,-1,-1,-1,1,69,1");
	CHECK(tz::DesecrateCommand(39, 0) == "cheat desecrate 39,-1,-1,-1,-1,-1,1");

	size_t inActs = 0;
	for (int act = 1; act <= 5; ++act) inActs += tz::ZonesInAct(act).size();
	CHECK(inActs == tz::Zones().size() && tz::ZonesInAct(1).size() == 10);

	{
		const int   chaos = tz::FindZone("Act4-ChaosSanctuary");
		tz::ZoneSet everything;
		for (int i = 0; i < 34; ++i) everything.insert(i);
		tz::ZoneSet disabled;
		CHECK(!tz::SetAllowed(disabled, everything, false) && disabled.empty()); // one zone must stay on
		tz::ZoneSet others = everything;
		others.erase(chaos);
		CHECK(tz::SetAllowed(disabled, others, false) && disabled.size() == 33);
		CHECK(!tz::SetAllowed(disabled, { chaos }, false) && disabled.size() == 33);
		for (uint64_t hour = 0; hour < 50; ++hour) CHECK(tz::PickZone(disabled, 0, hour) == chaos);

		const auto text = tz::FormatSettings({ false, -1, 0, disabled });
		CHECK(tz::ParseSettings(text).disabled == disabled);
		CHECK(tz::SetAllowed(disabled, everything, true) && disabled.empty());
		CHECK(tz::ParseSettings(tz::FormatSettings({})).disabled.empty());
		CHECK(tz::ParseSettings("disabled_zones = \"Nope, Act1-BloodMoor\"\n").disabled == tz::ZoneSet({ 0 }));
		CHECK(tz::ParseSettings("max_level = 80\n").disabled.empty()); // a file from an older version

		// Every allowed zone comes up, no disabled one does, and turning off a different zone keeps the pick.
		tz::ZoneSet off = tz::ZonesInAct(1);
		tz::ZoneSet seen;
		for (uint64_t hour = 500'000; hour < 502'000; ++hour) {
			const int pick = tz::PickZone(off, 0, hour);
			CHECK(!off.contains(pick) && pick == tz::PickZone(off, 0, hour));
			tz::ZoneSet more = off;
			more.insert(pick == 33 ? 32 : 33);
			CHECK(tz::PickZone(more, 0, hour) == pick);
			seen.insert(pick);
		}
		CHECK(seen.size() == 24);
	}

	const tz::Settings saved { true, tz::FindZone("Act4-ChaosSanctuary"), 98 };
	const auto         loaded = tz::ParseSettings(tz::FormatSettings(saved));
	CHECK(loaded.enabled && loaded.zone == saved.zone && loaded.maxLevel == 98);
	CHECK(!tz::ParseSettings(tz::FormatSettings({})).enabled);
	CHECK(!tz::ParseSettings("force_zone = true\nzone = \"Nope\"\n").enabled);

	{
		// Apply, Default, and Discard work on this.
		tz::Choice saved { false, 4, 0, 0 };
		tz::Choice edit = saved;
		tz::FollowZone(saved, edit, 7); // a rotation without a selection by the player
		CHECK(saved.zone == 7 && edit == saved);
		edit.zone = 9;
		edit.cap  = 50;
		tz::FollowZone(saved, edit, 8); // a rotation keeps the selection and the other changes
		CHECK(saved.zone == 8 && edit.zone == 9 && edit.cap == 50);
		tz::FollowZone(saved, edit, 9); // the game chose the selected zone itself
		CHECK(edit.zone == saved.zone && !(edit == saved));

		CHECK(tz::DefaultChoice({ true, 9, 50, 30 }, 3) == tz::Choice({ false, 3, 0, 0 }));
		CHECK(tz::DefaultChoice({ true, 9, 50, 30 }, -1) == tz::Choice({ false, 9, 0, 0 })); // the game's zone is not known
		const tz::Choice untouched { false, 9, 0, 0 };
		CHECK(tz::DefaultChoice(untouched, -1) == untouched && tz::DefaultChoice(untouched, 9) == untouched); // Default is gray
	}
	CHECK(tz::SecondsLeft(60, 0) == 3'600 && tz::SecondsLeft(60, 3'599) == 1 && tz::SecondsLeft(60, 3'600) == 3'600 && tz::SecondsLeft(1, 61) == 59);
	for (int cap = 1; cap <= 99; ++cap) CHECK(tz::ParseSettings(tz::FormatSettings({ true, 0, cap })).maxLevel == cap);
	for (int minutes = 0; minutes <= 120; ++minutes) CHECK(tz::ParseSettings(tz::FormatSettings({ false, -1, 0, {}, minutes })).minutes == minutes);
	CHECK(tz::ParseSettings("zone_minutes = 121\n").minutes == 0 && tz::ParseSettings("max_level = 80\n").minutes == 0);

	// Levels that were seen in the game with a level 80 character: Blood Moor by cap, and Worldstone Keep.
	const auto level = [](const char* id, int difficulty, int player, int cap) { return tz::ExpectedLevel(tz::FindZone(id), difficulty, player, cap); };
	for (const int id : { 2, 8 }) CHECK(tz::Data().areaLevels.at(id)[0] == 1);
	CHECK(level("Act1-BloodMoor", 2, 80, 99).low == 82 && level("Act1-BloodMoor", 2, 80, 99).high == 82);
	CHECK(level("Act1-BloodMoor", 0, 80, 1).low == 1 && level("Act1-BloodMoor", 0, 80, 1).high == 1);
	CHECK(level("Act1-Jail", 2, 80, 0).low == 82 && level("Act1-Jail", 2, 80, 0).high == 82);
	CHECK(level("Act5-WorldstoneKeep", 2, 80, 1).low == 85 && level("Act5-WorldstoneKeep", 2, 80, 99).high == 85);
	CHECK(level("Act4-RiverOfFlame", 2, 80, 0).low == 84 && level("Act4-RiverOfFlame", 2, 80, 0).high == 85);
	CHECK(level("Act1-BloodMoor", 2, 40, 0).low == 70 && level("Act1-BloodMoor", 2, 99, 0).high == 96);
	CHECK(level("Act1-BloodMoor", 2, 0, 0).low == 0 && level("Act1-BloodMoor", 3, 80, 0).low == 0);

	{
		// The plugin's rotation always changes the zone, uses only allowed zones, and reaches all of them.
		tz::ZoneSet off = tz::ZonesInAct(1);
		tz::ZoneSet seen;
		int         current = -1;
		for (uint64_t period = 0; period < 2'000; ++period) {
			const int next = tz::RotationZone(off, 1, period, current);
			CHECK(next >= 0 && next != current && !off.contains(next));
			seen.insert(current = next);
		}
		CHECK(seen.size() == 24);
		tz::ZoneSet one;
		for (int i = 1; i < 34; ++i) one.insert(i);
		CHECK(tz::RotationZone(one, 1, 5, 0) == 0); // the only allowed zone stays
	}

	std::printf(failures == 0 ? "All tests passed.\n" : "%d checks failed.\n", failures);
	return failures == 0 ? 0 : 1;
}
