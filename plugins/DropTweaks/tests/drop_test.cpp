// Tests the rules for affixes, treasure classes, and settings.
#include "../src/model.hpp"
#include "../src/settings.hpp"

#include <array>
#include <cstdio>

static int failures = 0;
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (false)

static auto Make(int level, int group, int code, int frequency, int maxLevel = 0) -> model::Affix {
	model::Affix affix {};
	affix.spawnable = 1;
	affix.level     = level;
	affix.maxLevel  = maxLevel;
	affix.group     = group;
	affix.code      = code;
	affix.frequency = static_cast<uint8_t>(frequency);
	affix.forClass  = 255;
	return affix;
}

int main() {
	CHECK(model::AffixLevel(50, 20, 0) == 40);
	CHECK(model::AffixLevel(10, 40, 0) == 20); // the level of the base is the minimum
	CHECK(model::AffixLevel(95, 80, 0) == 91);
	CHECK(model::AffixLevel(99, 1, 0) == 99);
	CHECK(model::AffixLevel(50, 20, 3) == 53);
	CHECK(model::AffixLevel(1, 1, 0) == 1);

	const model::Roll magic { .quality = 4, .affixLevel = 30 };
	CHECK(model::Fits(Make(30, 1, 1, 1), magic));
	CHECK(!model::Fits(Make(31, 1, 1, 1), magic));
	CHECK(!model::Fits(Make(5, 1, 1, 1, 29), magic) && model::Fits(Make(5, 1, 1, 1, 30), magic));
	CHECK(!model::Fits(Make(5, 1, 1, 0), magic));
	const model::Roll rare { .quality = 6, .affixLevel = 30 };
	auto              affix = Make(5, 1, 1, 1);
	CHECK(!model::Fits(affix, rare));
	affix.rare = 1;
	CHECK(model::Fits(affix, rare));
	affix.forClass = 2;
	CHECK(model::Fits(affix, rare) && model::Fits(affix, { .affixLevel = 30, .itemClass = 2 }) && !model::Fits(affix, { .affixLevel = 30, .itemClass = 3 }));

	const std::array table { Make(1, 26, 7, 4), Make(10, 26, 7, 3), Make(20, 26, 7, 1), Make(25, 26, 9, 8), Make(28, 27, 7, 5) };
	std::vector<model::Candidate> candidates;
	for (uint32_t i = 0; i < table.size(); ++i) candidates.push_back({ i + 1, &table[i], model::WeightOf(table[i], magic) });
	const auto stat = model::LadderOf(candidates, table[1], model::SameStat);
	CHECK(stat.tiers == 3 && stat.above == 1 && stat.weight == 8 && stat.weightAbove == 1);
	const auto group = model::LadderOf(candidates, table[1], model::SameGroup);
	CHECK(group.tiers == 4 && group.above == 2 && group.weightAbove == 9);

	// 100 : 100, and NoDrop is not in the total
	const std::array<model::Entry, 2> entries { model::Entry { .start = 0, .id = 1 }, model::Entry { .start = 100, .id = 2 } };
	model::Treasure                   treasure {};
	treasure.total      = 200;
	treasure.entries    = entries.data();
	treasure.entryCount = entries.size();
	CHECK(model::WeightOf(treasure, 0, false) == 100 && model::WeightOf(treasure, 1, false) == 100);

	// Type weights. Class 0 has items 1 and 2, class 1 has item 3 and class 0.
	{
		const std::array<model::Entry, 2> inner { model::Entry { .start = 0, .id = 1 }, model::Entry { .start = 10, .id = 2 } };
		const std::array<model::Entry, 2> outer { model::Entry { .start = 0, .id = 3 }, model::Entry { .start = 50, .id = 0, .flags = model::EntryIsClass } };
		std::array<model::Treasure, 2>    all {};
		all[0].total = 40, all[0].picks = 1, all[0].entries = inner.data(), all[0].entryCount = inner.size();
		all[1].total = 100, all[1].picks = 1, all[1].entries = outer.data(), all[1].entryCount = outer.size();

		model::Weighting same(all, false, [](int) { return 1.0; });
		CHECK(!same.Draw(all[1], 0.5));
		// Item 2 is 3/4 of class 0. At 5x, class 0 is 4x on average: weights 50 and 200.
		model::Weighting boost(all, false, [](int id) { return id == 2 ? 5.0 : 1.0; });
		CHECK(boost.Draw(all[1], 0.19) == &outer[0] && boost.Draw(all[1], 0.21) == &outer[1]);
		CHECK(boost.Draw(all[0], 0.05) == &inner[0] && boost.Draw(all[0], 0.07) == &inner[1]);
		model::Weighting never(all, false, [](int id) { return id == 3 ? 1.0 : 0.0; });
		CHECK(never.Draw(all[1], 0.999) == &outer[0]);
		const auto nothing = never.Draw(all[0], 0.5);
		CHECK(nothing && *nothing == nullptr);
		all[1].picks = -2;
		CHECK(!boost.Draw(all[1], 0.5));
	}

	// Item types: the nearest type with a row. 0 helm, 1 circlet, 2 thrown weapon, 3 throwing knife, 4 dagger, 5 potion.
	{
		const std::vector<types::Type> all { { "helm" }, { "circ", 0 }, { "thro" }, { "tkni", 2, 4 }, { "knif" }, { "hpot" } };
		CHECK(types::Classify(all, 0) == types::Helm && types::Classify(all, 1) == types::Helm);
		CHECK(types::Classify(all, 3) == types::Throwing && types::Classify(all, 4) == types::Dagger);
		CHECK(!types::Classify(all, 5) && !types::Classify(all, -1) && !types::Classify(all, 99));
		{ // armor stands and weapon racks: picks of the game, weighted
			int        next   = 0;
			const auto picks  = [&next] { return next++ % 4; };         // 0 to 3, over and over
			const auto only2  = [](int item) { return item == 2 ? 1.0 : 0.0; };
			const auto middle = [] { return 0.5; };
			CHECK(types::Redraw(8, picks, only2, middle) == 2);
			CHECK(types::Redraw(8, picks, [&next](int) { return next < 0 ? 1.0 : 0.0; }, middle) == -1);
			CHECK(types::Redraw(8, [&next] { return next > 0 ? -1 : 0; }, only2, middle) == -1);
			next = 0;
			CHECK(types::Redraw(1, picks, [](int) { return 0.01; }, [] { return 0.999; }) == 0); // the only one with weight
			types::Values values {};
			CHECK(!types::Changes(values, types::FirstArmor, types::LastArmor));
			values[types::Sword] = 10;
			CHECK(!types::Changes(values, types::FirstArmor, types::LastArmor) && types::Changes(values, types::FirstWeapon, types::LastWeapon));
		}
		CHECK(types::Factor(0) == 1.0 && types::Factor(-10) == 0.0 && types::Factor(5000) == 100.0);

		settings::Values weighted;
		weighted.types[types::Helm] = 10;
		weighted.types[types::Gold] = -10;
		CHECK(settings::Parse(settings::Format(weighted)) == weighted);
		CHECK(settings::Parse("[types]\nrunes = 99999").types[types::Rune] == rarity::MaxTenths);
	}

	// Settings round-trip and clamping
	const auto def = settings::Defaults();
	CHECK(def.extraTenths == 0 && def.monsters && def.chests && def.findItem && !def.quests && !def.pluginRolls && !def.logRolls);
	settings::Values custom { .extraTenths = 15, .monsters = true, .chests = false, .findItem = true, .quests = true, .pluginRolls = true, .logRolls = true };
	CHECK(settings::Parse(settings::Format(custom)) == custom);
	CHECK(settings::Parse(settings::Format(def)) == def);
	CHECK(settings::Parse("[multiplier]\nextra_tenths = 999\nquests = maybe").extraTenths == settings::MaxExtraTenths);
	CHECK(settings::Parse("[multiplier]\nextra_tenths = -15").extraTenths == settings::MinExtraTenths);
	CHECK(settings::FormatMultiplier(0) == "1.0x" && settings::FormatMultiplier(5) == "1.5x" && settings::FormatMultiplier(20) == "3.0x");
	CHECK(settings::ExtraRolls(0, 0) == 0 && settings::ExtraRolls(5, 4) == 1 && settings::ExtraRolls(5, 5) == 0 && settings::ExtraRolls(15, 4) == 2 && settings::ExtraRolls(15, 5) == 1);

	// Declutter: an item wins over its group, in either order
	std::vector<clutter::Rule> rules;
	CHECK(clutter::KeepChance(rules, "hp1") == 100);
	CHECK(clutter::Put(rules, "hp5", 100) == 0 && clutter::Put(rules, "all_healing", 25) == 1 && clutter::Put(rules, "hp1", 0) == 2);
	CHECK(clutter::KeepChance(rules, "hp1") == 0 && clutter::KeepChance(rules, "hp2") == 25 && clutter::KeepChance(rules, "hp5") == 100);
	CHECK(clutter::KeepChance(rules, "mp1") == 100 && clutter::KeepChance(rules, "hp") == 100 && clutter::KeepChance(rules, "") == 100);
	CHECK(clutter::Put(rules, "hp1", 250) == 2 && rules.size() == 3 && rules[2].percent == 100);
	CHECK(clutter::CodeText(0x20317068) == "hp1" && clutter::CodeText(0x20646C67) == "gld");
	CHECK(clutter::Snap(52) == 50 && clutter::Snap(53) == 55 && clutter::Snap(99) == 100 && clutter::Snap(1) == 0);
	CHECK(clutter::StepUp(50) == 55 && clutter::StepUp(33) == 35 && clutter::StepUp(100) == 100);
	CHECK(clutter::StepDown(50) == 45 && clutter::StepDown(33) == 30 && clutter::StepDown(0) == 0);
	for (const auto& choice : clutter::Catalog) CHECK(clutter::Find(choice.id) == &choice); // no id twice

	settings::Values cluttered;
	cluttered.clutter = { { "all_mana", 40 }, { "gld", 0 }, { "xyz", 75 } };
	CHECK(settings::Parse(settings::Format(cluttered)) == cluttered);
	CHECK(settings::Parse("[declutter]\ngld = 900\nkey = -3\nhp1 = x\n").clutter == std::vector<clutter::Rule>({ { "gld", 100 } }));

	// Odds: 2x turns 1 : 9 into 2 : 9, 0.5x into 1 : 18
	CHECK(rarity::Boost(1280, 0) == 1280 && rarity::Boost(1280, 10) == 704 && rarity::Boost(1280, -5) == 2432);
	CHECK(rarity::Boost(128, 90) == 128 && rarity::Boost(100, 90) == 100 && rarity::Boost(129, 90) == 128);
	CHECK(rarity::Weaken(256, 0) == 256 && rarity::Weaken(256, 10) == 384 && rarity::Weaken(128, 90) == 128); // never broken stays never
	CHECK(rarity::Boost(100, rarity::MinTenths) == rarity::NoChance && rarity::Weaken(1280, rarity::MinTenths) == rarity::Wins);
	CHECK(rarity::Reroll(4, 5, 5, 0.99) == 4 && rarity::Reroll(4, 5, 0, 0.0) == 99 && rarity::Reroll(99, 5, 100, 0.999) == 0);
	CHECK(rarity::Reroll(50, 5, 20, 0.19) == 0 && rarity::Reroll(50, 5, 20, 0.21) == 99);
	CHECK(rarity::Times(0) == "1.0x" && rarity::Times(15) == "2.5x" && rarity::Times(-5) == "0.5x" && rarity::Times(rarity::MinTenths) == "Never");
	CHECK(rarity::Text(rarity::Sockets, 33) == "33%" && rarity::Text(rarity::Unique, 0) == "1.0x");

	// Slider stops
	CHECK(rarity::ValueAt(0) == rarity::MinTenths && rarity::ValueAt(10) == 0 && rarity::ValueAt(50) == 40 && rarity::ValueAt(51) == 45);
	CHECK(rarity::ValueAt(rarity::AlwaysStop() - 1) == rarity::MaxTenths);
	CHECK(rarity::ValueAt(rarity::AlwaysStop()) == rarity::Always && rarity::StopOf(rarity::Always) == rarity::AlwaysStop() && rarity::StopOf(43) == 50);
	for (int stop = 0; stop <= rarity::AlwaysStop(); ++stop) CHECK(rarity::StopOf(rarity::ValueAt(stop)) == stop);
	CHECK(rarity::LastStop(rarity::Ethereal) == 100 && rarity::ValueAt(rarity::Ethereal, 40) == 40 && rarity::StopOf(rarity::Sockets, 33) == 33);
	CHECK(rarity::Boost(50'000, rarity::Always) == 128 && rarity::Weaken(100, rarity::Always) == rarity::NoChance);
	CHECK(rarity::Times(rarity::Always) == "Always" && rarity::Times(rarity::MaxTenths) == "100.0x");

	// Below 1x
	CHECK(settings::Parse("[multiplier]\nextra_tenths = -50").extraTenths == -10 && settings::FormatMultiplier(-10) == "0.0x");
	CHECK(!settings::KeepDrop(-10, 0) && settings::KeepDrop(-5, 4) && !settings::KeepDrop(-5, 5) && settings::ExtraRolls(-5, 0) == 0);

	// Certain rarities of treasure classes
	rarity::Odds never = rarity::Vanilla;
	never[rarity::Magic] = rarity::MinTenths;
	CHECK(rarity::IsNever(never, 4) && !rarity::IsNever(never, 5) && !rarity::IsNever(never, 2) && !rarity::IsNever(rarity::Vanilla, 4));
	CHECK(rarity::ChangesQuality(never) && !rarity::ChangesQuality(rarity::Vanilla));
	std::array<uint16_t, 4> certain { 1024, 800, 0, 800 };
	CHECK(rarity::DropCertain(certain) && certain[0] == 0 && certain[1] == 800 && certain[3] == 800);
	CHECK(!rarity::DropCertain(certain));

	settings::Values boosted;
	boosted.odds = { rarity::MinTenths, 2, 3, 4, 5, rarity::Always, 100, 0 };
	CHECK(settings::Parse(settings::Format(boosted)) == boosted);
	const rarity::Odds limits { rarity::MaxTenths, rarity::MinTenths, 0, 0, 0, 0, 100, rarity::SocketPercent };
	CHECK(settings::Parse("[rarity]\nunique = 999\nset = -40\nrare = x\nethereal_percent = 500\nsockets = 0").odds == limits);

	if (failures == 0) std::puts("All tests passed.");
	return failures == 0 ? 0 : 1;
}
