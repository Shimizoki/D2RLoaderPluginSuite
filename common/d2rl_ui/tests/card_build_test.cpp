#include <d2rl_ui/button_build.hpp>
#include <d2rl_ui/card_build.hpp>

#include <cstdio>
#include <cstdlib>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("line %d: %s\n", __LINE__, #condition); \
			std::exit(1); \
		} \
	} while (false)

namespace {

using d2rl_ui::Bitmap;
namespace card = d2rl_ui::card;

auto Filled(int width, int height, uint8_t value) -> Bitmap {
	Bitmap picture(width, height);
	for (size_t i = 0; i < picture.pixels.size(); ++i) picture.pixels[i] = i % 4 == 3 ? 255 : value;
	return picture;
}

void Paint(Bitmap& picture, const card::Area& area, uint8_t value) {
	for (int y = area.y; y < area.y + area.height; ++y) {
		for (int x = area.x; x < area.x + area.width; ++x) {
			for (int c = 0; c < 3; ++c) picture.At(x, y)[c] = value;
		}
	}
}

// How bright the pixel is, near enough to `value` with the grime on it.
auto About(const Bitmap& picture, int x, int y, int value) -> bool { return std::abs(picture.At(x, y)[0] - value) <= value / 8 + 2; }

}

int main() {
	// The large button names a narrower frame than it has; the small one has a column between frames.
	CHECK(card::FrameWidth(1888, 470, 4) == 472 && card::FrameWidth(1466, 366, 4) == 366);
	// Frames with a column between them, as the game has.
	CHECK(card::FrameAt(11, 3, 3, 0) == 0 && card::FrameAt(11, 3, 3, 1) == 4 && card::FrameAt(11, 3, 3, 2) == 8);
	CHECK(card::Frame(Filled(11, 2, 1), 3, 3, 3).width == 0);

	// Stone of one brightness stays so at any size, apart from the grime.
	const Bitmap    plain = Filled(200, 100, 100);
	const card::Art stone { "t", "test", "", 8, { 20, 8, 160, 84 } };
	for (const auto& [width, height] : { std::pair { 50, 30 }, std::pair { 600, 250 } }) {
		const Bitmap built = card::Build(plain, stone, width, height);
		CHECK(built.width == width && built.height == height);
		CHECK(About(built, width / 2, height / 2, 100) && built.At(0, 0)[3] == 255 && built.At(width - 1, height - 1)[3] == 255);
	}
	// The same seed gives the same picture, and another seed another one.
	CHECK(card::Build(plain, stone, 300, 90).pixels == card::Build(plain, stone, 300, 90).pixels);
	CHECK(card::Build(plain, stone, 300, 90).pixels != card::Build(plain, stone, 300, 90, { .seed = 2 }).pixels);
	CHECK(card::Build(plain, stone, 0, 90).width == 0);
	CHECK(card::Build(Filled(100, 50, 1), stone, 50, 30).width == 0); // too small for the art

	// The black box is laid over the stone, and its width is free.
	Bitmap boxed = plain;
	Paint(boxed, { 10, 10, 50, 80 }, 10);
	card::Art well = stone;
	well.stone     = { 70, 8, 110, 84 };
	well.well      = { 10, 10, 50, 80 };
	const Bitmap square = card::Build(boxed, well, 300, 60);
	CHECK(card::WellBox(well, 60, 0).width == 48 && card::WellBox(well, 60, 100).width == 100 && card::WellBox(well, 60, -1).width == 0);
	CHECK(square.At(30, 30)[0] == 10 && About(square, 100, 30, 100));
	CHECK(card::Build(boxed, well, 300, 60, { .wellWidth = 100 }).At(100, 30)[0] == 10);
	CHECK(About(card::Build(boxed, well, 300, 60, { .wellWidth = -1 }), 30, 30, 100));

	// A box wider than the art's is new along its length: no mirrored or repeated middle.
	Bitmap grained = boxed;
	for (int y = 26; y < 74; ++y) {
		for (int x = 26; x < 44; ++x) grained.At(x, y)[0] = static_cast<uint8_t>(10 + (x * 37 + y * 91) % 23);
	}
	card::Art deep = well;
	deep.well      = { 10, 10, 50, 80 };
	const Bitmap wide = card::Build(grained, deep, 600, 60, { .wellWidth = 400 });
	const auto column = [&](int x) {
		std::vector<uint8_t> values;
		for (int y = 22; y < 38; ++y) values.push_back(wide.At(x, y)[0]);
		return values;
	};
	int same = 0;
	for (int a = 40; a < 380; ++a) {
		for (int b = a + 1; b < 390; ++b) same += column(a) == column(b);
	}
	CHECK(same < 40);

	// The gem stays in the middle of the height.
	Bitmap barred = plain;
	Paint(barred, { 0, 45, 12, 10 }, 250);
	card::Art bar = stone;
	bar.bar       = { 12, 10, 45, 10 };
	CHECK(card::Build(barred, bar, 300, 40).At(1, 20)[0] == 250);
	CHECK(card::Build(barred, bar, 300, 200).At(1, 100)[0] == 250);

	// The divider is what differs between the two arts, at the same share of the height.
	Bitmap lined = plain;
	Paint(lined, { 20, 29, 160, 3 }, 200);
	card::Art line = stone;
	line.line      = { 20, 26, 160, 9 };
	line.lineEnd   = 8;
	const Bitmap drawn = card::Build(plain, line, 300, 50, {}, &lined);
	CHECK(drawn.At(150, 15)[0] > 170 && About(drawn, 150, 25, 100));

	// The ledge keeps its distance from the top at every height, can be moved, and is left out of a row too low for it.
	Bitmap ledged = plain;
	Paint(ledged, { 0, 29, 200, 3 }, 200);
	card::Art titled = stone;
	titled.ledge     = { 0, 26, 1, 9 };
	for (const int height : { 80, 300 }) {
		const Bitmap built = card::Build(ledged, titled, 300, height);
		CHECK(built.At(150, 30)[0] > 170 && About(built, 150, 50, 100));
	}
	CHECK(card::Build(ledged, titled, 300, 300, { .title = 60 }).At(150, 60)[0] > 170);
	CHECK(About(card::Build(ledged, titled, 300, 300, { .title = -1 }), 150, 30, 100));
	CHECK(About(card::Build(ledged, titled, 300, 40), 150, 25, 100));

	// A button of another width keeps its ends and its rails, and what is between them does not repeat.
	Bitmap art = Filled(200, 40, 100);
	Paint(art, { 0, 4, 200, 3 }, 200);
	Paint(art, { 0, 0, 20, 40 }, 10);
	Paint(art, { 180, 0, 20, 40 }, 30);
	for (const int width : { 80, 500 }) {
		const Bitmap built = d2rl_ui::button::SliceWidth(art, 20, width);
		CHECK(built.width == width && built.height == 40);
		CHECK(built.At(5, 20)[0] == 10 && built.At(width - 5, 20)[0] == 30);
		CHECK(About(built, width / 2, 5, 200) && About(built, width / 2, 20, 100));
	}
	CHECK(d2rl_ui::button::SliceWidth(art, 20, 200).pixels == art.pixels);
	CHECK(d2rl_ui::button::SliceWidth(art, 20, 50).width == 0);

	// A cut icon keeps its edges and the middle of the rest.
	Bitmap icon = Filled(20, 20, 50);
	Paint(icon, { 0, 0, 3, 20 }, 1);
	Paint(icon, { 17, 0, 3, 20 }, 2);
	Paint(icon, { 9, 9, 2, 2 }, 250);
	const Bitmap small = d2rl_ui::CutAround(icon, 3, 12, 12);
	CHECK(small.width == 12 && small.At(0, 6)[0] == 1 && small.At(11, 6)[0] == 2 && small.At(5, 5)[0] == 250 && small.At(3, 3)[0] == 50);
	CHECK(d2rl_ui::CutAround(icon, 3, 30, 12).width == 0 && d2rl_ui::CutAround(icon, 3, 4, 12).width == 0);

	std::puts("ok");
}
