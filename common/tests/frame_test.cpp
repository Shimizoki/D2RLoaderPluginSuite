// Tests d2rl_ui/frame.hpp with a made-up picture, so that the test needs no game.
//
//   frame_test                        the tests
//   frame_test <art.sprite> <folder> [plain|one|both|plain-one|plain-both|options|options-plain|options-both|options-plain-both]  writes the layers and some windows of a real picture there, to look at
#include <d2rl_ui/frame.hpp>

#include <chrono>
#include <cstdio>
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

// A dark inside in a lighter, grainy frame.
static auto MadeUp(const ui::FrameStyle& style) -> ui::Bitmap {
	ui::Bitmap art(style.width, style.height);
	uint32_t   noise = 1;
	for (int y = 0; y < art.height; ++y) {
		for (int x = 0; x < art.width; ++x) {
			noise               = noise * 1103515245u + 12345u;
			const bool inside   = x > style.inside.left && x < style.inside.right && y > style.inside.top && y < style.inside.bottom;
			const int  value    = (inside ? 10 : 60) + static_cast<int>((noise >> 16) % (inside ? 5 : 30));
			uint8_t*   pixel    = art.At(x, y);
			pixel[0] = pixel[1] = pixel[2] = static_cast<uint8_t>(value);
			pixel[3]            = 255;
		}
	}
	return art;
}

static void Save(const std::string& path, const ui::Bitmap& bitmap) {
	const auto    file = ui::EncodeSprite(bitmap);
	std::ofstream out(path, std::ios::binary);
	out.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
}

