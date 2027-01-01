#include "../src/odds.hpp"
#include "../src/settings.hpp"
#include "../src/tooltip.hpp"

#include <cstdio>

namespace {

int Failures = 0;

#define CHECK(x) \
	do { \
		if (!(x)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #x); \
			++Failures; \
		} \
	} while (false)

}

int main() {
	const odds::Chances vanilla;
	CHECK(odds::Pick(vanilla, 0) == odds::Unique);
	CHECK(odds::Pick(vanilla, 4) == odds::Unique);
	CHECK(odds::Pick(vanilla, 5) == odds::Set);
	CHECK(odds::Pick(vanilla, 15) == odds::Rare);
	CHECK(odds::Pick(vanilla, 1014) == odds::Rare);
	CHECK(odds::Pick(vanilla, 1015) == odds::Magic);
	CHECK(odds::Pick({ 10000, 10000, 10000 }, 9999) == odds::Unique);

	CHECK(odds::WithMagicFind(vanilla, 0, {}) == vanilla);
	CHECK(odds::Effective(250, 250) == 125);
	CHECK(odds::Effective(300, 0) == 300);
	CHECK(odds::WithMagicFind(vanilla, 600, {}).rare == 4000); // 600 counts as 300
	CHECK(odds::WithMagicFind({ 0, 0, 9000 }, 1000, {}).rare == odds::Certain);

	CHECK(odds::ChanceAt(0) == 0);
	CHECK(odds::ChanceAt(odds::ChanceStops - 1) == odds::Certain);
	for (const int chance : { 0, 5, 10, 100, 125, 1000, 1100, 10000 }) CHECK(odds::ChanceAt(odds::StopOf(chance)) == chance);

	CHECK(odds::ItemLevel(50, -5, 4, 0) == 45);
	CHECK(odds::ItemLevel(50, -5, 4, 9) == 54);
	CHECK(odds::ItemLevel(50, 4, -5, 0) == 45); // either order
	CHECK(odds::ItemLevel(2, -20, -20, 7) == 1);
	CHECK(odds::ItemLevel(95, 30, 30, 0) == 99);

	CHECK(odds::LevelPercent(1, 50, 200) == 50);
	CHECK(odds::LevelPercent(99, 50, 200) == 200);
	CHECK(odds::LevelPercent(50, 100, 100) == 100);
	CHECK(odds::Price(1000, 50, 200) == 1000);
	CHECK(odds::Price(1000, 0, 100) == 1); // the game cannot sell for nothing
	CHECK(odds::Price(0, 50, 100) == 0);

	// Pool of two items: one from level 1, one from level 40.
	std::vector<int32_t> pool { 7, 8 };
	uint32_t             limits[100] {};
	for (int l = 1; l < 100; ++l) limits[l] = l < 40 ? 1 : 2;
	odds::AddToPool(pool, limits, { { 100, 60 }, { 101, 10 } });
	CHECK((pool == std::vector<int32_t> { 7, 101, 8, 100 }));
	CHECK(limits[1] == 1 && limits[10] == 2 && limits[39] == 2 && limits[40] == 3 && limits[60] == 4 && limits[99] == 4);
	CHECK(limits[0] == 0);

	settings::Values values;
	CHECK(values.KeepsQuality() && values.KeepsItemLevel() && values.KeepsPrice() && values.KeepsPool());
	values.chances   = { 50, 100, 2000 };
	values.magicFind = true;
	values.minOffset = -3;
	values.lastPrice = 250;
	values.socketChance = 25;
	values.groups[2]    = true;
	values.codes        = { "wnd", "cm1" };
	CHECK(settings::Parse(settings::Format(values)) == values);
	CHECK(settings::Parse(settings::Format({})) == settings::Values {});
	CHECK(settings::Parse("[rarity]\nrare = 999999\n").chances.rare == odds::Certain);
	CHECK(settings::Parse("[pool]\ncodes = [\"toolong\", \"abc\"]\n").codes.size() == 1);

	CHECK(settings::IsVersionless("jew") && !settings::IsVersionless("rin") && !settings::IsVersionless("tbk"));
	CHECK(settings::IsJewelry("amu") && settings::IsJewelry("cm3") && !settings::IsJewelry("cap"));
	CHECK(settings::Parse("[pool]\njewels = true\ncharms = true\n").groups[12]);

	const std::string red = "\xC3\xBF" "c1";
	CHECK(tooltip::ReplaceLine("Unidentified\n" + red + "CHAT\nOld Book", "CHAT", "(Warlock Only)") == "Unidentified\n" + red + "(Warlock Only)\nOld Book");
	// A gambled grimoire, as the game gives it.
	CHECK(tooltip::ReplaceLine("\xEE\x81\xBE" "1Unidentified\n\xEE\x81\xBE" "1CHAT\n\xEE\x81\xBE" "0Compendium (1)", "CHAT", "(Warlock Only)")
	      == "\xEE\x81\xBE" "1Unidentified\n\xEE\x81\xBE" "1(Warlock Only)\n\xEE\x81\xBE" "0Compendium (1)");
	CHECK(!tooltip::ReplaceLine("CHATTERING TEETH\nCHAT GEM", "CHAT", "x"));
	CHECK(!tooltip::ReplaceLine("Old Book", "", "x"));

	// 48% normal, 47% exceptional, 5% elite.
	const auto percent = [](const odds::TierOdds& o, int n, int e, int l) {
		const auto near = [](double share, int value) { return share * 100 > value - 1 && share * 100 < value + 1; };
		return near(o.normal, n) && near(o.exceptional, e) && near(o.elite, l);
	};
	CHECK(percent(odds::WeighTiers(4681, 991, 10, 10), 48, 47, 5));
	CHECK(percent(odds::WeighTiers(4681, 991, 10, 20), 45, 45, 10));
	CHECK(percent(odds::WeighTiers(4681, 991, 20, 10), 33, 64, 3));
	CHECK(percent(odds::WeighTiers(4681, 991, 0, 10), 90, 0, 10));
	CHECK(percent(odds::WeighTiers(-5, 991, 20, 20), 100, 0, 0));
	CHECK(percent(odds::WeighTiers(20000, 991, 0, 10), 100, 0, 0)); // nothing left: normal
	CHECK(odds::PickTier({ 0.5, 0.3, 0.2 }, 0.1) == odds::Tier::Elite);
	CHECK(odds::PickTier({ 0.5, 0.3, 0.2 }, 0.4) == odds::Tier::Exceptional);
	CHECK(odds::PickTier({ 0.5, 0.3, 0.2 }, 0.9) == odds::Tier::Normal);

	CHECK(odds::TierValueAt(0) == odds::Never);
	CHECK(odds::TierValueAt(odds::AlwaysStop()) == odds::Always);
	CHECK(odds::TierValueAt(odds::AlwaysStop() - 1) == odds::MaxTenths);
	for (const int value : { 0, 1, 10, 50, 55, 100, 110, 200, 250, 1000, 1010 }) CHECK(odds::TierValueAt(odds::TierStopOf(value)) == value);
	CHECK(percent(odds::WeighTiers(4681, 991, 10, odds::Always), 0, 0, 100));
	CHECK(percent(odds::WeighTiers(4681, 991, odds::Always, 10), 0, 100, 0));
	CHECK(percent(odds::WeighTiers(4681, 991, odds::Always, odds::Always), 0, 0, 100));
	CHECK(percent(odds::WeighTiers(4681, -5, 10, odds::Always), 53, 47, 0)); // elite not possible yet
	CHECK(percent(odds::WeighTiers(-5, 991, odds::Always, odds::Always), 100, 0, 0));
	CHECK(settings::Parse("[upgrade]\nexceptional_tenths = 5000\nelite_tenths = 1005\n").exceptionalTenths == odds::Always);
	CHECK(settings::Parse("[upgrade]\nelite_tenths = 1005\n").eliteTenths == odds::MaxTenths);
	CHECK(settings::FormatTimes(0) == "Never" && settings::FormatTimes(odds::Always) == "Always" && settings::FormatTimes(15) == "1.5x");

	CHECK(settings::IsEventCharm("cm1") && settings::IsEventCharm("cm2") && !settings::IsEventCharm("cm3"));
	CHECK(settings::Parse("[rarity]\nevent_charms = true\n").eventCharms);
	CHECK(odds::ItemLevel(1, settings::MaxOffset, settings::MaxOffset, 0) == settings::TopItemLevel);
	CHECK(odds::ItemLevel(99, settings::MinOffset, settings::MinOffset, 0) == 1);
	CHECK(settings::Parse("[item_level]\nmin_offset = -99\nmax_offset = 99\n").maxOffset == 99);

	const uint8_t empty[3] { 0, 4, 0 }, one[3] { 0, 0x24, 0 }, two[3] { 1, 0x24, 0 };
	CHECK(odds::NewBit(empty, one, 3) && odds::NewBit(empty, one, 3)->byte == 1 && odds::NewBit(empty, one, 3)->mask == 0x20);
	CHECK(!odds::NewBit(one, one, 3) && !odds::NewBit(empty, two, 3) && !odds::NewBit(one, empty, 3));

	CHECK(settings::Parse("[rarity]\nonly_bought_uniques = true\n").boughtUniques);

	CHECK(settings::FormatChance(5) == "0.05%");
	CHECK(settings::FormatChance(125) == "1.25%");
	CHECK(settings::FormatChance(150) == "1.5%");
	CHECK(settings::FormatChance(1000) == "10%");

	if (Failures == 0) std::printf("All gambling tests passed.\n");
	return Failures == 0 ? 0 : 1;
}
