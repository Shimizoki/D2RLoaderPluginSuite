// Zone logic, settings, and terror zone packet decoding. No game or SDK dependencies, so tests can use it.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tz {

struct Level {
	int id;
	int waypoint; // waypoint_level_id in desecratedzones.json, 0 when the file has none
};

struct Zone {
	std::string        id; // the id in desecratedzones.json, including its odd spellings
	std::string        name;
	int                act = 0;
	std::vector<Level> levels;
};

using LevelSet = std::set<int>;

// The levels of terrorized monsters in one difficulty.
struct Bounds {
	int low   = 0;
	int high  = 0;
	int boost = 0; // above the character level
};

using AreaLevelMap = std::map<int, std::array<int, 3>>; // Normal, Nightmare, and Hell monster levels by level ID

// What the plugin knows from the files of the running game. See zone_data.hpp.
struct GameData {
	std::vector<Zone>                    zones;
	std::array<std::array<Bounds, 3>, 2> bounds {}; // Lord of Destruction and Reign of the Warlock, by difficulty
	int                                  minutes = 60; // from one zone change of the game to the next
	AreaLevelMap                         areaLevels;
};

inline std::atomic<const GameData*> CurrentData = nullptr;

inline auto Data() -> const GameData& {
	static const GameData empty;
	const auto*           data = CurrentData.load();
	return data != nullptr ? *data : empty;
}

// The old data stays in memory, because a different thread can still read it. This runs only once or twice.
inline void SetData(GameData data) { CurrentData = new GameData(std::move(data)); }

inline auto Zones() -> const std::vector<Zone>& { return Data().zones; }

inline auto IsZone(int zone) -> bool { return zone >= 0 && zone < static_cast<int>(Zones().size()); }

inline auto FindZone(std::string_view id) -> int {
	const auto& zones = Zones();
	for (size_t i = 0; i < zones.size(); ++i) {
		if (id == zones[i].id) return static_cast<int>(i);
	}
	return -1;
}

inline auto LevelsOf(int zone) -> LevelSet {
	LevelSet result;
	if (!IsZone(zone)) return result;
	for (const auto& level : Zones()[static_cast<size_t>(zone)].levels) result.insert(level.id);
	return result;
}

// The zone whose levels are exactly this set, or -1.
inline auto ZoneOf(const LevelSet& levels) -> int {
	for (size_t i = 0; i < Zones().size(); ++i) {
		if (LevelsOf(static_cast<int>(i)) == levels) return static_cast<int>(i);
	}
	return -1;
}

inline auto WaypointOf(int level) -> int {
	for (const auto& zone : Zones()) {
		for (const auto& entry : zone.levels) {
			if (entry.id == level) return entry.waypoint;
		}
	}
	return 0;
}

inline auto Minus(const LevelSet& left, const LevelSet& right) -> LevelSet {
	LevelSet result;
	for (const int level : left) {
		if (!right.contains(level)) result.insert(level);
	}
	return result;
}

// desecrate is a cheat, so the console needs the "cheat" prefix. Without it, D2RLoader accepts the line
// and does nothing. A negative argument selects the zone default. maxLevel 0 means the default cap.
inline auto HellMinLevel() -> int { return std::max(Data().bounds[0][2].low, Data().bounds[1][2].low); }

inline auto DesecrateCommand(int level, int maxLevel) -> std::string {
	char text[96] {};
	// The zone's own minimum level wins over a lower cap. It is high in Hell, so such a cap needs a lower minimum too.
	const int minLevel = maxLevel > 0 && maxLevel < HellMinLevel() ? 1 : -1;
	std::snprintf(text, sizeof(text), "cheat desecrate %d,-1,-1,-1,%d,%d,%d", level, minLevel, maxLevel > 0 ? maxLevel : -1, WaypointOf(level));
	return text;
}

struct Range {
	int low  = 0;
	int high = 0;
};

// The monster levels to expect in a terror zone. An area never goes below its own level, so one zone can have a range.
// maxLevel is the cap from DesecrateCommand, or 0. Empty if the levels are not known.
inline auto ExpectedLevel(int zone, int difficulty, int playerLevel, int maxLevel, bool warlock = false) -> Range {
	Range result;
	if (zone < 0 || difficulty < 0 || difficulty > 2 || playerLevel < 1) return result;
	const auto& bounds = Data().bounds[warlock ? 1 : 0][static_cast<size_t>(difficulty)];
	const int   high   = maxLevel > 0 ? maxLevel : bounds.high;
	const int   low    = std::min(high, maxLevel > 0 && maxLevel < HellMinLevel() ? 1 : bounds.low);
	for (const int level : LevelsOf(zone)) {
		const auto area = Data().areaLevels.find(level);
		if (area == Data().areaLevels.end()) return {};
		const int value = std::max(std::clamp(playerLevel + bounds.boost, low, high), area->second[static_cast<size_t>(difficulty)]);
		result.low      = result.low == 0 ? value : std::min(result.low, value);
		result.high     = std::max(result.high, value);
	}
	return result;
}

