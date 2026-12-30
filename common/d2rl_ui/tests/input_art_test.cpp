#include <d2rl_ui/input_art.hpp>

#include <cstdio>

namespace art = d2rl_ui::input_art;
using d2rl_ui::Bitmap;

namespace {

int Failed = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("line %d: %s\n", __LINE__, #condition); \
			++Failed; \
		} \
	} while (false)

// Each row has its own red, and the ornament columns its own green, to see where a pixel came from.
auto Slot() -> Bitmap {
	Bitmap slot(400, art::Height + art::MarginY);
	for (int y = 0; y < slot.height; ++y) {
		for (int x = 0; x < slot.width; ++x) {
			uint8_t* pixel = slot.At(x, y);
			pixel[0] = static_cast<uint8_t>(y);
			pixel[1] = x < art::OrnamentWidth || x >= slot.width - art::OrnamentWidth ? 200 : 0;
			pixel[3] = 255;
		}
	}
	return slot;
}

}

int main() {
	const Bitmap slot = Slot();

	const Bitmap full = art::Slot(slot, 200, art::Height);
	CHECK(full.width == 200 + art::MarginX && full.height == slot.height);
	CHECK(full.At(0, 50)[1] == 200 && full.At(full.width - 1, 50)[1] == 200 && full.At(100, 50)[1] == 0);

	const Bitmap low = art::Slot(slot, 200, 64);
	CHECK(low.width == 200 + art::MarginX && low.height == 64 + art::MarginY);
	CHECK(low.At(100, 0)[0] == 0 && low.At(100, low.height - 1)[0] == slot.height - 1);
	// The middle of the ornament is in the middle of the lower box.
	CHECK(low.At(0, low.height / 2)[0] == art::OrnamentTop + art::OrnamentRows / 2);
	CHECK(low.At(low.width - 1, low.height / 2)[0] == art::OrnamentTop + art::OrnamentRows / 2);

	CHECK(art::Slot(slot, 500, art::Height).width == 0); // wider than the art
	CHECK(art::Slot(slot, 200, 120).width == 0);         // higher than the art
	CHECK(art::Slot(slot, 200, 20).width == 0);          // too low for the ornament
	CHECK(art::Slot(slot, 0, 64).width == 0);
	CHECK(art::Slot(Bitmap {}, 200, 64).width == 0);
	return Failed == 0 ? 0 : 1;
}
