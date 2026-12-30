// Records the pixels that the builders of art make from made-up pictures, so that any change of a picture shows up. The
// other tests say what a picture must look like; this one says that it has not changed.
//
// If a change of a picture is wanted, run `art_snapshot_test print` and put its numbers in `Expected`. A changed picture
// of a frame or a tab also needs a new FrameArt::Version or TabArt::Version, as D2R takes a sprite path only once.
#include <d2rl_ui/button_build.hpp>
#include <d2rl_ui/card_build.hpp>
#include <d2rl_ui/frame.hpp>
#include <d2rl_ui/input_art.hpp>
#include <d2rl_ui/tab_art.hpp>

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace ui   = d2rl_ui;
namespace card = d2rl_ui::card;

namespace {

struct Snapshot {
	const char* name;
	uint64_t    hash;
};

// clang-format off
constexpr Snapshot Expected[] {
	{ "card loot", 0x9CC0739CCD2F62F1 },
	{ "card chronicle", 0x01348399DCC067E1 },
	{ "card divider", 0x1456FB6BD5394A14 },
	{ "card friends", 0x0947B7F8236B6C38 },
	{ "card slats", 0x53B72599247BB559 },
	{ "card waypoint", 0xE49516573D405572 },
	{ "card waypointicon", 0xDC0A2871CD35A3A1 },
	{ "card current", 0x7DB3A836B8D8CF52 },
	{ "card disabled", 0xE49516573D405572 },
	{ "card character", 0xF20E89ACC0A9DCD6 },
	{ "card codefield", 0xEEA8F6183BF43218 },
	{ "button", 0x744E2F05D447498B },
	{ "input slot", 0x36C1880B57B92A89 },
	{ "tab buttons", 0x6B54BAD973D2A38E },
	{ "tab active", 0x4D9DD265C4C151E5 },
	{ "tab marker", 0x78C50CF0939139EF },
	{ "frame layers titled", 0x16FED3B1E378F36E },
	{ "frame windows titled", 0xC3F194F5B2110FE7 },
	{ "frame slots titled", 0x1EAB8DA085F7E342 },
	{ "frame layers plain", 0xDDEF98CD3AE62614 },
	{ "frame windows plain", 0xEB3F22C9CA0E9B19 },
	{ "frame slots plain", 0x2DE784C11C479BEE },
	{ "frame layers options", 0xA391957119FF0C8A },
	{ "frame windows options", 0x6990AB5555C8069B },
	{ "frame slots options", 0xF1431660FE075505 },
	{ "frame layers options-plain", 0xCA559C90FBB6AD9C },
	{ "frame windows options-plain", 0x4E229AA2C7C67EBF },
	{ "frame slots options-plain", 0xD9051F12D340807F },
	{ "frame layers options-both", 0xC090D0CD3F04D7AC },
	{ "frame windows options-both", 0x97D782F4ACB1C0F2 },
	{ "frame slots options-both", 0x5F57E31A82950F93 },
	{ "frame layers options-plain-both", 0x2B96EF9329EFE887 },
	{ "frame windows options-plain-both", 0x760EA573A2969379 },
	{ "frame slots options-plain-both", 0xF539C820E6CDA041 },
	{ "frame layers titled-one", 0x16FED3B1E378F36E },
	{ "frame windows titled-one", 0x682E204BA99C68CE },
	{ "frame slots titled-one", 0x42E31C49AE42E6D1 },
	{ "frame layers titled-both", 0x16FED3B1E378F36E },
	{ "frame windows titled-both", 0x55C2C9B914B82DBC },
	{ "frame slots titled-both", 0x5000C439F427CFB3 },
	{ "frame layers plain-one", 0xDDEF98CD3AE62614 },
	{ "frame windows plain-one", 0x5E5208DA150D4A4A },
	{ "frame slots plain-one", 0x9A8D30E2DE5EFCD8 },
	{ "frame layers plain-both", 0xDDEF98CD3AE62614 },
	{ "frame windows plain-both", 0xCB5271DEF2B8D691 },
	{ "frame slots plain-both", 0xCE18700934B1978C },
};
// clang-format on

std::vector<std::pair<std::string, uint64_t>> Made;

// FNV-1a over the size and the pixels of every picture of one builder.
class Hash {
public:
	void Add(const ui::Bitmap& picture) {
		Number(static_cast<uint32_t>(picture.width));
		Number(static_cast<uint32_t>(picture.height));
		for (const uint8_t byte : picture.pixels) Byte(byte);
	}
	auto Value() const -> uint64_t { return value_; }

private:
	void Byte(uint8_t byte) { value_ = (value_ ^ byte) * 0x100000001B3ULL; }
	void Number(uint32_t number) {
		for (int i = 0; i < 4; ++i) Byte(static_cast<uint8_t>(number >> (8 * i)));
	}
	uint64_t value_ = 0xCBF29CE484222325ULL;
};

// Grain on a brightness, the same on every run.
class Noise {
public:
	auto operator()(int range) -> int {
		state_ = state_ * 1103515245u + 12345u;
		return static_cast<int>((state_ >> 16) % static_cast<uint32_t>(range));
	}

private:
	uint32_t state_ = 1;
};

// Stone with a slope of light and marks on it, for the rows, buttons and inputs.
auto Stone(int width, int height) -> ui::Bitmap {
	ui::Bitmap picture(width, height);
	Noise      noise;
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			const bool mark  = x % 97 < 5 && y % 31 < 4; // for the dents
			const int  value = mark ? 190 : 60 + y / 4 + x % 13 + noise(30);
			uint8_t*   pixel = picture.At(x, y);
			for (int c = 0; c < 3; ++c) pixel[c] = static_cast<uint8_t>(std::min(value + c * 7 + noise(5), 255));
			pixel[3] = 255;
		}
	}
	return picture;
}