// Decodes SCMD_DESECRATE_UPDATE (0x70). D2RCore 1.4.2 checks this shape:
//   u8 opcode, u8 count, u16 part (from 1), u16 partCount, count * 8-byte entries.
// The place of the level ID in an entry is not documented. Build 95032 has it at offset 2. The decoder checks: it trusts
// an offset only after the values at that offset were exactly the levels of one zone.
class PacketDecoder {
public:
	static constexpr size_t HeaderSize = 6;
	static constexpr size_t EntrySize  = 8;

	// False if the game changed the format of the packet.
	static auto ValidShape(const uint8_t* bytes, size_t size) -> bool { return bytes != nullptr && size >= HeaderSize && size == HeaderSize + bytes[1] * EntrySize; }

	// Returns true when the packet completes a list.
	auto Add(const uint8_t* bytes, size_t size) -> bool {
		if (!ValidShape(bytes, size)) return false;
		const auto part  = Read16(bytes + 2);
		const auto parts = Read16(bytes + 4);
		if (part <= 1) entries_.clear();
		for (size_t i = 0; i < bytes[1]; ++i) {
			std::array<uint8_t, EntrySize> entry {};
			for (size_t b = 0; b < EntrySize; ++b) entry[b] = bytes[HeaderSize + i * EntrySize + b];
			entries_.push_back(entry);
		}
		if (part != parts) return false;
		if (offset_ < 0) Calibrate();
		return true;
	}

	// False when the list has entries but the decoder cannot read them yet.
	auto Levels(LevelSet& output) const -> bool {
		output.clear();
		if (entries_.empty()) return true;
		if (offset_ < 0) return false;
		output = At(offset_);
		return true;
	}

	void Reset() { entries_.clear(); } // keeps the offset, which does not change between games

	auto Offset() const -> int { return offset_; }

	auto Hex() const -> std::string {
		std::string text;
		char        part[4] {};
		for (const auto& entry : entries_) {
			for (const auto byte : entry) {
				std::snprintf(part, sizeof(part), "%02X", byte);
				text += part;
			}
			text += ' ';
		}
		return text;
	}

private:
	static auto Read16(const uint8_t* bytes) -> uint16_t { return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8)); }

	auto At(int offset) const -> LevelSet {
		LevelSet result;
		for (const auto& entry : entries_) result.insert(Read16(entry.data() + offset));
		return result;
	}

	void Calibrate() {
		for (const int offset : { 2, 0, 4, 6 }) {
			const auto levels = At(offset);
			if (levels.size() == entries_.size() && ZoneOf(levels) >= 0) {
				offset_ = offset;
				return;
			}
		}
	}

	std::vector<std::array<uint8_t, EntrySize>> entries_;
	int                                         offset_ = -1;
};

// The limits of the numeric settings. 0 is not in them, because it means the game default.
struct Scale {
	int min;
	int max;
};

constexpr Scale CapScale { 1, 99 };
constexpr Scale LengthScale { 1, 120 };

// Zones that the player turned off, as indexes into Zones(). At least one zone always stays on.
using ZoneSet = std::set<int>;

// Turns zones on or off. Returns false and changes nothing if no zone would stay on.
inline auto SetAllowed(ZoneSet& disabled, const ZoneSet& zones, bool allowed) -> bool {
	ZoneSet result = disabled;
	for (const int zone : zones) {
		if (allowed) result.erase(zone);
		else result.insert(zone);
	}
	if (result.size() >= Zones().size()) return false;
	disabled = result;
	return true;
}

inline auto ZonesInAct(int act) -> ZoneSet {
	ZoneSet result;
	for (size_t i = 0; i < Zones().size(); ++i) {
		if (Zones()[i].act == act) result.insert(static_cast<int>(i));
	}
	return result;
}

// Picks an allowed zone. The same period and salt give the same answer, so a new game does not change it. Every zone
// gets a score and the highest wins, so turning off another zone does not change it either.
// The result is `exclude` only when no other zone is allowed.
inline auto PickZone(const ZoneSet& disabled, int salt, uint64_t period, int exclude = -1) -> int {
	int      best      = -1;
	uint64_t bestScore = 0;
	for (int i = 0; i < static_cast<int>(Zones().size()); ++i) {
		if (disabled.contains(i) || i == exclude) continue;
		// splitmix64
		uint64_t score = (period * 256 + static_cast<uint64_t>(salt)) * 64 + static_cast<uint64_t>(i) + 0x9E3779B97F4A7C15ULL;
		score          = (score ^ (score >> 30)) * 0xBF58476D1CE4E5B9ULL;
		score          = (score ^ (score >> 27)) * 0x94D049BB133111EBULL;
		score ^= score >> 31;
		if (best < 0 || score > bestScore) {
			best      = i;
			bestScore = score;
		}
	}
	return best >= 0 ? best : exclude;
}

