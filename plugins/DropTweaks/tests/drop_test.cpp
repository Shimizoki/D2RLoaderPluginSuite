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

	// Settings round-trip and clamping
	const auto def = settings::Defaults();
	CHECK(def.extraTenths == 0 && def.monsters && def.chests && def.findItem && !def.quests && !def.logRolls);
	settings::Values custom { .extraTenths = 15, .monsters = true, .chests = false, .findItem = true, .quests = true, .logRolls = true };
	CHECK(settings::Parse(settings::Format(custom)) == custom);
	CHECK(settings::Parse(settings::Format(def)) == def);
	CHECK(settings::Parse("[multiplier]\nextra_tenths = 999\nquests = maybe").extraTenths == settings::MaxExtraTenths);
	CHECK(settings::Parse("[multiplier]\nextra_tenths = -5").extraTenths == settings::MinExtraTenths);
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

	// Odds: 2x turns 1 : 9 into 2 : 9
	CHECK(rarity::Boost(1280, 0) == 1280 && rarity::Boost(1280, 10) == 704 && rarity::Boost(128, 90) == 128 && rarity::Boost(100, 90) == 100);
	CHECK(rarity::Boost(129, 90) == 128);
	CHECK(rarity::Weaken(256, 0) == 256 && rarity::Weaken(256, 10) == 384 && rarity::Weaken(128, 90) == 128); // never broken stays never
	CHECK(rarity::Reroll(4, 5, 10, 0.99) == 4 && rarity::Reroll(50, 5, 0, 0.0) == 50);
	CHECK(rarity::Reroll(50, 5, 10, 0.04) == 0 && rarity::Reroll(50, 5, 10, 0.06) == 50); // (9.52 - 5) / 95 = 4.8%
	CHECK(rarity::Times(0) == "1.0x" && rarity::Times(15) == "2.5x");
	CHECK(rarity::TimesWithPercent(0, 5) == "1.0x (5%)" && rarity::TimesWithPercent(10, 5) == "2.0x (9.5%)" && rarity::TimesWithPercent(0, 33) == "1.0x (33%)");

	// Slider stops and Always
	CHECK(rarity::ValueAt(0) == 0 && rarity::ValueAt(40) == 40 && rarity::ValueAt(41) == 45 && rarity::ValueAt(rarity::AlwaysStop() - 1) == rarity::MaxTenths);
	CHECK(rarity::ValueAt(rarity::AlwaysStop()) == rarity::Always && rarity::StopOf(rarity::Always) == rarity::AlwaysStop() && rarity::StopOf(43) == 40);
	for (int stop = 0; stop <= rarity::AlwaysStop(); ++stop) CHECK(rarity::StopOf(rarity::ValueAt(stop)) == stop);
	CHECK(rarity::Boost(50'000, rarity::Always) == 128 && rarity::Weaken(100, rarity::Always) > 1'000'000);
	CHECK(rarity::Reroll(99, 5, rarity::Always, 0.999) == 0 && rarity::Times(rarity::Always) == "Always" && rarity::Times(rarity::MaxTenths) == "100.0x");

	settings::Values boosted;
	boosted.odds = { 1, 2, 3, 4, 5, 6, rarity::MaxTenths, rarity::Always };
	CHECK(settings::Parse(settings::Format(boosted)) == boosted);
	CHECK(settings::Parse("[rarity]\nunique = 999\nset = -4\nrare = x").odds == rarity::Odds { rarity::MaxTenths });

	if (failures == 0) std::puts("All tests passed.");
	return failures == 0 ? 0 : 1;
}
