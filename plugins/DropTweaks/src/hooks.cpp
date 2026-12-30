#include "hooks.hpp"

#include "app.hpp"
#include "catalog.hpp"
#include "model.hpp"
#include "multiplier.hpp"
#include "report.hpp"

#include <Windows.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

namespace hooks {

namespace {

using D2RL::Mutations::SiteContext;

const D2RL::PluginContext* Context = nullptr;
thread_local const char*   Source  = "?";
thread_local bool          IsDrop  = false; // the item in work is a drop, not from a vendor, gamble or the cube

struct Address {
	uint64_t               rva;
	std::array<uint8_t, 16> code; // the start of the function
};

// tables(kind of game)
constexpr Address TablesAt { 0x300A90, { 0x48, 0x83, 0xEC, 0x28, 0x0F, 0xB6, 0xC1, 0x48, 0x89, 0x44, 0x24, 0x38, 0x48, 0x83, 0xF8, 0x04 } };
using TablesFn = const uint8_t*(__fastcall*)(uint8_t);
// base item(kind of game, class)
constexpr Address BaseItemAt { 0x314110, { 0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xFA, 0xE8, 0x73, 0xC9, 0xFE, 0xFF, 0x3B, 0xB8, 0xA8 } };
using BaseItemFn = const uint8_t*(__fastcall*)(uint8_t, int);
// int(item, affix). Compares the item types.
constexpr Address TypesFitAt { 0x3D4220, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48 } };
using TypesFitFn = int(__fastcall*)(const uint8_t*, const model::Affix*);
// id(item, 0 to 2)
constexpr Address PrefixAt { 0x36CD50, { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63, 0xFA, 0x48, 0x8B, 0xD9 } };
constexpr Address SuffixAt { 0x36CDE0, { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63, 0xFA, 0x48, 0x8B, 0xD9 } };
using AffixInFn = uint32_t(__fastcall*)(const uint8_t*, int);
// class(item), 8 if every class can use it
constexpr Address ItemClassAt { 0x374130, { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0x48, 0x85, 0xC9 } };
using ItemClassFn = int(__fastcall*)(const uint8_t*);

// id(item, spawnable, must take one, add it to the item, prefix, wanted id). The second one also has a group of automagic.txt.
constexpr Address PickAffixAt { 0x58AE00, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57 } };
constexpr Address PickAutoAt { 0x58AE80, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57 } };
using PickAffixFn = uint32_t(__fastcall*)(uint8_t*, int, int, int, int, int);
using PickAutoFn  = uint32_t(__fastcall*)(uint8_t*, int, int, int, int, int, int);

// quality(game, unit with the random numbers, player, item level, class of the item, bonuses of the treasure class)
constexpr Address PickQualityAt { 0x4421B0, { 0x48, 0x89, 0x5C, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55 } };
using PickQualityFn = int(__fastcall*)(void*, void*, void*, int, int, const uint16_t*);

// drop(operate, mode): the treasure class drop of a chest or a breakable object. operate is { game, object, player }.
constexpr Address ContainerDropAt { 0x5930B0, { 0x40, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48, 0x8D, 0x6C, 0x24, 0xC1, 0x48, 0x81, 0xEC, 0xD8, 0x00 } };

// operate(block) of armor stands and weapon racks, and the functions that make their item.
constexpr Address ArmorStandAt { 0x58F560, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x49, 0x08, 0xE8, 0xEE, 0xB5 } };
constexpr Address WeaponRackAt { 0x58F5F0, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x49, 0x08, 0xE8, 0x5E, 0xB5 } };
constexpr Address RackArmorAt { 0x43F4F0, { 0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xB0 } };
constexpr Address RackWeaponAt { 0x4414C0, { 0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x6C } };

// In those two makers: the call of the picker of the item class. The picker is replaced by D2RLoader.
// int pick(game, random numbers, item level, wanted class or -1, unknown). Below 0 is no item.
using PickClassFn = int(__fastcall*)(void*, void*, int, int, int);
struct RackPick {
	uint64_t    site;
	uint64_t    picker;
	uint8_t     code[5]; // the call
	const char* name;
	types::Kind first;
	types::Kind last;
};
constexpr RackPick ArmorPick { 0x43F57F, 0x3E2D2A4, { 0xE8, 0x20, 0xDD, 0x9E, 0x03 }, "armor", types::FirstArmor, types::LastArmor };
constexpr RackPick WeaponPick { 0x441561, 0x3E2D2AA, { 0xE8, 0x44, 0xBD, 0x9E, 0x03 }, "weapon", types::FirstWeapon, types::LastWeapon };

