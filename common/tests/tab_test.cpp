// Tests d2rl_ui/tab_art.hpp and border_art.hpp. With a path to the game's waypoints_tab.sprite and a folder, it also
// writes built tabs there to look at, and borders if their pictures are given too:
// tab_test.exe [waypoints_tab.sprite folder [waypoints_base.sprite [background.sprite]]]
#include <d2rl_ui/border_art.hpp>
#include <d2rl_ui/tab_art.hpp>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

namespace ui = d2rl_ui;

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

int main(int argc, char** argv) {
	CHECK((ui::SplitWidths(865, 5) == std::vector<int> { 173, 173, 173, 173, 173 }));
	CHECK((ui::SplitWidths(865, 2) == std::vector<int> { 433, 432 }));
	CHECK((ui::SplitWidths(865, 3) == std::vector<int> { 289, 288, 288 }));

	// A picture of the measured size with a column number in each pixel.
	ui::Bitmap picture(349, 82);
	for (int y = 0; y < picture.height; ++y) {
		for (int x = 0; x < picture.width; ++x) {
			uint8_t* p = picture.At(x, y);
			p[0] = static_cast<uint8_t>(x % 251);
			p[1] = static_cast<uint8_t>(y);
			p[2] = x >= 71 && x < 99 && y >= 49 && y < 66 ? 255 : 40; // the marker
			p[3] = 255;
		}
	}
	ui::TabArt art;
	CHECK(art.Buttons(200, 66).pixels.empty());
	CHECK(!art.Load(ui::Bitmap(10, 10)));
	CHECK(art.Load(picture));

	// At the size of the game, the border and the ends are those of the picture.
	const auto active = art.Active(174, 66);
	CHECK(active.width == 174 && active.height == 69);
	CHECK(std::memcmp(active.At(0, 0), picture.At(0, 0), 4) == 0);
	CHECK(std::memcmp(active.At(173, 68), picture.At(173, 68), 4) == 0);

	// The active tab never takes the marker.
	const auto wide = art.Active(865, 90);
	CHECK(wide.width == 865 && wide.height == 93);
	for (int x = 8; x < wide.width - 8; ++x) CHECK(wide.At(x, 70)[2] == 40);

	const auto buttons = art.Buttons(100, 44);
	CHECK(buttons.width == 400 && buttons.height == 47);
	CHECK(buttons.At(100 * ui::TabArt::Disabled + 50, 20)[0] == buttons.At(100 * ui::TabArt::Disabled + 50, 20)[2]);
	CHECK(buttons.At(100 * ui::TabArt::Hovered + 50, 20)[2] > buttons.At(50, 20)[2]);

	const auto sheet = ui::EncodeSprite(buttons, ui::TabArt::States);
	CHECK(sheet.size() == 40 + buttons.pixels.size() && sheet[6] == 100 && sheet[20] == 4);
	CHECK(ui::DecodeSprite(sheet).pixels.empty());
	CHECK(ui::DecodeSprite(sheet, true).width == 400);
	CHECK(ui::EncodeSprite(ui::Bitmap(10, 2), 3).empty());
	const auto half = ui::HalfSize(art.Buttons(101, 44), ui::TabArt::States);
	CHECK(half.width == 200 && half.height == 23);

	CHECK(art.Marker().width == ui::TabArt::MarkerWidth && art.Marker().At(0, 0)[3] == 0);
	CHECK(art.Buttons(8, 66).pixels.empty() && art.Buttons(2000, 66).pixels.empty());

	// Each side of a gold border is the same side of the line in the picture, and the inside is transparent.
	using Art = ui::BorderArt;
	using Style = ui::BorderStyle;
	ui::Bitmap base(Art::Width, Art::Height);
	const auto mark = [&](int x, int y, uint8_t value) { base.At(x, y)[0] = value, base.At(x, y)[3] = 255; };
	for (int x = 150; x < 1012; ++x) mark(x, 266, 1), mark(x, 1377, 2);
	for (int y = 268; y < 1376; ++y) mark(150, y, 3), mark(1011, y, 4);
	Art border;
	CHECK(border.Build(Style::Gold, 100, 100).pixels.empty() && !border.Load(Style::Gold, ui::Bitmap(10, 10)));
	CHECK(border.Load(Style::Gold, base));
	const auto gold = border.Build(Style::Gold, 300, 200);
	CHECK(gold.width == 300 && gold.height == 200);
	CHECK(gold.At(150, 0)[0] == 1 && gold.At(150, 199)[0] == 2 && gold.At(0, 100)[0] == 3 && gold.At(299, 100)[0] == 4);
	CHECK(gold.At(150, 100)[3] == 0 && gold.At(2, 100)[3] == 0);
	CHECK(border.Build(Style::Gold, 3, 100).pixels.empty() && border.Build(Style::Gold, 100, 5000).pixels.empty());
	CHECK(border.Build(Style::Inlay, 100, 100).pixels.empty()); // that is another picture

	// Stone takes the insets from the box and leaves the inside transparent. An inlay covers all of it.
	for (size_t i = 3; i < base.pixels.size(); i += 4) base.pixels[i] = 255;
	CHECK(border.Load(Style::Stone, base));
	const auto box    = ui::Box { 10, 20, 400, 300 };
	const auto inside = ui::Inside(Style::Stone, box);
	CHECK(inside.x == 89 && inside.y == 74 && inside.width == 242 && inside.height == 181);
	const auto stone = border.Build(Style::Stone, 400, 300);
	CHECK(stone.width == 400 && stone.At(79, 54)[3] == 0 && stone.At(320, 234)[3] == 0);
	CHECK(stone.At(78, 54)[3] == 255 && stone.At(79, 53)[3] == 255 && stone.At(321, 234)[3] == 255 && stone.At(79, 235)[3] == 255);
	CHECK(border.Build(Style::Stone, 160, 300).pixels.empty());
	CHECK(border.Load(Style::Inlay, base));
	const auto inlay = border.Build(Style::Inlay, 300, 200);
	CHECK(inlay.At(0, 0)[3] == 255 && inlay.At(150, 100)[3] == 255 && inlay.At(299, 199)[3] == 255);

	if (argc >= 3) {
		std::ifstream              in(argv[1], std::ios::binary);
		const std::vector<uint8_t> file(std::istreambuf_iterator<char>(in), {});
		ui::TabArt                 real;
		CHECK(real.Load(ui::DecodeSprite(file, true)));
		const auto write = [&](const std::string& name, const ui::Bitmap& bitmap, int frames) {
			const auto    bytes = ui::EncodeSprite(bitmap, frames);
			std::ofstream out(std::string(argv[2]) + "/" + name + ".sprite", std::ios::binary);
			out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		};
		write("buttons_173x66", real.Buttons(173, 66), ui::TabArt::States);
		write("active_433x66", real.Active(433, 66), 1);
		write("active_173x44", real.Active(173, 44), 1);
		write("active_289x90", real.Active(289, 90), 1);
		write("marker", real.Marker(), 1);
		const auto read = [](const char* path) {
			std::ifstream              file(path, std::ios::binary);
			const std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(file), {});
			return ui::DecodeSprite(bytes);
		};
		if (argc > 3) {
			CHECK(border.Load(Style::Gold, read(argv[3])));
			write("gold_865x300", border.Build(Style::Gold, 865, 300), 1);
			write("stone_823x500", border.Build(Style::Stone, 823, 500), 1);
		}
		if (argc > 4) {
			CHECK(border.Load(Style::Inlay, read(argv[4])));
			write("inlay_641x252", border.Build(Style::Inlay, 641, 252), 1);
		}
	}
	return failures == 0 ? 0 : 1;
}
