// Tests the settings and their file.
#include "../src/poi.hpp"

#include <cstdio>

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

int main() {
	// The names that are not simply the English name of the game.
	for (const auto& what : poi::Pois) {
		const auto key = poi::NameKey(what);
		CHECK(key.starts_with("d2r:") == (what.kind == poi::Kind::Npc));
		if (std::string_view(what.name) == "Cain") CHECK(key == "d2r:DeckardCain");
		if (std::string_view(what.name) == "Anya") CHECK(key == "d2r:Drehya");
	}

	const auto defaults = poi::Defaults();
	for (const auto& settings : defaults) CHECK(!settings.custom && settings.wander); // a new install changes nothing

	auto changed = defaults;
	changed[0]   = { true, -12, 34, false };
	changed[5]   = { true, 7, -8, true };
	CHECK(poi::Parse(poi::Format(changed)) == changed);
	CHECK(poi::Parse(poi::Format(defaults)) == defaults);

	CHECK(poi::Parse("") == defaults);
	CHECK(poi::Parse("[akara]\r\ncustom_position = true # yes\r\n  x=5\r\ny = -6")[0] == poi::Settings({ true, 5, -6, true }));
	CHECK(poi::Parse("[akara]\nx = 999\ny = -999")[0].x == poi::Towns[0].x.max && poi::Parse("[akara]\ny = -999")[0].y == poi::Towns[0].y.min);
	CHECK(poi::Parse("[spawn_act2]\ny = 130") != defaults && poi::Parse("[spawn_act2]\ny = 130") != poi::Parse("[spawn_act2]\ny = 70")); // Act II is larger than Act I
	CHECK(poi::Parse("[akara]\nx = 1.5\ny = abc\nwander = maybe\ncustom_position =") == defaults);
	CHECK(poi::Parse("x = 9\n[d2rl]\nx = 9\n[nobody]\nwander = false") == defaults);
	CHECK(poi::Parse("[akara]\nx = 7\n[other]\nx = 8")[0].x == 7);

	for (const auto& what : poi::Pois) {
		CHECK(what.act >= 1 && what.act <= static_cast<int>(poi::Towns.size()));
		int same = 0;
		for (const auto& other : poi::Pois) same += std::string(what.key) == other.key || (what.act == other.act && what.kind == other.kind && what.monster == other.monster);
		const auto& town = poi::TownOf(what);
		CHECK(town.x.Has(what.defaults.x) && town.y.Has(what.defaults.y));
		for (const auto& home : what.homes) CHECK(town.x.Has(home.x) && town.y.Has(home.y));
		if (what.kind != poi::Kind::Npc && what.act != 2) CHECK(what.homes == poi::Always(what.homes[0].x, what.homes[0].y)); // arrival.cpp needs this
		CHECK(same == 1); // a key is a section of the file, so two must not share one
	}

	if (failures == 0) std::puts("All tests passed.");
	return failures == 0 ? 0 : 1;
}