// In the drop function: rbx is the entry that the game took, r13 the treasure class, r12 the game.
constexpr uint64_t EntryRva = 0x440D17;
constexpr uint8_t  EntryCode[] { 0xF6, 0x43, 0x0C, 0x04, 0x44, 0x8B, 0x7B, 0x08 };
// There: the game took "no drop".
constexpr uint64_t NoDropRva = 0x440BA3;
constexpr uint8_t  NoDropCode[] { 0xFF, 0x8C, 0x35, 0x88, 0x00, 0x00, 0x00 };
// In the function for rare items, which does not use PickAffix: eax is the id, rdi the item.
constexpr uint64_t RareSuffixRva = 0x58BD45;
constexpr uint8_t  RareSuffixCode[] { 0x44, 0x8B, 0xC6, 0x8B, 0xD0 };
constexpr uint64_t RarePrefixRva = 0x58BDC6;
constexpr uint8_t  RarePrefixCode[] { 0x45, 0x8B, 0xC6, 0x8B, 0xD0, 0x90 };

// In the quality function, before each of its rolls: rax is the random numbers, ebx the range. The roll succeeds below 128.
struct Gate {
	uint64_t     rva;
	rarity::Kind kind;
	uint8_t      code[10]; // mov rcx, rax; mov edx, ebx; call. The last 5 bytes only prove the place.
};
Gate Gates[] {
	{ 0x44243E, rarity::Unique, { 0x48, 0x8B, 0xC8, 0x8B, 0xD3, 0xE8, 0xB8, 0x16, 0xD1, 0xFF } },
	{ 0x4424C0, rarity::Set, { 0x48, 0x8B, 0xC8, 0x8B, 0xD3, 0xE8, 0x36, 0x16, 0xD1, 0xFF } },
	{ 0x44254C, rarity::Rare, { 0x48, 0x8B, 0xC8, 0x8B, 0xD3, 0xE8, 0xAA, 0x15, 0xD1, 0xFF } },
	{ 0x4425BB, rarity::Magic, { 0x48, 0x8B, 0xC8, 0x8B, 0xD3, 0xE8, 0x3B, 0x15, 0xD1, 0xFF } },
	{ 0x4425F9, rarity::Superior, { 0x48, 0x8B, 0xC8, 0x8B, 0xD3, 0xE8, 0xFD, 0x14, 0xD1, 0xFF } },
	{ 0x442625, rarity::Broken, { 0x48, 0x8B, 0xC8, 0x8B, 0xD3, 0xE8, 0xD1, 0x14, 0xD1, 0xFF } }, // the roll for a base item
};
// In the functions that finish a new item: eax is a roll from 0 to 99.
constexpr uint64_t SocketRva = 0x44211A;
constexpr uint8_t  SocketCode[] { 0x8B, 0x8D, 0xC0, 0x00, 0x00, 0x00 };
constexpr uint64_t EtherealRva = 0x4434DB;
constexpr uint8_t  EtherealCode[] { 0x33, 0xC9, 0x83, 0xF8, 0x05 };
// In the quality function, before it makes the range of the base item roll: (ebx - eax) * 128. Without a range above 0 the
// game takes a base item with no roll, so "always broken" must act here.
constexpr uint64_t BaseRangeRva = 0x442614;
constexpr uint8_t  BaseRangeCode[] { 0x2B, 0xD8, 0xC1, 0xE3, 0x07 };

// Offsets in the tables
constexpr size_t Affixes        = 0x15E8;
constexpr size_t AffixCount     = 0x15F0;
constexpr size_t FirstSuffix    = 0x1600;
constexpr size_t FirstPrefix    = 0x1608;
constexpr size_t FirstAuto      = 0x1610;
constexpr size_t Treasures      = 0xD78;
constexpr size_t TreasureCount  = 0xD80;
constexpr size_t BaseCode       = 0x80;  // in the base item
constexpr size_t BaseLevel      = 0x10D;
constexpr size_t BaseMagicLevel = 0x150;
constexpr size_t GameKind       = 0x106; // in the game
constexpr size_t ItemKind       = 0x1BD; // in the item
constexpr size_t ItemClassId    = 0x04;
constexpr size_t ItemData       = 0x10;
constexpr size_t DataLevel      = 0x38;
constexpr size_t DataVersion    = 0x40;

bool DeclutterWorks = false;
bool RarityWorks    = false;

PickAffixFn   NextPickAffix   = nullptr;
PickAutoFn    NextPickAuto    = nullptr;
PickQualityFn NextPickQuality = nullptr;

multiplier::ContainerDropFn NextContainerDrop = nullptr;
multiplier::RackOperateFn   NextArmorStand    = nullptr;
multiplier::RackOperateFn   NextWeaponRack    = nullptr;
multiplier::RackItemFn      NextRackArmor     = nullptr;
multiplier::RackItemFn      NextRackWeapon    = nullptr;

template <typename Function>
auto At(const Address& address) -> Function { return reinterpret_cast<Function>(Context->exeBase + address.rva); }

