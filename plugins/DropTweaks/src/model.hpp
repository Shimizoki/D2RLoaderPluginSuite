// The rules of the game for affixes and treasure classes, without calls to the game, so the tests can use them.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace model {

// One line of magicprefix.txt, magicsuffix.txt or automagic.txt, as the game has it in memory.
struct Affix {
	char     name[32];
	uint16_t nameId;
	uint16_t version;
	int32_t  code; // what it gives, a line of properties.txt
	int32_t  param;
	int32_t  minimum;
	int32_t  maximum;
	uint8_t  others[32]; // the second and the third property
	uint8_t  spawnable;
	uint8_t  unknown1[3];
	int32_t  level;
	int32_t  group;
	int32_t  maxLevel;
	uint8_t  rare; // also for rare and crafted items
	uint8_t  levelReq;
	uint8_t  forClass; // 255: every class
	uint8_t  unknown2[27];
	uint8_t  frequency;
	uint8_t  unknown3[9];
};
static_assert(sizeof(Affix) == 0x8C);
static_assert(offsetof(Affix, version) == 0x22 && offsetof(Affix, code) == 0x24 && offsetof(Affix, spawnable) == 0x54);
static_assert(offsetof(Affix, level) == 0x58 && offsetof(Affix, group) == 0x5C && offsetof(Affix, maxLevel) == 0x60);
static_assert(offsetof(Affix, rare) == 0x64 && offsetof(Affix, forClass) == 0x66 && offsetof(Affix, frequency) == 0x82);

// One item or class in a treasure class.
struct Entry {
	int32_t  startClassic; // the sum of the weights before this one
	int32_t  start;
	int32_t  id;
	uint32_t flags;
	uint8_t  unknown[16];
};
static_assert(sizeof(Entry) == 0x20);
inline constexpr uint32_t EntryIsClass = 4;

struct Treasure {
	uint8_t      unknown1[0x10];
	int32_t      totalClassic;
	int32_t      total;
	int32_t      picks;
	int32_t      noDrop;
	uint8_t      unknown2[0x18];
	const Entry* entries;
	uint64_t     entryCount;
	uint8_t      unknown3[0x108];
};
static_assert(sizeof(Treasure) == 0x150 && offsetof(Treasure, entries) == 0x38);

inline auto Start(const Entry& entry, bool classic) -> int { return classic ? entry.startClassic : entry.start; }
inline auto Total(const Treasure& treasure, bool classic) -> int { return classic ? treasure.totalClassic : treasure.total; }

// The weight of one entry. The game keeps only the sums.
inline auto WeightOf(const Treasure& treasure, size_t index, bool classic) -> int {
	const int end = index + 1 < treasure.entryCount ? Start(treasure.entries[index + 1], classic) : Total(treasure, classic);
	return end - Start(treasure.entries[index], classic);
}

// Type weights: a factor for each item moves the chances inside a treasure class. A class in a class has the average
// factor of its contents, so the branches that lead to a boosted item are boosted too. "No drop" is rolled before and
// does not change.
inline constexpr uint32_t EntryIsNamed = 1 | 2; // a unique or set item: the id is not the one of a base item (lead)

template <typename Item>
class Weighting {
public:
	// all: every treasure class of the game. item(id): the factor of a base item, 1 for no change.
	Weighting(std::span<const Treasure> all, bool classic, Item item) : all_(all), classic_(classic), item_(item), memo_(all.size(), Unknown) {}

	// The entry to take instead of the one of the game. No value: keep the one of the game. nullptr: nothing.
	// unit: a random number from 0 to below 1.
	auto Draw(const Treasure& treasure, double unit) -> std::optional<const Entry*> {
		if (treasure.picks < 0) return {}; // these take their entries in order, without a roll
		std::vector<double> weights;
		double              total = 0, first = 0;
		bool                even  = true;
		for (size_t i = 0; i < treasure.entryCount; ++i) {
			const double factor = Of(treasure.entries[i], 0);
			if (i == 0) first = factor;
			else if (factor != first) even = false;
			weights.push_back(factor * WeightOf(treasure, i, classic_));
			total += weights.back();
		}
		if (even && first != 0) return {}; // the chances are those of the game
		if (total <= 0) return nullptr;
		double left = unit * total;
		const Entry* last = nullptr;
		for (size_t i = 0; i < weights.size(); ++i) {
			if (weights[i] <= 0) continue;
			last = &treasure.entries[i];
			if ((left -= weights[i]) < 0) break;
		}
		return last;
	}

private:
	static constexpr double Unknown  = -1;
	static constexpr int    MaxDepth = 64;

