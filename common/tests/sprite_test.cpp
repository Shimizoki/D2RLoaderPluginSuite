// Tests d2rl_ui/sprite.hpp.
#include <d2rl_ui/sprite.hpp>

#include <cstdio>

namespace ui = d2rl_ui;

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

int main() {
	// The sizes of modal_bg_xl.sprite and its lowend file.
	const ui::Bitmap large(1245, 515);
	const auto       file = ui::EncodeSprite(large);
	const auto       read = [&](size_t at) { return static_cast<uint32_t>(file[at] | (file[at + 1] << 8) | (file[at + 2] << 16) | (file[at + 3] << 24)); };
	CHECK(file.size() == 40 + 2564700);
	CHECK(file[0] == 'S' && file[1] == 'p' && file[2] == 'A' && file[3] == '1');
	CHECK(read(4) == (31u | (1245u << 16)));
	CHECK(read(8) == 1245 && read(12) == 515 && read(16) == 0 && read(20) == 1);
	CHECK(read(32) == 2564700 && read(36) == 4);

	const auto half = ui::HalfSize(large);
	CHECK(half.width == 622 && half.height == 257);

	ui::Bitmap mixed(2, 2);
	uint8_t*   solid = mixed.At(0, 0);
	solid[0]         = 200;
	solid[3]         = 255;
	const auto one   = ui::HalfSize(mixed);
	CHECK(one.At(0, 0)[0] == 200 && one.At(0, 0)[3] == 64);

	CHECK(ui::EncodeSprite({}).empty());
	return failures == 0 ? 0 : 1;
}