template <typename T>
auto Get(const uint8_t* from, size_t offset) -> T { return *reinterpret_cast<const T*>(from + offset); }

auto Row(std::initializer_list<std::string> fields) -> std::string {
	std::string text;
	for (const auto& field : fields) text += (text.empty() ? "" : "\t") + field;
	return text;
}

auto NameOf(const model::Affix& affix) -> std::string {
	std::string name;
	for (const char letter : affix.name) {
		if (letter == 0) break;
		name += letter >= 32 && letter < 127 ? letter : '?';
	}
	return name;
}

auto LadderText(const model::Ladder& ladder) -> std::string {
	return std::to_string(ladder.above) + "/" + std::to_string(ladder.tiers) + " w" + std::to_string(ladder.weightAbove) + "/" + std::to_string(ladder.weight);
}

enum class Pool { Suffix, Prefix, Auto };

// Finds what the game could have taken with the known rules, and compares that with what it took.
void DescribeAffix(const uint8_t* item, uint32_t id, Pool pool, int autoGroup, bool spawnable, int wanted, const char* maker) {
	const auto  kind   = Get<uint8_t>(item, ItemKind);
	const auto* tables = At<TablesFn>(TablesAt)(kind);
	const auto* data   = Get<const uint8_t*>(item, ItemData);
	const auto* base   = At<BaseItemFn>(BaseItemAt)(kind, Get<int>(item, ItemClassId));
	if (tables == nullptr || data == nullptr || base == nullptr) return;
	const auto* const first = Get<const model::Affix*>(tables, Affixes);
	const auto        count = Get<uint64_t>(tables, AffixCount);
	if (first == nullptr || id == 0 || id > count) return;

	const model::Roll roll {
		.quality     = Get<int>(data, 0),
		.affixLevel  = model::AffixLevel(Get<int>(data, DataLevel), base[BaseLevel], base[BaseMagicLevel]),
		.magicLevel  = base[BaseMagicLevel],
		.itemClass   = At<ItemClassFn>(ItemClassAt)(item),
		.itemVersion = Get<uint16_t>(data, DataVersion),
		.spawnable   = spawnable,
	};
	const auto& picked = first[id - 1];

	// The affix that the game took is not on the item yet.
	std::vector<int> groups;
	for (int slot = 0; slot < 3; ++slot) {
		for (const auto& where : { PrefixAt, SuffixAt }) {
			const auto old = At<AffixInFn>(where)(item, slot);
			if (old != 0 && old <= count) groups.push_back(first[old - 1].group);
		}
	}

	const auto* const begin = Get<const model::Affix*>(tables, pool == Pool::Suffix ? FirstSuffix : pool == Pool::Prefix ? FirstPrefix : FirstAuto);
	const auto* const end   = pool == Pool::Suffix ? Get<const model::Affix*>(tables, FirstPrefix) : pool == Pool::Prefix ? Get<const model::Affix*>(tables, FirstAuto) : first + count;
	if (begin < first || end > first + count || begin >= end) return;

	std::vector<model::Candidate> candidates;
	for (const auto* affix = begin; affix != end; ++affix) {
		if (!model::Fits(*affix, roll) || (pool == Pool::Auto && affix->group != autoGroup) || std::ranges::find(groups, affix->group) != groups.end()) continue;
		if (At<TypesFitFn>(TypesFitAt)(item, affix) != 0) candidates.push_back({ static_cast<uint32_t>(affix - first) + 1, affix, model::WeightOf(*affix, roll) });
	}

	const bool isWanted = wanted > 0;
	const bool expected = std::ranges::find(candidates, id, &model::Candidate::id) != candidates.end();
	std::string tiers;
	for (const auto& candidate : candidates) {
		if (!model::SameGroup(*candidate.affix, picked)) continue;
		tiers += (tiers.empty() ? "" : " ") + std::to_string(candidate.id) + ":L" + std::to_string(candidate.affix->level) + ":w" + std::to_string(candidate.weight)
		       + ":p" + std::to_string(candidate.affix->code) + ":" + std::to_string(candidate.affix->minimum) + "-" + std::to_string(candidate.affix->maximum);
	}
	const char* const place = pool == Pool::Suffix ? "suffix" : pool == Pool::Prefix ? "prefix" : "auto";
	report::Line(Row({ "AFFIX", Source, maker, place, "class=" + std::to_string(Get<int>(item, ItemClassId)), "quality=" + std::to_string(roll.quality), "ilvl=" + std::to_string(Get<int>(data, DataLevel)),
	                   "alvl=" + std::to_string(roll.affixLevel), "id=" + std::to_string(id), NameOf(picked), "level=" + std::to_string(picked.level), "group=" + std::to_string(picked.group),
	                   "code=" + std::to_string(picked.code), expected ? "expected" : "UNEXPECTED", isWanted ? "fixed-by-game" : "rolled-by-us", "possible=" + std::to_string(candidates.size()),
	                   "same-group=" + LadderText(model::LadderOf(candidates, picked, model::SameGroup)), "same-stat=" + LadderText(model::LadderOf(candidates, picked, model::SameStat)), tiers }));
	report::Count(std::string("affix, ") + maker + ", " + place + (expected ? ", as expected" : ", NOT EXPECTED") + (isWanted ? ", game-fixed" : ""));
}

