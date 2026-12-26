// The values of the stock files of D2R 3.x, as test data in the format of these files.
#pragma once

#include <string>
#include <vector>

namespace stock {

struct Level {
	int id;
	int waypoint; // 0 when the file has none
};

struct Zone {
	const char*        id;
	const char*        name;
	int                act;
	std::vector<Level> levels;
};

inline const std::vector<Zone> Zones {
	{ "Act1-BloodMoor", "Blood Moor", 1, { { 2, 1 }, { 8, 0 } } },
	{ "Act1-ColdPlains", "Cold Plains", 1, { { 3, 3 }, { 9, 0 }, { 13, 0 } } },
	{ "Act1-BurialGrounds", "Burial Grounds", 1, { { 17, 3 }, { 18, 0 }, { 19, 0 } } },
	{ "Act1-Tristram", "Stony Field / Tristram", 1, { { 4, 4 }, { 38, 0 } } },
	{ "Act1-DarkWood", "Dark Wood", 1, { { 5, 5 }, { 10, 0 }, { 14, 0 } } },
	{ "Act1-Tower", "Black Marsh / Tower", 1, { { 6, 6 }, { 11, 0 }, { 15, 0 }, { 20, 0 }, { 21, 0 }, { 22, 0 }, { 23, 0 }, { 24, 0 }, { 25, 0 } } },
	{ "Act1-Monastery", "Tamoe / Pit", 1, { { 7, 0 }, { 27, 27 }, { 12, 0 }, { 16, 0 }, { 26, 0 } } },
	{ "Act1-Jail", "Barracks / Jail", 1, { { 28, 0 }, { 29, 29 }, { 30, 0 }, { 31, 0 } } },
	{ "Act1-Catacombs", "Cathedral / Catacombs", 1, { { 33, 32 }, { 34, 0 }, { 35, 35 }, { 36, 0 }, { 37, 0 }, { 32, 0 } } },
	{ "Act1-MooMooFarm", "Moo Moo Farm", 1, { { 39, 1 } } },
	{ "Act2-Sewers", "Lut Gholein Sewers", 2, { { 47, 40 }, { 48, 48 }, { 49, 0 } } },
	{ "Act2-RockyWaste", "Rocky Waste", 2, { { 41, 40 }, { 55, 0 }, { 59, 0 } } },
	{ "Act2-DryHills", "Dry Hills", 2, { { 42, 42 }, { 56, 0 }, { 57, 57 }, { 60, 0 } } },
	{ "Act2-FarOasis", "Far Oasis", 2, { { 43, 43 }, { 62, 0 }, { 63, 0 }, { 64, 0 } } },
	{ "Act2-LostCity", "Lost City", 2, { { 44, 44 }, { 45, 0 }, { 58, 0 }, { 61, 0 }, { 65, 0 } } },
	{ "Act2-ArcaneSanctuary", "Arcane Sanctuary", 2, { { 74, 74 }, { 50, 0 }, { 51, 0 }, { 52, 52 }, { 53, 0 }, { 54, 0 } } },
	{ "Act2-TalRashas", "Tal Rasha's Tombs", 2, { { 66, 46 }, { 67, 0 }, { 68, 0 }, { 69, 0 }, { 70, 0 }, { 71, 0 }, { 72, 0 }, { 73, 0 }, { 46, 0 } } },
	{ "Act3-SpiderForest", "Spider Forest", 3, { { 76, 76 }, { 84, 0 }, { 85, 0 } } },
	{ "Act3-GreatMarsh", "Great Marsh", 3, { { 77, 77 } } },
	{ "Act3-FlayerJungle", "Flayer Jungle", 3, { { 78, 78 }, { 88, 0 }, { 89, 0 }, { 91, 0 }, { 86, 0 }, { 87, 0 }, { 90, 0 } } },
	{ "Act3-Kurast", "Kurast", 3, { { 80, 80 }, { 79, 79 }, { 81, 81 }, { 82, 0 }, { 92, 0 }, { 93, 0 }, { 94, 0 }, { 95, 0 }, { 96, 0 }, { 97, 0 }, { 98, 0 }, { 99, 0 } } },
	{ "Act3-Travincal", "Travincal", 3, { { 83, 83 } } },
	{ "Act3-DuranceOfHate", "Durance of Hate", 3, { { 100, 0 }, { 101, 101 }, { 102, 0 } } },
	{ "Act4_OuterSteppes", "Outer Steppes", 4, { { 104, 103 }, { 105, 0 } } },
	{ "Act4-RiverOfFlame", "River of Flame", 4, { { 106, 106 }, { 107, 107 } } },
	{ "Act4-ChaosSanctuary", "Chaos Sanctuary", 4, { { 108, 107 } } },
	{ "Act5-BloodyFoothils", "Bloody Foothills", 5, { { 110, 0 }, { 111, 111 }, { 125, 0 } } },
	{ "Act5-ArreatPlateau", "Arreat Plateau", 5, { { 112, 112 }, { 126, 0 } } },
	{ "Act5-CrystallinePassage", "Crystalline Passage", 5, { { 113, 113 }, { 114, 0 } } },
	{ "Act5-GlacialTrail", "Glacial Trail", 5, { { 115, 115 }, { 116, 0 } } },
	{ "Act5-FrozenTundra", "Frozen Tundra", 5, { { 117, 117 }, { 127, 0 } } },
	{ "Act5-AncientsWay", "Ancients' Way", 5, { { 118, 118 }, { 119, 0 } } },
	{ "Act5-Halls", "Nihlathak's Halls", 5, { { 121, 109 }, { 122, 0 }, { 123, 123 }, { 124, 0 } } },
	{ "Act5-WorldstoneKeep", "Worldstone Keep", 5, { { 128, 0 }, { 129, 129 }, { 130, 0 }, { 131, 0 }, { 132, 0 } } },
};

inline constexpr int AreaLevels[133][3] {
	{ 0, 0, 0 }, { 0, 0, 0 }, { 1, 36, 67 }, { 2, 36, 68 }, { 4, 37, 68 }, { 5, 38, 68 }, { 6, 38, 69 }, { 8, 39, 69 }, { 1, 36, 79 }, { 2, 36, 77 },
	{ 4, 37, 69 }, { 5, 38, 80 }, { 7, 39, 85 }, { 2, 37, 78 }, { 4, 38, 85 }, { 5, 39, 81 }, { 7, 40, 85 }, { 3, 36, 80 }, { 3, 37, 83 }, { 3, 37, 85 },
	{ 0, 0, 0 }, { 7, 38, 75 }, { 7, 39, 76 }, { 7, 40, 77 }, { 7, 41, 78 }, { 7, 42, 79 }, { 8, 40, 70 }, { 9, 40, 70 }, { 9, 40, 70 }, { 10, 41, 71 },
	{ 10, 41, 71 }, { 10, 41, 71 }, { 10, 41, 72 }, { 11, 42, 72 }, { 11, 42, 72 }, { 11, 42, 73 }, { 12, 43, 73 }, { 12, 43, 73 }, { 6, 39, 76 }, { 28, 64, 81 },
	{ 0, 0, 0 }, { 14, 43, 75 }, { 15, 44, 76 }, { 16, 45, 76 }, { 17, 46, 77 }, { 18, 46, 77 }, { 16, 48, 79 }, { 13, 43, 74 }, { 13, 43, 74 }, { 14, 44, 75 },
	{ 0, 0, 0 }, { 13, 47, 78 }, { 13, 47, 78 }, { 13, 47, 78 }, { 13, 48, 78 }, { 12, 44, 85 }, { 12, 44, 79 }, { 13, 45, 81 }, { 14, 47, 82 }, { 12, 44, 85 },
	{ 13, 45, 82 }, { 14, 47, 83 }, { 17, 45, 84 }, { 17, 45, 84 }, { 17, 46, 85 }, { 17, 46, 85 }, { 17, 49, 80 }, { 17, 49, 80 }, { 17, 49, 80 }, { 17, 49, 80 },
	{ 17, 49, 80 }, { 17, 49, 80 }, { 17, 49, 80 }, { 17, 49, 80 }, { 14, 48, 79 }, { 0, 0, 0 }, { 21, 49, 79 }, { 21, 50, 80 }, { 22, 50, 80 }, { 22, 52, 80 },
	{ 22, 52, 81 }, { 23, 52, 81 }, { 24, 53, 81 }, { 24, 54, 82 }, { 21, 50, 85 }, { 21, 50, 79 }, { 21, 51, 85 }, { 21, 51, 85 }, { 22, 51, 81 }, { 22, 51, 82 },
	{ 21, 51, 85 }, { 22, 51, 83 }, { 23, 52, 85 }, { 24, 53, 85 }, { 23, 53, 85 }, { 23, 53, 85 }, { 23, 53, 85 }, { 24, 54, 85 }, { 24, 54, 85 }, { 24, 54, 85 },
	{ 25, 55, 83 }, { 25, 55, 83 }, { 25, 55, 83 }, { 0, 0, 0 }, { 26, 56, 82 }, { 26, 56, 83 }, { 27, 57, 84 }, { 27, 57, 85 }, { 28, 58, 85 }, { 0, 0, 0 },
	{ 24, 58, 80 }, { 25, 59, 81 }, { 26, 60, 81 }, { 29, 61, 82 }, { 29, 61, 83 }, { 29, 61, 83 }, { 29, 61, 85 }, { 27, 60, 81 }, { 29, 62, 82 }, { 29, 62, 85 },
	{ 37, 68, 87 }, { 32, 63, 83 }, { 33, 63, 83 }, { 34, 64, 84 }, { 36, 64, 84 }, { 39, 60, 85 }, { 39, 61, 85 }, { 39, 62, 85 }, { 39, 65, 85 }, { 40, 65, 85 },
	{ 42, 66, 85 }, { 43, 66, 85 }, { 43, 66, 85 },
};

inline auto ZonesJson() -> std::string {
	std::string zones;
	for (const auto& zone : Zones) {
		std::string levels;
		for (const auto& level : zone.levels) {
			levels += (levels.empty() ? "" : ",") + std::string(R"({"level_id":)") + std::to_string(level.id);
			if (level.waypoint != 0) levels += R"(,"waypoint_level_id":)" + std::to_string(level.waypoint);
			levels += "}";
		}
		zones += (zones.empty() ? "" : ",") + std::string(R"({"id":")") + zone.id + R"(","levels":[)" + levels + "]}";
	}
	const auto limits = [](const char* name, int low, int high) {
		return "\"" + std::string(name) + R"(":{"defaults":{"bound_incl_min":)" + std::to_string(low) + R"(,"bound_incl_max":)" + std::to_string(high) + R"(,"boost_level":2}})";
	};
	const std::string all = "{" + limits("normal", 3, 45) + "," + limits("nightmare", 40, 71) + "," + limits("hell", 70, 96) + "}";
	return R"({"desecrated_zones":[{"start_time_utc":"2025-12-05 00:00:00","end_time_utc":"","seed":16665365343970128666,"zone_duration_minutes":30,"break_duration_minutes":0,"game_difficulties":{"expansion":)" + all + R"(,"rotw":)" + all + R"(},"zones":[)" + zones + "]}]}";
}

inline auto LevelsText() -> std::string {
	std::string text = "Name\tId\tMonLvlEx\tMonLvlEx(N)\tMonLvlEx(H)\tEnd\r\n";
	for (int id = 0; id < 133; ++id) {
		text += "x\t" + std::to_string(id);
		for (const int level : AreaLevels[id]) text += "\t" + (level > 0 ? std::to_string(level) : std::string());
		text += "\t0\r\n";
	}
	return text + "Expansion\t\t\t\t\t\r\n";
}

}
