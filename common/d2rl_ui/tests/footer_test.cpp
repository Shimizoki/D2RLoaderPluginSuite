#include <d2rl_ui/shell_model.hpp>

#include <cstdio>

namespace shell = d2rl_ui::shell;
using d2rl_ui::Box;

namespace {

int Failed = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("line %d: %s\n", __LINE__, #condition); \
			++Failed; \
		} \
	} while (false)

}

int main() {
	// The body ends 24 above the buttons, which end where the body ended before.
	constexpr auto Spec    = shell::Dialog(1'805, 747);
	constexpr auto Without = shell::PlacesOf(Spec, false);
	constexpr auto With    = shell::PlacesOf(Spec, false, std::nullopt, 118);
	static_assert(With.body.height == Without.body.height - 142);
	static_assert(With.footer.y == Without.body.y + Without.body.height - 118 && With.footer.height == 118);
	static_assert(Without.footer.height == 0);

	// Three buttons of the Options menu: 28 apart, one unit from where TZ Tweaks had them by hand.
	const auto options = shell::FooterPlaces(With.footer, 3, 472, 0);
	CHECK(options.size() == 3 && options[0].x == -737 && options[1].x == -237 && options[2].x == 263);
	CHECK(options[0].width == 472 && options[0].y == With.footer.y);

	const Box room { 0, 1'000, 822, 93 };
	// Two fit at the width of the art.
	auto places = shell::FooterPlaces(room, 2, 366, 200);
	CHECK(places[0].width == 366 && places[0].x == 31 && places[1].x == 425);
	// Three fit when they are as narrow as the words.
	places = shell::FooterPlaces(room, 3, 366, 250);
	CHECK(places[0].width == 250 && places[2].x + 250 <= 822 && places[0].y == 1'000 && places[2].y == 1'000);
	// Long words make all of them wider.
	places = shell::FooterPlaces(room, 2, 366, 390);
	CHECK(places[0].width == 390 && places[1].width == 390 && places[0].y == places[1].y);
	// Too long for one row: the first buttons in the upper row, the last row in the room, each centered.
	places = shell::FooterPlaces(room, 3, 366, 390);
	CHECK(places[0].y == 879 && places[1].y == 879 && places[2].y == 1'000);
	CHECK(places[2].x == 216);
	CHECK(shell::FooterPlaces(room, 1, 366, 0)[0].x == 228 && shell::FooterPlaces(room, 0, 366, 0).empty());

	if (Failed == 0) std::printf("footer: ok\n");
	return Failed == 0 ? 0 : 1;
}