void DescribeEntry(const SiteContext& site) {
	const auto* game     = reinterpret_cast<const uint8_t*>(site.r12);
	const auto& treasure = *reinterpret_cast<const model::Treasure*>(site.r13);
	const auto* entry    = reinterpret_cast<const model::Entry*>(site.rbx);
	const auto  kind     = game[GameKind];
	const auto* tables   = At<TablesFn>(TablesAt)(kind);
	const auto* all      = Get<const model::Treasure*>(tables, Treasures);
	const auto  row      = &treasure - all;
	const auto  index    = entry - treasure.entries;
	if (row < 0 || static_cast<uint64_t>(row) >= Get<uint64_t>(tables, TreasureCount) || index < 0 || static_cast<uint64_t>(index) >= treasure.entryCount) {
		report::Count("treasure entry, NOT EXPECTED");
		return;
	}
	const bool classic = kind == 1;
	const bool isClass = (entry->flags & model::EntryIsClass) != 0;
	report::Line(Row({ "PICK", "tc=" + std::to_string(row), "entry=" + std::to_string(index) + "/" + std::to_string(treasure.entryCount), isClass ? "class" : "item", "id=" + std::to_string(entry->id),
	                   "weight=" + std::to_string(model::WeightOf(treasure, static_cast<size_t>(index), classic)) + "/" + std::to_string(model::Total(treasure, classic)),
	                   "nodrop=" + std::to_string(treasure.noDrop), "picks=" + std::to_string(treasure.picks), "flags=" + std::to_string(entry->flags) }));
	report::Count(isClass ? "treasure entry, a class" : "treasure entry, an item");
}

// The game makes nothing from an entry with this id and goes on with the next pick. NoDrop was rolled before this and the
// pick is used up, so the chance of every other item stays the same.
constexpr model::Entry Nothing { .startClassic = 0, .start = 0, .id = -1, .flags = 0, .unknown = {} };

// The weight of an item of this class, by the slider of its type.
auto ClassFactor(uint8_t kind, int id, const types::Values& values) -> double {
	const auto* base = At<BaseItemFn>(BaseItemAt)(kind, id);
	if (base == nullptr) return 1.0;
	const auto row = catalog::KindOf(clutter::CodeText(Get<uint32_t>(base, BaseCode)));
	return row ? types::Factor(values[*row]) : 1.0;
}

// The item of an armor stand or a weapon rack, with the type weights.
auto PickRackClass(const RackPick& rack, void* game, void* random, int level, int wanted, int unknown) -> int {
	const auto pick = reinterpret_cast<PickClassFn>(Context->exeBase + rack.picker);
	const auto once = [&] { return pick(game, random, level, wanted, unknown); };
	if (!DeclutterWorks || multiplier::RackInWork() == nullptr || wanted >= 0) return once();
	const auto values = app::ReadSettings().types;
	if (!types::Changes(values, rack.first, rack.last)) return once();

	const auto kind = static_cast<const uint8_t*>(game)[GameKind];
	thread_local std::mt19937              numbers { std::random_device {}() }; // not the numbers of the game
	std::uniform_real_distribution<double> unit(0.0, 1.0);
	const int chosen = types::Redraw(types::Picks, once, [&](int id) { return ClassFactor(kind, id, values); }, [&] { return unit(numbers); });
	const auto* base = chosen >= 0 ? At<BaseItemFn>(BaseItemAt)(kind, chosen) : nullptr;
	report::Line(Row({ "RACKPICK", rack.name, "class=" + std::to_string(chosen), base != nullptr ? clutter::CodeText(Get<uint32_t>(base, BaseCode)) : "none" }));
	report::Count(std::string("type weights, ") + rack.name + (chosen >= 0 ? " pick" : ", nothing"));
	if (chosen < 0) multiplier::RefuseRackItem();
	return chosen;
}

