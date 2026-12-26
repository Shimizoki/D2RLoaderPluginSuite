#include "game_data.hpp"

#include "app.hpp"
#include "zone_data.hpp"

#include <ctime>
#include <string>
#include <utility>

namespace game_data {

namespace {

tz::GameData Next; // what the check has read

auto UtcNow() -> std::string {
	const auto now = std::time(nullptr);
	std::tm    utc {};
	char       text[32] {};
	if (gmtime_s(&utc, &now) == 0) (void)std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &utc);
	return text;
}

}

void AddFiles() {
	app::Check.File("data/hd/global/excel/desecratedzones.json", [](const std::string& text) {
		auto parsed = tz::ParseZones(text, UtcNow());
		Next        = std::move(parsed.data);
		return parsed.problem;
	});
	// The levels are only for the column "Expected level".
	app::Check.OptionalFile("data/global/excel/levels.txt", [](const std::string& text) {
		auto parsed     = tz::ParseAreaLevels(text);
		Next.areaLevels = std::move(parsed.levels);
		return parsed.problem;
	}, "The expected levels are not shown.");
}

void Use() {
	auto data = std::exchange(Next, {});
	tz::SetData(app::Check.Ok() ? std::move(data) : tz::GameData {});
}

}
