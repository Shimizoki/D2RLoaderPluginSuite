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
	const auto defaults = poi::Defaults();
	CHECK(!defaults[0].custom && defaults[0].wander); // a new install changes nothing

	auto changed = defaults;
	changed[0]   = { true, -12, 34, false };
	CHECK(poi::Parse(poi::Format(changed)) == changed);
	CHECK(poi::Parse(poi::Format(defaults)) == defaults);

	CHECK(poi::Parse("") == defaults);
	CHECK(poi::Parse("[akara]\r\ncustom_position = true # yes\r\n  x=5\r\ny = -6")[0] == poi::Settings({ true, 5, -6, true }));
	CHECK(poi::Parse("[akara]\nx = 999\ny = -999")[0].x == poi::MaxOffset && poi::Parse("[akara]\ny = -999")[0].y == -poi::MaxOffset);
	CHECK(poi::Parse("[akara]\nx = 1.5\ny = abc\nwander = maybe\ncustom_position =") == defaults);
	CHECK(poi::Parse("x = 9\n[d2rl]\nx = 9\n[gheed]\nwander = false") == defaults);
	CHECK(poi::Parse("[akara]\nx = 7\n[other]\nx = 8")[0].x == 7);

	for (const auto& what : poi::Pois) CHECK(what.act >= 1 && what.act <= static_cast<int>(poi::Towns.size()));

	if (failures == 0) std::puts("All tests passed.");
	return failures == 0 ? 0 : 1;
}