// Takes another entry of the same treasure class, with the type weights.
void Reweigh(SiteContext& site) {
	if (!DeclutterWorks) return; // it also says that the base items are known
	const auto values = app::ReadSettings().types;
	if (values == types::Values {}) return; // the pick of the game
	const auto* game     = reinterpret_cast<const uint8_t*>(site.r12);
	const auto* treasure = reinterpret_cast<const model::Treasure*>(site.r13);
	const auto* entry    = reinterpret_cast<const model::Entry*>(site.rbx);
	const auto  kind     = game[GameKind];
	const auto* tables   = At<TablesFn>(TablesAt)(kind);
	const auto* all      = Get<const model::Treasure*>(tables, Treasures);
	const auto  count    = Get<uint64_t>(tables, TreasureCount);
	const auto  row      = treasure - all;
	if (row < 0 || static_cast<uint64_t>(row) >= count) return;

	thread_local std::mt19937              random { std::random_device {}() }; // not the numbers of the game
	std::uniform_real_distribution<double> unit(0.0, 1.0);
	model::Weighting weighting({ all, static_cast<size_t>(count) }, kind == 1, [kind, &values](int id) { return ClassFactor(kind, id, values); });
	const auto       drawn = weighting.Draw(*treasure, unit(random));
	if (!drawn) return;
	const auto* other = *drawn != nullptr ? *drawn : &Nothing;
	if (other == entry) return;
	report::Line(Row({ "SWAP", "tc=" + std::to_string(row), "from=" + std::to_string(entry->id), "to=" + std::to_string(other->id), (other->flags & model::EntryIsClass) != 0 ? "class" : "item" }));
	report::Count("type weights, other entry");
	site.rbx = reinterpret_cast<uint64_t>(other);
}

void Declutter(SiteContext& site) {
	const auto* game  = reinterpret_cast<const uint8_t*>(site.r12);
	const auto* entry = reinterpret_cast<const model::Entry*>(site.rbx);
	if (!DeclutterWorks || (entry->flags & model::EntryIsClass) != 0 || entry->id < 0) return;
	if (multiplier::Blocking()) { // a breakable with the multiplier below 1x
		site.rbx = reinterpret_cast<uint64_t>(&Nothing);
		return;
	}
	const auto* base = At<BaseItemFn>(BaseItemAt)(game[GameKind], entry->id);
	if (base == nullptr) return;
	const auto code   = clutter::CodeText(Get<uint32_t>(base, BaseCode));
	const int  chance = app::KeepChance(code);
	if (chance >= clutter::Normal) return;

	thread_local std::mt19937          random { std::random_device {}() }; // not the numbers of the game
	std::uniform_int_distribution<int> percent(0, 99);
	const bool                         keep = percent(random) < chance;
	report::Line(Row({ "DECLUTTER", code, "class=" + std::to_string(entry->id), "chance=" + std::to_string(chance), keep ? "kept" : "removed" }));
	report::Count("declutter, " + code + (keep ? ", kept" : ", removed"));
	if (keep) return;
	site.rbx = reinterpret_cast<uint64_t>(&Nothing);
	app::CountRemoved();
}

void DescribeNoDrop(const SiteContext& site) {
	const auto* game   = reinterpret_cast<const uint8_t*>(site.r12);
	const auto* tables = At<TablesFn>(TablesAt)(game[GameKind]);
	report::Line(Row({ "NODROP", "tc=" + std::to_string(reinterpret_cast<const model::Treasure*>(site.r13) - Get<const model::Treasure*>(tables, Treasures)) }));
	report::Count("treasure entry, no drop");
}

void __cdecl OnGate(SiteContext* site, void* userData) noexcept {
	const auto kind   = static_cast<const Gate*>(userData)->kind;
	const int  tenths = app::OddsValue(kind);
	const int  range  = static_cast<int>(static_cast<uint32_t>(site->rbx));
	const int  wanted = kind == rarity::Broken ? rarity::Weaken(range, tenths) : rarity::Boost(range, tenths);
	if (wanted == range) return;
	site->rbx = static_cast<uint32_t>(wanted);
	report::Line(Row({ "ODDS", rarity::Keys[kind], "range=" + std::to_string(range), "used=" + std::to_string(wanted) }));
}

// Ethereal and sockets: the game also rolls them for items that are not drops.
void Reroll(SiteContext& site, rarity::Kind kind, int percent) {
	const int wanted = IsDrop ? app::OddsValue(kind) : percent;
	if (wanted == percent) return;
	thread_local std::mt19937                random { std::random_device {}() }; // not the numbers of the game
	std::uniform_real_distribution<double>   unit(0.0, 1.0);
	const int                                roll = static_cast<int>(static_cast<uint32_t>(site.rax));
	const int                                used = rarity::Reroll(roll, percent, wanted, unit(random));
	site.rax                                      = static_cast<uint32_t>(used);
	report::Line(Row({ "ODDS", rarity::Keys[kind], "roll=" + std::to_string(roll), "used=" + std::to_string(used) }));
	report::Count(std::string(rarity::Keys[kind]) + (used < percent ? ", yes" : ", no"));
}

void __cdecl OnBaseRange(SiteContext* site, void*) noexcept {
	if (app::OddsValue(rarity::Broken) < rarity::Always) return;
	site->rax = 0;
	site->rbx = 0xFF'FFFF; // the game makes a huge range of this, and the roll for a base item fails
}