// The zone of one period of the plugin's own rotation, for a zone length in minutes. The current zone does not repeat.
inline auto RotationZone(const ZoneSet& disabled, int minutes, uint64_t period, int current) -> int {
	const int salt = 64 + minutes; // apart from the zone indexes that the hourly replacement uses
	const int zone = PickZone(disabled, salt, period);
	return zone == current ? PickZone(disabled, salt, period, current) : zone;
}

struct Settings {
	bool    enabled  = false;
	int     zone     = -1;
	int     maxLevel = 0; // 0 is the game's own cap
	ZoneSet disabled = {};
	int     minutes  = 0; // the zone length, or 0 for the game's own rotation
};

// What the main panel edits. It changes the settings only with Apply.
struct Choice {
	bool force   = false;
	int  zone    = -1;
	int  cap     = 0;
	int  minutes = 0;

	auto operator==(const Choice&) const -> bool = default;
};

// The game's own behavior. `native` is the zone that the game chose, or -1 if it is not known or not allowed.
inline auto DefaultChoice(const Choice& now, int native) -> Choice { return { false, native >= 0 ? native : now.zone, 0, 0 }; }

// Shows a new active zone, but keeps a zone that the player selected and did not apply yet.
inline void FollowZone(Choice& saved, Choice& edit, int zone) {
	if (edit.zone == saved.zone) edit.zone = zone;
	saved.zone = zone;
}

// The seconds until the current period of `minutes` ends. This is never 0.
inline auto SecondsLeft(int minutes, uint64_t now) -> uint64_t {
	const auto length = static_cast<uint64_t>(minutes) * 60;
	return length - now % length;
}

inline auto ParseSettings(std::string_view text) -> Settings {
	Settings settings;
	while (!text.empty()) {
		const auto end  = text.find('\n');
		auto       line = text.substr(0, end);
		text            = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);

		const auto trim = [](std::string_view value) {
			const auto first = value.find_first_not_of(" \t\r\"");
			if (first == std::string_view::npos) return std::string_view {};
			return value.substr(first, value.find_last_not_of(" \t\r\"") - first + 1);
		};
		line             = line.substr(0, line.find('#'));
		const auto equal = line.find('=');
		if (equal == std::string_view::npos) continue;
		const auto key   = trim(line.substr(0, equal));
		const auto value = trim(line.substr(equal + 1));
		if (key == "force_zone") settings.enabled = value == "true";
		if (key == "zone") settings.zone = FindZone(value);
		const auto number = [&](const Scale& scale) {
			int parsed = 0;
			(void)std::from_chars(value.data(), value.data() + value.size(), parsed);
			return parsed >= scale.min && parsed <= scale.max ? parsed : 0;
		};
		if (key == "max_level") settings.maxLevel = number(CapScale);
		if (key == "zone_minutes") settings.minutes = number(LengthScale);
		if (key == "disabled_zones") {
			ZoneSet zones;
			for (auto rest = value; !rest.empty();) {
				const auto comma = rest.find(',');
				if (const int zone = FindZone(trim(rest.substr(0, comma))); zone >= 0) zones.insert(zone);
				rest = comma == std::string_view::npos ? std::string_view {} : rest.substr(comma + 1);
			}
			settings.disabled.clear();
			(void)SetAllowed(settings.disabled, zones, false);
		}
	}
	if (settings.zone < 0) settings.enabled = false;
	return settings;
}

inline auto FormatSettings(const Settings& settings) -> std::string {
	std::string text = "# Terror Zone Tweaks. The in-game panel writes this file.\n\n"
	                   "# Keep the zone below terrorized instead of the game's own rotation.\nforce_zone = ";
	text += settings.enabled ? "true" : "false";
	text += "\n\n# A zone id from desecratedzones.json, for example \"Act4-ChaosSanctuary\".\nzone = \"";
	text += IsZone(settings.zone) ? Zones()[static_cast<size_t>(settings.zone)].id : "";
	text += "\"\n\n# Monster level cap of the zone that you choose in the panel: 1 to 99. 0 keeps the game's cap.\n"
	        "# A cap applies in every difficulty, so use 0 for the game's default.\nmax_level = ";
	text += std::to_string(settings.maxLevel);
	text += "\n\n# Zone ids that the rotation must not use, with commas between them. Another zone replaces them.\n"
	        "# At least one zone must stay on. Otherwise this line has no effect.\ndisabled_zones = \"";
	bool first = true;
	for (const int zone : settings.disabled) {
		if (!first) text += ", ";
		text += Zones()[static_cast<size_t>(zone)].id;
		first = false;
	}
	text += "\"\n\n# Minutes until the terror zone changes: 1 to 120. 0 keeps the game's own rotation.\nzone_minutes = ";
	text += std::to_string(settings.minutes);
	text += "\n";
	return text;
}

}