static auto Show(const ui::FrameStyle& style, const char* source, const std::string& folder) -> int {
	std::ifstream              in(source, std::ios::binary);
	const std::vector<uint8_t> bytes { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
	const auto                 now = std::chrono::steady_clock::now;
	const auto                 ms  = [&](auto from) { return std::chrono::duration<double, std::milli>(now() - from).count(); };

	ui::FrameArt art { style };
	auto         start = now();
	if (!art.Load(ui::DecodeSprite(bytes))) {
		std::printf("could not load %s\n", source);
		return 1;
	}
	std::printf("load %.0f ms\n", ms(start));
	Save(folder + "/stone.sprite", art.Stone());
	Save(folder + "/border.sprite", art.Border());
	const int sizes[][2] { { 1245, 515 }, { 520, 320 }, { 560, 760 }, { 1400, 400 }, { art.MinWidth(), art.MinHeight() } };
	for (const auto& size : sizes) {
		start              = now();
		const auto picture = art.Build(size[0], size[1], 1);
		std::printf("%d x %d: %.0f ms\n", size[0], size[1], ms(start));
		Save(folder + "/" + std::to_string(size[0]) + "x" + std::to_string(size[1]) + ".sprite", picture);
	}
	if (style.mount.half > 0) {
		const int b = style.mount.beside, t = style.mount.thin, last = art.LastSlot(800);
		const int slots[] { art.FirstSlot(), 400, last };
		Save(folder + "/slots.sprite", art.Build(800, 320, 1, slots));
		const int beside[] { 250, 250 + b, 250 + 2 * b, last };
		Save(folder + "/beside.sprite", art.Build(800, 320, 1, beside));
		const int thin[] { 250, 250 + t, 250 + 2 * t, !style.slots.empty() ? 800 - style.mount.x - t : last };
		Save(folder + "/thin.sprite", art.Build(800, 320, 1, thin));
		const int between[] { 250, 340, !style.slots.empty() ? 800 - style.mount.x - 90 : last };
		Save(folder + "/between.sprite", art.Build(800, 320, 1, between));
	}
	return 0;
}

static void Check(const ui::FrameStyle& style) {
	ui::FrameArt art { style };
	CHECK(!art.Loaded() && art.Build(800, 600, 1).pixels.empty());
	CHECK(!art.Load(ui::Bitmap(100, 100)));
	CHECK(!art.Load(ui::Bitmap(style.width, style.height))); // the right size but no frame

	const auto picture = MadeUp(style);
	CHECK(art.Load(picture));

	const auto window = art.Build(700, 450, 7);
	CHECK(window.width == 700 && window.height == 450);
	CHECK(window.pixels == art.Build(700, 450, 7).pixels);
	CHECK(window.pixels != art.Build(700, 450, 8).pixels);
	// The corners are the picture's own, and the window is opaque.
	CHECK(window.At(0, 0)[0] == picture.At(0, 0)[0] && window.At(699, 449)[0] == picture.At(style.width - 1, style.height - 1)[0]);
	CHECK(window.At(350, 225)[3] == 255);

	CHECK(art.Build(art.MinWidth(), art.MinHeight(), 1).width == art.MinWidth());
	CHECK(art.Build(2000, 1200, 1).height == 1200);
	CHECK(art.Build(art.MinWidth() - 1, 400, 1).pixels.empty());
	CHECK(art.Build(400, art.MinHeight() - 1, 1).pixels.empty());
	CHECK(art.Build(ui::FrameArt::MaxSide + 1, 400, 1).pixels.empty());

	// A slot changes only the top rows around it, and has to fit.
	const int slot[] { 300 };
	if (style.mount.half == 0) {
		CHECK(art.Build(700, 450, 7, slot).pixels.empty());
		return;
	}
	const auto slotted = art.Build(700, 450, 7, slot);
	CHECK(slotted.width == 700 && slotted.pixels != window.pixels);
	const auto elsewhere = [&](const ui::Bitmap& with, int from, int to) {
		for (int y = 0; y < window.height; ++y) {
			for (int x = 0; x < window.width; ++x) {
				const bool near = y < style.mount.rows && x >= from && x < to;
				if (!near && with.At(x, y)[0] != window.At(x, y)[0]) return true;
			}
		}
		return false;
	};
	const int side = style.cup.inner > 0 ? style.cup.half + style.cup.fillet + 6 : style.mount.half; // how far a slot reaches
	CHECK(!elsewhere(slotted, 300 - side, 300 + side));
	const int low[] { art.FirstSlot() - 1 }, high[] { art.LastSlot(700) + 1 }, close[] { 300, 299 + style.mount.beside };
	CHECK(art.Build(700, 450, 7, low).pixels.empty());
	CHECK(art.Build(700, 450, 7, high).pixels.empty());
	CHECK(art.Build(700, 450, 7, close).pixels.empty());
	// Side by side, with a divider and apart are three different windows, each changing only its own part of the top.
	std::vector<uint8_t> before;
	for (const int pitch : { style.mount.beside, style.mount.thin, 2 * style.mount.half }) {
		const int  pair[] { 300, 300 + pitch };
		const auto both = art.Build(700, 450, 7, pair);
		CHECK(!both.pixels.empty() && both.pixels != before);
		CHECK(!elsewhere(both, 300 - side, 300 + pitch + side));
		before = both.pixels;
	}
	// Next to the corner button the opening reaches to its middle.
	const int beside[] { art.LastSlot(700) };
	const auto joined = art.Build(700, 450, 7, beside);
	CHECK(!joined.pixels.empty() && !elsewhere(joined, beside[0] - side, 700));
}

int main(int argc, char** argv) {
	if (argc == 3 || argc == 4) {
		const std::string kind = argc == 4 ? argv[3] : "";
		return Show(kind == "plain" ? ui::frames::ModalNoTitle : kind == "options" ? ui::frames::Options : kind == "options-plain" ? ui::frames::OptionsNoTitle
		            : kind == "one" ? ui::frames::ModalXlOneSlot : kind == "both" ? ui::frames::ModalXlTwoSlots : kind == "plain-one" ? ui::frames::ModalNoTitleOneSlot
		            : kind == "plain-both" ? ui::frames::ModalNoTitleTwoSlots : kind == "options-both" ? ui::frames::OptionsTwoSlots : kind == "options-plain-both" ? ui::frames::OptionsNoTitleTwoSlots : ui::frames::ModalXl, argv[1], argv[2]);
	}

	Check(ui::frames::ModalXl);
	Check(ui::frames::ModalNoTitle);
	Check(ui::frames::Options);
	Check(ui::frames::OptionsNoTitle);
	Check(ui::frames::OptionsTwoSlots);
	Check(ui::frames::OptionsNoTitleTwoSlots);
	Check(ui::frames::ModalXlOneSlot);
	Check(ui::frames::ModalXlTwoSlots);
	Check(ui::frames::ModalNoTitleOneSlot);
	Check(ui::frames::ModalNoTitleTwoSlots);

	ui::FrameArt art;
	CHECK(art.Load(MadeUp(ui::frames::ModalXl)));
	const auto window = art.Build(700, 450, 7);

	// A sprite reads back as it was written, and anything else is refused.
	auto file = ui::EncodeSprite(window);
	CHECK(ui::DecodeSprite(file).pixels == window.pixels && ui::DecodeSprite(file).width == 700);
	file.pop_back();
	CHECK(ui::DecodeSprite(file).pixels.empty());
	CHECK(ui::DecodeSprite({}).pixels.empty());
	return failures == 0 ? 0 : 1;
}