void __cdecl OnSocketRoll(SiteContext* site, void*) noexcept { Reroll(*site, rarity::Sockets, rarity::SocketPercent); }
void __cdecl OnEtherealRoll(SiteContext* site, void*) noexcept { Reroll(*site, rarity::Ethereal, rarity::EtherealPercent); }

// A wrong offset must not stop the game. These have no objects, because __try does not permit that.
void SafeAffix(const uint8_t* item, uint32_t id, Pool pool, int autoGroup, bool spawnable, int wanted, const char* maker) noexcept {
	static bool broken = false;
	if (broken || item == nullptr || id == 0) return;
	__try {
		DescribeAffix(item, id, pool, autoGroup, spawnable, wanted, maker);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		broken = true;
		Context->LogError("Drop Tweaks could not read an affix, so it does not log them until the next start.");
	}
}

auto __fastcall OnPickAffix(uint8_t* item, int spawnable, int mustTake, int apply, int prefix, int wanted) noexcept -> uint32_t {
	const auto id = NextPickAffix(item, spawnable, mustTake, apply, prefix, wanted);
	SafeAffix(item, id, prefix != 0 ? Pool::Prefix : Pool::Suffix, 0, spawnable != 0, wanted, "normal");
	return id;
}

auto __fastcall OnPickAuto(uint8_t* item, int spawnable, int mustTake, int apply, int prefix, int wanted, int group) noexcept -> uint32_t {
	const auto id = NextPickAuto(item, spawnable, mustTake, apply, prefix, wanted, group);
	SafeAffix(item, id, group != 0 ? Pool::Auto : prefix != 0 ? Pool::Prefix : Pool::Suffix, group, spawnable != 0, wanted, "auto");
	return id;
}

auto __fastcall OnPickQuality(void* game, void* unit, void* player, int itemLevel, int classId, const uint16_t* bonus) noexcept -> int {
	int quality = NextPickQuality(game, unit, player, itemLevel, classId, bonus);
	// A treasure class can make a rarity certain, such as magic for champions. The game then does not roll, so no gate can
	// say never. Items that only exist as magic, such as rings and charms, stay as they are.
	if (bonus != nullptr && rarity::IsNever(app::ReadSettings().odds, quality)) {
		std::array<uint16_t, 4> open { bonus[0], bonus[1], bonus[2], bonus[3] };
		if (rarity::DropCertain(open)) {
			report::Line(Row({ "ODDS", "certain", "quality=" + std::to_string(quality), "rolled again" }));
			quality = NextPickQuality(game, unit, player, itemLevel, classId, open.data());
		}
	}
	std::string bonuses;
	for (int i = 0; bonus != nullptr && i < 4; ++i) bonuses += (i == 0 ? "" : ",") + std::to_string(bonus[i]);
	report::Line(Row({ "QUALITY", "class=" + std::to_string(classId), "ilvl=" + std::to_string(itemLevel), "quality=" + std::to_string(quality), "bonus=" + bonuses }));
	report::Count("quality " + std::to_string(quality));
	return quality;
}

auto __fastcall OnContainerDrop(void** operate, int32_t mode) noexcept -> int64_t {
	return multiplier::ContainerDrop(NextContainerDrop, operate, mode);
}

auto __fastcall OnArmorStand(void** block) noexcept -> int { return multiplier::RackOperate(NextArmorStand, block); }
auto __fastcall OnWeaponRack(void** block) noexcept -> int { return multiplier::RackOperate(NextWeaponRack, block); }

auto __fastcall OnRackArmor(void* game, void* room, const void* position, int32_t unknown1, int32_t unknown2, void* unknown3) noexcept -> void* {
	return multiplier::RackItem(NextRackArmor, game, room, position, unknown1, unknown2, unknown3);
}

auto __fastcall OnRackWeapon(void* game, void* room, const void* position, int32_t unknown1, int32_t unknown2, void* unknown3) noexcept -> void* {
	return multiplier::RackItem(NextRackWeapon, game, room, position, unknown1, unknown2, unknown3);
}

auto __fastcall OnPickArmor(void* game, void* random, int level, int wanted, int unknown) noexcept -> int {
	return PickRackClass(ArmorPick, game, random, level, wanted, unknown);
}

auto __fastcall OnPickWeapon(void* game, void* random, int level, int wanted, int unknown) noexcept -> int {
	return PickRackClass(WeaponPick, game, random, level, wanted, unknown);
}

// D2RLoader catches a fault in these and then does not call them again.
void __cdecl OnEntry(SiteContext* site, void*) noexcept {
	Reweigh(*site);
	DescribeEntry(*site); // the entry that the game goes on with
	Declutter(*site);
}
void __cdecl OnNoDrop(SiteContext* site, void*) noexcept { DescribeNoDrop(*site); }