	auto Of(const Entry& entry, int depth) -> double {
		if (entry.id < 0) return 1;
		if ((entry.flags & EntryIsClass) == 0) return (entry.flags & EntryIsNamed) != 0 ? 1.0 : item_(entry.id);
		const auto row = static_cast<size_t>(entry.id);
		if (row >= all_.size() || depth >= MaxDepth) return 1;
		if (memo_[row] != Unknown) return memo_[row];
		memo_[row]             = 1; // for a class that contains itself
		const auto& treasure   = all_[row];
		double      sum        = 0;
		const int   total      = Total(treasure, classic_);
		for (size_t i = 0; i < treasure.entryCount; ++i) sum += Of(treasure.entries[i], depth + 1) * WeightOf(treasure, i, classic_);
		return memo_[row] = total > 0 ? sum / total : 1;
	}

	std::span<const Treasure> all_;
	bool                      classic_;
	Item                      item_;
	std::vector<double>       memo_;
};

// The level that affixes compare with, from the level of the item, of its base and its magic level.
inline auto AffixLevel(int itemLevel, int baseLevel, int magicLevel) -> int {
	int level = std::max(itemLevel, baseLevel);
	if (magicLevel != 0) level += magicLevel;
	else if (level < 99 - baseLevel / 2) level -= baseLevel / 2;
	else level = level * 2 - 99;
	return std::clamp(level, 1, 99);
}

struct Roll {
	int  quality     = 0; // of the item
	int  affixLevel  = 0;
	int  magicLevel  = 0; // of the base item
	int  itemClass   = 8; // 8: every class
	int  itemVersion = 100;
	bool spawnable   = true;
};

// All rules except the item types and the groups that the item already has.
inline auto Fits(const Affix& affix, const Roll& roll) -> bool {
	const bool needsRare = roll.quality == 6 || roll.quality == 8 || roll.quality == 9;
	if (roll.spawnable && affix.spawnable == 0) return false;
	if (affix.version >= 100 && roll.itemVersion < 100) return false;
	if (affix.level > roll.affixLevel || (affix.maxLevel != 0 && roll.affixLevel > affix.maxLevel)) return false;
	if (needsRare && affix.rare == 0) return false;
	if (affix.frequency == 0) return false;
	return affix.forClass == 255 || roll.itemClass == 8 || affix.forClass == roll.itemClass;
}

// A base item with a magic level also prefers affixes with a high level.
inline auto WeightOf(const Affix& affix, const Roll& roll) -> int { return affix.frequency * (roll.magicLevel != 0 ? affix.level : 1); }

struct Candidate {
	uint32_t     id = 0; // from 1, over all three files
	const Affix* affix = nullptr;
	int          weight = 0;
};

inline auto SameGroup(const Affix& a, const Affix& b) -> bool { return a.group == b.group; }
inline auto SameStat(const Affix& a, const Affix& b) -> bool { return a.group == b.group && a.code == b.code && a.param == b.param; }

// The place of the affix that the game took among the possible affixes of its family.
struct Ladder {
	int tiers       = 0;
	int above       = 0; // tiers with a higher level
	int weight      = 0;
	int weightAbove = 0;
};

template <typename Same>
auto LadderOf(std::span<const Candidate> candidates, const Affix& picked, Same same) -> Ladder {
	Ladder result;
	for (const auto& candidate : candidates) {
		if (!same(*candidate.affix, picked)) continue;
		++result.tiers;
		result.weight += candidate.weight;
		if (candidate.affix->level <= picked.level) continue;
		++result.above;
		result.weightAbove += candidate.weight;
	}
	return result;
}

}