// A dark inside in a lighter, grainy frame with gouges, so that there are chips to scatter.
auto Framed(const ui::FrameStyle& style) -> ui::Bitmap {
	ui::Bitmap art(style.width, style.height);
	Noise      noise;
	for (int y = 0; y < art.height; ++y) {
		for (int x = 0; x < art.width; ++x) {
			const bool inside = x > style.inside.left && x < style.inside.right && y > style.inside.top && y < style.inside.bottom;
			const bool gouge  = !inside && (x % 83 < 9 && y % 47 < 6);
			const int  value  = (inside ? 10 : gouge ? 130 : 60) + noise(inside ? 5 : 30);
			uint8_t*   pixel  = art.At(x, y);
			pixel[0] = pixel[1] = pixel[2] = static_cast<uint8_t>(value);
			pixel[3]                       = 255;
		}
	}
	return art;
}

void Cards() {
	const ui::Bitmap frame = Stone(1600, 320);
	ui::Bitmap       lined = frame;
	for (int y = 66; y < 72; ++y) {
		for (int x = 170; x < 1052; ++x) lined.At(x, y)[0] = static_cast<uint8_t>(200 + x % 7);
	}
	const auto add = [&](const card::Art& art) {
		Hash hash;
		for (const uint32_t seed : { 1u, 9u }) {
			for (const auto& [width, height] : { std::pair { 120, 40 }, std::pair { 640, 90 }, std::pair { 1250, 200 } }) {
				hash.Add(card::Build(frame, art, width, height, { .seed = seed }, art.lineFile != nullptr ? &lined : nullptr));
			}
		}
		hash.Add(card::Build(frame, art, 700, 260, { .wellWidth = 300, .title = 90 }, art.lineFile != nullptr ? &lined : nullptr));
		Made.push_back({ std::string("card ") + art.key, hash.Value() });
	};
	for (const card::Art* art : card::arts::All) add(*art);
	add(ui::input_art::CodeField);
}