void __cdecl OnRareAffix(SiteContext* site, void* pool) noexcept {
	const auto wanted = *reinterpret_cast<const int*>(site->rsp + 0x28); // still there from the call before
	SafeAffix(reinterpret_cast<const uint8_t*>(site->rdi), static_cast<uint32_t>(site->rax), pool != nullptr ? Pool::Prefix : Pool::Suffix, 0, true, wanted, "rare");
}

auto Fits(const Address& address) -> bool { return D2RL::CheckExpectedBytesOrCallThrough(Context, address.rva, address.code.data(), static_cast<uint32_t>(address.code.size())); }

void Refused(const char* what, D2RL::Mutations::Result result, const D2RL::Mutations::CommitResult& commit) {
	Context->LogWarn((std::string("Drop Tweaks cannot see ") + what + ": result " + std::to_string(static_cast<uint32_t>(result)) + ", reason " + std::to_string(static_cast<uint32_t>(commit.failureReason)) + ".").c_str());
}

// Each hook has its own transaction, so that one that does not fit does not stop the others.
template <typename Function>
void Wrap(const D2RL::MutationService& mutations, const D2RL::DiagnosticsService* diagnostics, const char* what, const Address& address, std::type_identity_t<Function> wrapper, Function& next) {
	using namespace D2RL::Mutations;
	if (diagnostics != nullptr) {
		D2RL::Diagnostics::FunctionInfo info { .structSize = D2RL::Diagnostics::FunctionInfoSize };
		if (diagnostics->getFunctionInfo(Context, address.rva, &info) == D2RL::Diagnostics::Result::Success) {
			Context->LogInfo((std::string("Drop Tweaks: ") + what + " is a function of kind " + std::to_string(static_cast<uint32_t>(info.kind)) + ".").c_str());
		}
	}
	CommitResult      commit { .structSize = CommitResultSize };
	TransactionHandle transaction = InvalidTransactionHandle;
	if (!Fits(address)) return Refused(what, Result::ExpectedBytesMismatch, commit);
	if (const auto result = mutations.beginTransaction(Context, &transaction); result != Result::Success) return Refused(what, result, commit);
	const FunctionWrapRequest request { .structSize = FunctionWrapRequestSize, .functionRva = address.rva, .wrapper = reinterpret_cast<void*>(wrapper) };
	OperationHandle           operation = InvalidOperationHandle;
	auto                      result    = mutations.stageFunctionWrap(Context, transaction, &request, &operation);
	// The game can call the wrapper as soon as the commit is done, but no game runs while the plugins load.
	if (result == Result::Success) result = mutations.commit(Context, transaction, &commit);
	if (result != Result::Success) {
		Refused(what, result, commit);
		(void)mutations.cancelTransaction(Context, transaction);
		return;
	}
	void* original = nullptr;
	result         = mutations.getFunctionWrapNext(Context, transaction, operation, &original);
	if (result != Result::Success || original == nullptr) {
		Refused(what, result, commit);
		(void)mutations.revertTransaction(Context, transaction);
		return;
	}
	next = reinterpret_cast<Function>(original);
}

template <size_t Size>
auto Watch(const D2RL::MutationService& mutations, const char* what, uint64_t rva, const uint8_t (&code)[Size], D2RL::Mutations::SiteHookCallback callback, void* userData = nullptr) -> bool {
	using namespace D2RL::Mutations;
	CommitResult      commit { .structSize = CommitResultSize };
	TransactionHandle transaction = InvalidTransactionHandle;
	if (const auto result = mutations.beginTransaction(Context, &transaction); result != Result::Success) {
		Refused(what, result, commit);
		return false;
	}
	const SiteHookRequest request { .structSize = SiteHookRequestSize, .rva = rva, .expectedBytes = code, .expectedSize = static_cast<uint32_t>(Size), .callback = callback, .userData = userData };
	OperationHandle       operation = InvalidOperationHandle;
	auto                  result    = mutations.stageSiteHook(Context, transaction, &request, &operation);
	if (result == Result::Success) result = mutations.commit(Context, transaction, &commit);
	if (result == Result::Success) return true;
	Refused(what, result, commit);
	(void)mutations.cancelTransaction(Context, transaction);
	return false;
}