void Buttons() {
	const ui::Bitmap art = Stone(200, 40);
	Hash             hash;
	// The middle of the art is longer and shorter than one piece.
	for (const int width : { 56, 90, 200, 201, 500, 900 }) {
		hash.Add(ui::button::SliceWidth(art, 20, width));
		hash.Add(ui::button::SliceWidth(art, 20, width, 5));
	}
	hash.Add(ui::button::SliceWidth(Stone(70, 40), 20, 300)); // one piece is all of the middle
	Made.push_back({ "button", hash.Value() });
}

void Inputs() {
	const ui::Bitmap art = Stone(400, ui::input_art::Height + ui::input_art::MarginY);
	Hash             hash;
	for (const auto& [width, height] : { std::pair { 200, ui::input_art::Height }, std::pair { 200, 64 }, std::pair { 390, 80 } }) hash.Add(ui::input_art::Slot(art, width, height));
	Made.push_back({ "input slot", hash.Value() });
}

void Tabs() {
	ui::TabArt art;
	if (!art.Load(Stone(349, 82))) return;
	Hash buttons, active, marker;
	for (const auto& [width, height] : { std::pair { 16, 16 }, std::pair { 100, 44 }, std::pair { 173, 66 }, std::pair { 433, 90 } }) {
		buttons.Add(art.Buttons(width, height));
		active.Add(art.Active(width, height));
	}
	marker.Add(art.Marker());
	Made.push_back({ "tab buttons", buttons.Value() });
	Made.push_back({ "tab active", active.Value() });
	Made.push_back({ "tab marker", marker.Value() });
}

void Frames() {
	namespace frames = ui::frames;
	for (const ui::FrameStyle* style : { &frames::ModalXl, &frames::ModalNoTitle, &frames::Options, &frames::OptionsNoTitle, &frames::OptionsTwoSlots,
	         &frames::OptionsNoTitleTwoSlots, &frames::ModalXlOneSlot, &frames::ModalXlTwoSlots, &frames::ModalNoTitleOneSlot, &frames::ModalNoTitleTwoSlots }) {
		ui::FrameArt art { *style };
		if (!art.Load(Framed(*style))) return;
		Hash layers, windows, slotted;
		layers.Add(art.Stone());
		layers.Add(art.Border());
		windows.Add(art.Build(art.MinWidth(), art.MinHeight(), 1));
		windows.Add(art.Build(700, 450, 7));
		windows.Add(art.Build(1400, 800, 8));
		if (style->mount.half > 0) {
			// Apart, side by side, with a divider, and next to the corner slot.
			const int apart[] { 250, 250 + 2 * style->mount.half, art.LastSlot(800) };
			const int beside[] { 250, 250 + style->mount.beside };
			const int divided[] { 250, 250 + style->mount.thin };
			slotted.Add(art.Build(800, 320, 1, apart));
			slotted.Add(art.Build(800, 320, 2, beside));
			slotted.Add(art.Build(800, 320, 3, divided));
		}
		Made.push_back({ std::string("frame layers ") + style->name, layers.Value() });
		Made.push_back({ std::string("frame windows ") + style->name, windows.Value() });
		Made.push_back({ std::string("frame slots ") + style->name, slotted.Value() });
	}
}

}

int main(int argc, char** argv) {
	Cards();
	Buttons();
	Inputs();
	Tabs();
	Frames();

	if (argc == 2 && std::strcmp(argv[1], "print") == 0) {
		for (const auto& [name, hash] : Made) std::printf("\t{ \"%s\", 0x%016llX },\n", name.c_str(), static_cast<unsigned long long>(hash));
		return 0;
	}

	int failures = 0;
	if (Made.size() != std::size(Expected)) {
		std::printf("FAILED: %zu pictures were made, %zu are recorded\n", Made.size(), std::size(Expected));
		++failures;
	}
	for (size_t i = 0; i < Made.size() && i < std::size(Expected); ++i) {
		if (Made[i].first == Expected[i].name && Made[i].second == Expected[i].hash) continue;
		std::printf("FAILED: \"%s\" is not as recorded\n", Made[i].first.c_str());
		++failures;
	}
	return failures == 0 ? 0 : 1;
}