// Points one call of the game at a function of the plugin.
void Redirect(const D2RL::MutationService& mutations, const char* what, const RackPick& rack, PickClassFn target) {
	using namespace D2RL::Mutations;
	CommitResult      commit { .structSize = CommitResultSize };
	TransactionHandle transaction = InvalidTransactionHandle;
	if (const auto result = mutations.beginTransaction(Context, &transaction); result != Result::Success) return Refused(what, result, commit);
	const Rel32PatchRequest request {
		.structSize   = Rel32PatchRequestSize,
		.rva          = rack.site,
		.expected     = rack.code,
		.expectedSize = sizeof(rack.code),
		.kind         = D2RL::Rel32PatchKind::Call,
		.targetRva    = reinterpret_cast<uint64_t>(target) - Context->exeBase,
		.size         = sizeof(rack.code),
	};
	OperationHandle operation = InvalidOperationHandle;
	auto            result    = mutations.stageRel32Patch(Context, transaction, &request, &operation);
	if (result == Result::Success) result = mutations.commit(Context, transaction, &commit);
	if (result == Result::Success) return;
	Refused(what, result, commit);
	(void)mutations.cancelTransaction(Context, transaction);
}

// These do not depend on the tables, so each works alone.
void WatchRolls(const D2RL::MutationService& mutations) {
	RarityWorks = true;
	for (auto& gate : Gates) {
		const uint8_t(&code)[5] = reinterpret_cast<const uint8_t(&)[5]>(gate.code);
		if (!D2RL::CheckExpectedBytesOrCallThrough(Context, gate.rva, gate.code, sizeof(gate.code)) || !Watch(mutations, rarity::Keys[gate.kind], gate.rva, code, OnGate, &gate)) RarityWorks = false;
	}
	if (!Watch(mutations, "items that are always broken", BaseRangeRva, BaseRangeCode, OnBaseRange)) RarityWorks = false;
	if (!Watch(mutations, "sockets", SocketRva, SocketCode, OnSocketRoll)) RarityWorks = false;
	if (!Watch(mutations, "ethereal items", EtherealRva, EtherealCode, OnEtherealRoll)) RarityWorks = false;
	if (!RarityWorks) Context->LogWarn("Drop Tweaks cannot change all rarity rolls in this version of the game.");
}

}

void SetSource(const char* source, bool isDrop) {
	Source = source;
	IsDrop = isDrop;
}

auto RollQuality(void* game, void* unit, void* player, int itemLevel, int classId) -> int {
	if (NextPickQuality == nullptr) return 0;
	const uint16_t none[4] {};
	return OnPickQuality(game, unit, player, itemLevel, classId, none);
}

auto CanDeclutter() -> bool { return DeclutterWorks; }

auto CanChangeRarity() -> bool { return RarityWorks; }

auto CanChangeTypes() -> bool { return DeclutterWorks && catalog::Ready(); }

void Register(const D2RL::PluginContext* context, const D2RL::MutationService& mutations, const D2RL::DiagnosticsService* diagnostics) {
	Context = context;
	WatchRolls(mutations);
	Wrap(mutations, diagnostics, "the quality", PickQualityAt, &OnPickQuality, NextPickQuality);
	Wrap(mutations, diagnostics, "drops of breakables", ContainerDropAt, &OnContainerDrop, NextContainerDrop);
	Wrap(mutations, diagnostics, "armor stands", ArmorStandAt, &OnArmorStand, NextArmorStand);
	Wrap(mutations, diagnostics, "weapon racks", WeaponRackAt, &OnWeaponRack, NextWeaponRack);
	Wrap(mutations, diagnostics, "items of armor stands", RackArmorAt, &OnRackArmor, NextRackArmor);
	Wrap(mutations, diagnostics, "items of weapon racks", RackWeaponAt, &OnRackWeapon, NextRackWeapon);

	if (!Fits(TablesAt)) {
		context->LogWarn("Drop Tweaks does not know the tables of this version of the game, so it does not log treasure classes and affixes.");
		return;
	}
	DeclutterWorks = Watch(mutations, "treasure entries", EntryRva, EntryCode, OnEntry) && Fits(BaseItemAt);
	if (!DeclutterWorks) context->LogWarn("Drop Tweaks cannot remove clutter in this version of the game.");
	(void)Watch(mutations, "no drop", NoDropRva, NoDropCode, OnNoDrop);
	Redirect(mutations, "the item pick of armor stands", ArmorPick, &OnPickArmor);
	Redirect(mutations, "the item pick of weapon racks", WeaponPick, &OnPickWeapon);

	for (const auto& address : { BaseItemAt, TypesFitAt, PrefixAt, SuffixAt, ItemClassAt }) {
		if (Fits(address)) continue;
		context->LogWarn("Drop Tweaks does not know the affix functions of this version of the game, so it does not log affixes.");
		return;
	}
	Wrap(mutations, diagnostics, "affixes", PickAffixAt, &OnPickAffix, NextPickAffix);
	Wrap(mutations, diagnostics, "automatic affixes", PickAutoAt, &OnPickAuto, NextPickAuto);
	(void)Watch(mutations, "suffixes of rare items", RareSuffixRva, RareSuffixCode, OnRareAffix);
	(void)Watch(mutations, "prefixes of rare items", RarePrefixRva, RarePrefixCode, OnRareAffix, &Context);
}

}
