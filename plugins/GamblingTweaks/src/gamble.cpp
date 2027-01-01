// How a gamble works on build 95032 (tested 2026-12-31):
//   - The game makes the items when it fills the screen, and a new one when a bought slot restocks. The buyer gets
//     the item that was on the screen. So rarity and item level act on every generation with the source Gamble.
//   - Buying and restocking read the gamble pool again. A changed pool must stay while its items are on the screen,
//     so it changes only when the screen is filled again, before the game reads it.
//   - Every gambled item rolls to become exceptional or elite. Jewels and charms have no such versions, so while
//     they are in the pool each one is its own exceptional and elite version.
//   - The events have no player, so the local player is used.
#include "gamble.hpp"

#include "app.hpp"
#include "tooltip.hpp"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace gamble {

namespace {

namespace DT = D2RL::DataTables;
namespace II = D2RL::ItemInteractions;
namespace IT = D2RL::Items;
namespace IV = D2RL::Inventory;

const D2RL::PluginContext* Context = nullptr;

constexpr uint32_t LevelStat     = 12;
constexpr uint32_t MagicFindStat = 80;
constexpr uint32_t SocketStat    = 194;

auto Random(uint32_t range) -> uint32_t {
	thread_local std::mt19937 generator { std::random_device {}() }; // not the numbers of the game
	return std::uniform_int_distribution<uint32_t>(0, range - 1)(generator);
}

auto CodeText(uint32_t code) -> std::string {
	std::string text(reinterpret_cast<const char*>(&code), 4);
	while (!text.empty() && (text.back() == ' ' || text.back() == '\0')) text.pop_back();
	return text;
}

auto ReadStat(D2RL::UnitHandle unit, uint32_t stat, D2RL::Stats::ValueKind kind) -> std::optional<int32_t> {
	int32_t value = 0;
	if (app::Stats->readStat(Context, unit, stat, 0, kind, &value) != D2RL::Stats::Result::Success) return std::nullopt;
	return value;
}

auto LocalPlayer() -> std::optional<D2RL::UnitHandle> {
	D2RL::UnitHandle player = D2RL::InvalidUnitHandle;
	if (app::Units->getLocalPlayer(Context, &player) != D2RL::Units::Result::Success) return std::nullopt;
	return player;
}

// ---- rarity and item level ----

std::string MadeCode; // the code of the gambled item that is being made. Game thread only

std::vector<uint32_t> Rolled; // the classes of the gambled items since the screen fill started. Game thread only

auto MagicFindFactors() -> odds::Factors {
	odds::Factors factors;
	if (app::Rules == nullptr) return factors;
	const auto read = [](D2RL::GameRules::Rule rule, int& factor) {
		int32_t value = 0;
		if (app::Rules->getGameRule(Context, rule, &value) == D2RL::GameRules::Result::Success) factor = value;
	};
	read(D2RL::GameRules::Rule::MagicFindUniqueFactor, factors.unique);
	read(D2RL::GameRules::Rule::MagicFindSetFactor, factors.set);
	read(D2RL::GameRules::Rule::MagicFindRareFactor, factors.rare);
	return factors;
}

void __cdecl OnGenerate(const D2RL::PluginContext*, II::ItemGenerationEvent* event, void*) noexcept {
	if (event->source != II::ItemSource::Gamble) return;
	if (Rolled.size() < 200) Rolled.push_back(event->classId);
	MadeCode       = CodeText(event->code);
	const auto cfg = app::ReadSettings();
	const bool charm = cfg.eventCharms && settings::IsEventCharm(CodeText(event->code));
	if (cfg.KeepsQuality() && cfg.KeepsItemLevel() && !charm) return;
	const auto player = LocalPlayer();

	if (!cfg.KeepsItemLevel() && player) {
		if (const auto level = ReadStat(*player, LevelStat, D2RL::Stats::ValueKind::Base)) {
			event->itemLevel = static_cast<uint32_t>(odds::ItemLevel(*level, cfg.minOffset, cfg.maxOffset, Random(1000)));
		}
	}
	// A charm that can be an event charm needs its quality now, to know its level.
	const bool eventCharm = charm && event->itemLevel >= settings::TopItemLevel;
	if (!cfg.KeepsQuality() || eventCharm) {
		auto chances = cfg.chances;
		if (cfg.magicFind && player) {
			chances = odds::WithMagicFind(chances, ReadStat(*player, MagicFindStat, D2RL::Stats::ValueKind::Effective).value_or(0), MagicFindFactors());
		}
		int quality = odds::Pick(chances, static_cast<int>(Random(odds::Certain)));
		if (quality == odds::Rare && settings::IsCharm(CodeText(event->code))) quality = odds::Magic; // there are no rare charms
		event->quality = static_cast<IT::Quality>(quality);
		if (eventCharm && quality == odds::Unique) {
			event->itemLevel = settings::EventCharmLevel;
			app::Log("charm: a unique %s at item level %d", CodeText(event->code).c_str(), settings::EventCharmLevel);
		}
	}
}

// ---- price ----

void __cdecl OnPrice(const D2RL::PluginContext*, II::VendorPriceEvent* event, void*) noexcept {
	if (event->kind != II::VendorPriceKind::Gamble) return;
	const auto cfg = app::ReadSettings();
	if (cfg.KeepsPrice()) return;
	IT::ItemInfo info {};
	info.structSize = IT::ItemInfoSize;
	if (app::Items->getItemInfoForUnit(Context, event->item, &info) != IT::Result::Success) return;
	const auto code    = CodeText(info.code);
	const int  percent = settings::IsJewelry(code) ? cfg.jewelryPrice : cfg.equipmentPrice;
	const auto level   = ReadStat(event->player, LevelStat, D2RL::Stats::ValueKind::Base).value_or(1);
	event->price       = odds::Price(event->price, percent, odds::LevelPercent(level, cfg.firstPrice, cfg.lastPrice));
}

// ---- sockets ----

// The screen items cannot be edited, so a gambled item gets its sockets when it is in the inventory.
std::vector<D2RL::UnitHandle> Waiting; // gambled items that did not arrive yet. Game thread only
bool                          ScanQueued = false;
constexpr size_t              MostWaiting = 2000;

struct Found {
	std::vector<IT::ItemInfo> items;
};

auto __cdecl OnItem(const D2RL::PluginContext*, const IT::ItemInfo* item, void* userData) noexcept -> IV::IterationAction {
	static_cast<Found*>(userData)->items.push_back(*item);
	return IV::IterationAction::Continue;
}

void AddSockets(D2RL::PlayerHandle player, const IT::ItemInfo& item, const settings::Values& cfg) {
	if (ReadStat(item.unit, SocketStat, D2RL::Stats::ValueKind::Base).value_or(0) > 0) return; // from an affix
	if (static_cast<int>(Random(100)) >= cfg.socketChance) return;
	IT::ItemEdit edit {};
	edit.structSize = IT::ItemEditSize;
	edit.fields     = IT::EditFieldBit(IT::EditField::Sockets);
	// The game limits the number by item and quality, and a ring refuses every number. Drawing again below a refused
	// number gives each number the item can have the same chance.
	for (uint32_t count = 1 + Random(settings::MaxSockets); count > 0; count = count > 1 ? 1 + Random(count - 1) : 0) {
		edit.socketCount  = count;
		const auto result = app::Items->editItem(Context, player, item.handle, &edit);
		if (result == IT::Result::Success) return app::Log("sockets: %u on %s", count, CodeText(item.code).c_str());
		if (result != IT::Result::Unsupported && result != IT::Result::InvalidArgument) return app::Log("sockets: %s refused (%u)", CodeText(item.code).c_str(), static_cast<unsigned>(result));
	}
}

// ---- unbought uniques ----

auto SafeCopy(void* to, const void* from, size_t size) -> bool;

// The game records a unique when it makes it, also for an item on the gamble screen, and then makes no second one.
// The record is taken back if the screen is filled again and the player did not get the item: for the event charms,
// and for every unique with the setting.
constexpr size_t GameUniques = 0x3638; // a bit for each row of UniqueItems (build 95032)
constexpr size_t UniqueBytes = 512;

struct Offer {
	uint8_t*    game = nullptr;
	size_t      byte = 0;
	uint8_t     bit  = 0;
	std::string code;
	int         owned = 0; // unique items of that code the player had
};
std::vector<Offer> Offers; // game thread only

// The unique items of a code that the player has anywhere. Nothing if they cannot be read.
auto CountUniques(const std::string& code) -> std::optional<int> {
	const auto         unit = LocalPlayer();
	D2RL::PlayerHandle player {};
	if (!unit || app::Units->toPlayerHandle(Context, *unit, &player) != D2RL::Units::Result::Success) return std::nullopt;
	IV::ItemFilter filter {};
	filter.structSize    = IV::ItemFilterSize;
	filter.containerMask = IT::AllItemContainers & ~IT::ContainerBit(IT::ItemContainer::Ground);
	Found found;
	if (app::Inventory->forEachInventoryItem(Context, player, &filter, OnItem, &found) != IV::Result::Success) return std::nullopt;
	return static_cast<int>(std::count_if(found.items.begin(), found.items.end(), [&code](const IT::ItemInfo& item) {
		return item.quality == IT::Quality::Unique && CodeText(item.code) == code;
	}));
}

// A unique that arrived was bought: its record stays.
void KeepBought() {
	std::erase_if(Offers, [](const Offer& offer) {
		const auto owned = CountUniques(offer.code);
		if (!owned || *owned <= offer.owned) return false;
		app::Log("unique: the %s was bought", offer.code.c_str());
		return true;
	});
}

// Before the screen is filled again: the uniques that are still unbought can be made again.
void ReleaseOffers(const uint8_t* game) {
	KeepBought();
	for (const auto& offer : Offers) {
		uint8_t now = 0;
		if (offer.game != game || !SafeCopy(&now, offer.game + GameUniques + offer.byte, 1) || (now & offer.bit) == 0) continue;
		now = static_cast<uint8_t>(now & ~offer.bit);
		if (SafeCopy(offer.game + GameUniques + offer.byte, &now, 1)) app::Log("unique: the %s was not bought, so it can drop again", offer.code.c_str());
	}
	Offers.clear();
}

void __cdecl ScanInventory(const D2RL::PluginContext*, void*) noexcept {
	ScanQueued = false;
	KeepBought();
	const auto unit = LocalPlayer();
	if (!unit || Waiting.empty()) return;
	D2RL::PlayerHandle player {};
	if (app::Units->toPlayerHandle(Context, *unit, &player) != D2RL::Units::Result::Success) return app::Log("sockets: no player handle");
	IV::ItemFilter filter {};
	filter.structSize    = IV::ItemFilterSize;
	filter.containerMask = IT::ContainerBit(IT::ItemContainer::Inventory) | IT::ContainerBit(IT::ItemContainer::Cursor);
	Found found;
	if (app::Inventory->forEachInventoryItem(Context, player, &filter, OnItem, &found) != IV::Result::Success) return app::Log("sockets: cannot read the inventory");
	const auto cfg = app::ReadSettings();
	for (const auto& item : found.items) {
		const auto waiting = std::find(Waiting.begin(), Waiting.end(), item.unit);
		if (waiting == Waiting.end()) continue;
		Waiting.erase(waiting);
		app::Log("bought: %s, quality %u (settings %s and %s)", CodeText(item.code).c_str(), static_cast<unsigned>(item.quality),
		    settings::FormatTimes(cfg.exceptionalTenths).c_str(), settings::FormatTimes(cfg.eliteTenths).c_str());
		if (cfg.socketChance > 0) AddSockets(player, item, cfg);
	}
}

void QueueScan() {
	if (ScanQueued || Waiting.empty()) return;
	ScanQueued = app::Threads->runOnGameThreadAfter(Context, 10, ScanInventory, nullptr) == D2RL::Threads::Result::Success;
}

void __cdecl OnChange(const D2RL::PluginContext*, const II::ItemChangeEvent* event, void*) noexcept {
	if (event->kind == II::ItemChangeKind::Created) {
		if (event->source != II::ItemSource::Gamble) return;
		if (Waiting.size() >= MostWaiting) Waiting.erase(Waiting.begin());
		Waiting.push_back(event->item);
		QueueScan(); // a restock: the item before it was just bought
		return;
	}
	const auto waiting = std::find(Waiting.begin(), Waiting.end(), event->item);
	if (waiting == Waiting.end()) return;
	if (event->kind == II::ItemChangeKind::Destroyed) Waiting.erase(waiting);
	else QueueScan();
}

// ---- pool ----

// The addresses of the workspace CLAUDE.md, for build 95032.
constexpr uint64_t TablesRva = 0x300A90; // data tables of a game kind
constexpr uint8_t  TablesCode[] { 0x48, 0x83, 0xEC, 0x28, 0x0F, 0xB6, 0xC1, 0x48, 0x89, 0x44, 0x24, 0x38, 0x48, 0x83, 0xF8, 0x04 };
constexpr uint64_t FillRva = 0x541880; // fills the gamble screen
constexpr uint8_t  FillCode[] { 0x40, 0x56, 0x41, 0x54, 0x41, 0x55 };
constexpr uint64_t ItemByCodeRva = 0x314070; // (kind, code, class out) -> the Items row
constexpr uint8_t  ItemByCodeCode[] { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x49 };
constexpr uint64_t DifficultyRva = 0x300830; // (kind, difficulty) -> the DifficultyLevels row
constexpr uint8_t  DifficultyCode[] { 0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0xB6, 0xC1, 0x8B, 0xF2, 0x48, 0x89, 0x44 };
// The game makes every gambled item through one jump, which D2RLoader can replace. These are the calls of it: one
// when the screen is filled, two when a bought slot restocks.
constexpr uint64_t MakeRva = 0x3E2CF9E; // item(game, second, class, item level, random)
constexpr uint8_t  MakeCode[] { 0xFF, 0x25, 0x84, 0xED, 0xFF, 0xFF };
struct MakeCall {
	uint64_t rva;
	uint8_t  code[5];
};
constexpr MakeCall MakeCalls[] {
	{ 0x541A4C, { 0xE8, 0x4D, 0xB5, 0x8E, 0x03 } },
	{ 0x53EB40, { 0xE8, 0x59, 0xE4, 0x8E, 0x03 } },
	{ 0x53EBDF, { 0xE8, 0xBA, 0xE3, 0x8E, 0x03 } },
};
constexpr uint64_t BaseItemRva = 0x314110; // the Items row of a game kind and class
constexpr uint8_t  BaseItemCode[] { 0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xFA, 0xE8, 0x73, 0xC9, 0xFE, 0xFF, 0x3B, 0xB8, 0xA8 };
using TablesFn = uint8_t*(__fastcall*)(uint8_t);
using BaseItemFn = uint8_t*(__fastcall*)(uint8_t, int);
using FillFn     = void(__fastcall*)(uint8_t*, int64_t, void*);
FillFn NextFill     = nullptr;
bool   VersionsWork = false; // jewels and charms can be added

constexpr size_t GameKind   = 0x106;
// The game kinds are numbered as the data banks are: 1 Classic, 2 Lord of Destruction, 3 Reign of the Warlock.
auto BankOf(uint8_t kind) -> DT::Bank { return static_cast<DT::Bank>(kind); }
constexpr size_t PoolVector = 0x16B8; // pointer, size, capacity
constexpr size_t PoolLimits = 0x16D0; // uint32[100]
constexpr size_t ItemRow    = 0x1C0;
constexpr size_t ItemCode   = 0x80;
constexpr size_t ItemLevel  = 0x10D;
constexpr size_t ItemType   = 0x12E; // int16, a row of ItemTypes

struct Change {
	uint8_t*             tables = nullptr; // the ones with our pool in them
	uint64_t             vector[3] {};     // the game's
	uint32_t             limits[100] {};
	std::vector<int32_t> pool;
};
Change Patch;

// Bytes of an Items row that we changed, to put back.
struct Edited {
	uint8_t* at = nullptr;
	uint32_t before = 0, after = 0;
};
std::vector<Edited> RowEdits;

// No objects in these, because __try does not permit that.
auto SafeCopy(void* to, const void* from, size_t size) -> bool {
	__try {
		std::memcpy(to, from, size);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

void RestoreRows() {
	for (const auto& edit : RowEdits) {
		uint32_t now = 0;
		if (SafeCopy(&now, edit.at, sizeof(now)) && now == edit.after) SafeCopy(edit.at, &edit.before, sizeof(edit.before));
	}
	RowEdits.clear();
}

void RestorePool() {
	RestoreRows();
	if (Patch.tables == nullptr) return;
	uint64_t pointer = 0;
	if (SafeCopy(&pointer, Patch.tables + PoolVector, sizeof(pointer)) && pointer == reinterpret_cast<uint64_t>(Patch.pool.data())) {
		std::memcpy(Patch.tables + PoolVector, Patch.vector, sizeof(Patch.vector));
		std::memcpy(Patch.tables + PoolLimits, Patch.limits, sizeof(Patch.limits));
	}
	Patch.tables = nullptr;
}

auto Table(DT::Bank bank, DT::TableId id) -> std::optional<DT::TableView> {
	DT::TableView view {};
	view.structSize = DT::TableViewSize;
	if (app::Tables->getTable(Context, bank, id, &view) != DT::Result::Success || view.rows == nullptr) return std::nullopt;
	return view;
}

struct TypeRow {
	std::string code;
	int         equiv1 = 0, equiv2 = 0;
};

auto ReadTypes(DT::Bank bank) -> std::vector<TypeRow> {
	std::vector<TypeRow> types;
	const auto             table = Table(bank, DT::TableId::ItemTypes);
	if (!table) return types;
	types.resize(table->rowCount);
	const auto column = [](const char* name, const char* other) -> std::optional<DT::ColumnInfo> {
		DT::ColumnInfo info {};
		info.structSize = DT::ColumnInfoSize;
		if (app::Tables->getColumnInfo(Context, DT::TableId::ItemTypes, name, &info) == DT::Result::Success) return info;
		if (app::Tables->getColumnInfo(Context, DT::TableId::ItemTypes, other, &info) == DT::Result::Success) return info;
		return std::nullopt;
	};
	const auto code = column("code", "Code"), equiv1 = column("equiv1", "Equiv1"), equiv2 = column("equiv2", "Equiv2");
	if (!code || !equiv1 || !equiv2) return {};
	for (uint32_t i = 0; i < table->rowCount; ++i) {
		DT::RowView row {};
		row.structSize = DT::RowViewSize;
		if (app::Tables->getRow(Context, bank, DT::TableId::ItemTypes, i, &row) != DT::Result::Success) continue;
		const auto read = [&row](const DT::ColumnInfo& info) {
			DT::ColumnValue value {};
			value.structSize = DT::ColumnValueSize;
			value.type       = info.type;
			(void)app::Tables->readColumn(Context, &row, &info, &value);
			return value;
		};
		types[i] = { CodeText(read(*code).code), static_cast<int>(read(*equiv1).integer), static_cast<int>(read(*equiv2).integer) };
	}
	return types;
}

// True if the type is the wanted one, or a part of it.
auto IsType(const std::vector<TypeRow>& types, int type, const std::string& wanted, int depth = 0) -> bool {
	if (type <= 0 || static_cast<size_t>(type) >= types.size() || depth > 8) return false;
	const auto& entry = types[static_cast<size_t>(type)];
	return entry.code == wanted || IsType(types, entry.equiv1, wanted, depth + 1) || IsType(types, entry.equiv2, wanted, depth + 1);
}

// Where a row has its exceptional version: found with the wand, whose versions are known. The normal version is
// before it and the elite one after it. 0 = not found. "code" reads the code at an offset of the wand's row.
template <class Code> auto UberOffset(const Code& code) -> size_t {
	for (size_t offset = 4; offset + 8 <= ItemRow; offset += 4) {
		if (code(offset) == "9wn" && code(offset - 4) == "wnd" && code(offset + 4) == "7wn") return offset;
	}
	return 0;
}

// The items that the settings add, without the ones that the pool has.
struct Additions {
	std::vector<odds::PoolItem> items;
	std::vector<uint32_t>       versionless; // rows of the jewels and charms among them
	size_t                      uber = 0;    // where a row has the code of its exceptional version
	size_t                      price = 0;   // where it has its gambling price, 0 = not found
	uint32_t                    ringPrice = 0;
	int                         jewel = -1;  // the row of the jewel, if it is added
};

auto FindAdditions(DT::Bank bank, const settings::Values& cfg, const std::vector<int32_t>& pool) -> Additions {
	Additions  out;
	const auto items = Table(bank, DT::TableId::Items);
	if (!items || items->rowSize != ItemRow) return {};
	std::vector<uint8_t> rows(size_t { items->rowCount } * ItemRow);
	if (!SafeCopy(rows.data(), items->rows, rows.size())) return {};
	const auto code = [&rows](uint32_t row, size_t offset) {
		uint32_t value = 0;
		std::memcpy(&value, rows.data() + row * ItemRow + offset, sizeof(value));
		return CodeText(value);
	};
	std::unordered_map<std::string, uint32_t> byCode;
	for (uint32_t i = 0; i < items->rowCount; ++i) byCode.try_emplace(code(i, ItemCode), i);

	size_t uber = 0;
	if (const auto wand = byCode.find("wnd"); wand != byCode.end()) uber = UberOffset([&](size_t offset) { return code(wand->second, offset); });
	if (uber == 0) {
		app::Log("pool: the item rows are not as expected, so nothing is added");
		return {};
	}
	// Gambling an item without a normal, exceptional and elite version crashes the game.
	const auto isBase = [&](uint32_t row) {
		const auto own = code(row, ItemCode);
		return !own.empty() && code(row, uber - 4) == own && code(row, uber) != own && byCode.contains(code(row, uber)) && byCode.contains(code(row, uber + 4));
	};
	// Jewels and charms are not in a game without the expansion.
	const bool versions = VersionsWork && bank != DT::Bank::Classic;
	const auto canAdd   = [&](uint32_t row) { return isBase(row) || (versions && settings::IsVersionless(code(row, ItemCode))); };
	const auto level    = [&rows](uint32_t row) { return static_cast<int>(rows[row * ItemRow + ItemLevel]); };

	std::vector<bool> wanted(items->rowCount, false);
	const auto        types = ReadTypes(bank);
	for (size_t g = 0; g < settings::Groups.size(); ++g) {
		if (!cfg.groups[g]) continue;
		int matches = 0;
		for (const char* typeCode : settings::Groups[g].types) {
			if (typeCode == nullptr) continue;
			for (uint32_t i = 0; i < items->rowCount; ++i) {
				int16_t type = 0;
				std::memcpy(&type, rows.data() + i * ItemRow + ItemType, sizeof(type));
				if (IsType(types, type, typeCode) && isBase(i)) {
					wanted[i] = true;
					++matches;
				}
			}
		}
		for (const char* itemCode : settings::Groups[g].codes) {
			if (itemCode == nullptr) continue;
			const auto found = byCode.find(itemCode);
			if (found != byCode.end() && canAdd(found->second)) {
				wanted[found->second] = true;
				++matches;
			}
		}
		app::Log("pool: %s has %d items", settings::Groups[g].key, matches);
	}
	for (const auto& extra : cfg.codes) {
		const auto found = byCode.find(extra);
		if (found != byCode.end() && canAdd(found->second)) wanted[found->second] = true;
		else app::Log("pool: %s is not added, it has no normal, exceptional and elite version", extra.c_str());
	}
	for (const auto row : pool) {
		if (row >= 0 && static_cast<uint32_t>(row) < items->rowCount) wanted[static_cast<size_t>(row)] = false;
	}

	out.uber = uber;
	for (uint32_t i = 0; i < items->rowCount; ++i) {
		if (!wanted[i]) continue;
		out.items.push_back({ static_cast<int32_t>(i), level(i) });
		if (!isBase(i)) out.versionless.push_back(i);
		if (code(i, ItemCode) == "jew") out.jewel = static_cast<int>(i);
	}
	// A jewel has no gambling price, so it gets the one of a ring. The price is found by the values of the game.
	const auto ring = byCode.find("rin"), amulet = byCode.find("amu");
	if (out.jewel >= 0 && ring != byCode.end() && amulet != byCode.end()) {
		const auto number = [&rows](uint32_t row, size_t offset) {
			uint32_t value = 0;
			std::memcpy(&value, rows.data() + row * ItemRow + offset, sizeof(value));
			return value;
		};
		for (size_t offset = 0; offset + 4 <= ItemRow && out.price == 0; offset += 4) {
			if (number(ring->second, offset) == 50000 && number(amulet->second, offset) == 63000) {
				out.price     = offset;
				out.ringPrice = 50000;
			}
		}
		if (out.price == 0) app::Log("pool: no gambling price found, so jewels keep their own");
	}
	return out;
}

void Write(uint8_t* at, uint32_t value) {
	Edited edit { at, 0, value };
	if (SafeCopy(&edit.before, at, sizeof(edit.before)) && SafeCopy(at, &value, sizeof(value))) RowEdits.push_back(edit);
}

// Makes each jewel and charm its own exceptional and elite version. False if a row is not the expected one.
auto GiveVersions(uint8_t kind, const Additions& added) -> bool {
	const auto baseItem = reinterpret_cast<BaseItemFn>(Context->exeBase + BaseItemRva);
	for (const auto index : added.versionless) {
		uint8_t* row = baseItem(kind, static_cast<int>(index));
		uint32_t own = 0;
		if (row == nullptr || !SafeCopy(&own, row + ItemCode, sizeof(own)) || !settings::IsVersionless(CodeText(own))) return false;
		for (const size_t offset : { added.uber - 4, added.uber, added.uber + 4 }) Write(row + offset, own);
		if (static_cast<int>(index) == added.jewel && added.price != 0) Write(row + added.price, added.ringPrice);
	}
	return true;
}

void ChangePool(const uint8_t* game) {
	const auto cfg = app::ReadSettings();
	if (cfg.KeepsPool()) return;
	uint8_t kind = 0;
	if (game == nullptr || !SafeCopy(&kind, game + GameKind, 1) || kind < 1 || kind > 3) return;
	uint8_t* tables = reinterpret_cast<TablesFn>(Context->exeBase + TablesRva)(kind);
	Change   change;
	if (tables == nullptr || !SafeCopy(change.vector, tables + PoolVector, sizeof(change.vector)) || !SafeCopy(change.limits, tables + PoolLimits, sizeof(change.limits))) return;
	const uint64_t count = change.vector[1];
	const bool     sane  = count > 0 && count < 5000 && change.limits[99] == count && std::is_sorted(change.limits + 1, change.limits + 100);
	if (!sane) return app::Log("pool: not as expected (size %llu), left alone", static_cast<unsigned long long>(count));
	change.pool.resize(static_cast<size_t>(count));
	if (!SafeCopy(change.pool.data(), reinterpret_cast<const void*>(change.vector[0]), static_cast<size_t>(count) * sizeof(int32_t))) return;

	const auto bank  = BankOf(kind);
	const auto added = FindAdditions(bank, cfg, change.pool);
	if (added.items.empty()) return;
	if (!GiveVersions(kind, added)) {
		RestoreRows();
		return app::Log("pool: the item rows do not match, so nothing is added");
	}
	uint32_t limits[100];
	std::memcpy(limits, change.limits, sizeof(limits));
	odds::AddToPool(change.pool, limits, added.items);

	change.tables = tables;
	Patch         = std::move(change);
	const uint64_t size = Patch.pool.size();
	const uint64_t vector[3] { reinterpret_cast<uint64_t>(Patch.pool.data()), size, Patch.vector[2] == 0 ? 0 : size };
	std::memcpy(tables + PoolVector, vector, sizeof(vector));
	std::memcpy(tables + PoolLimits, limits, sizeof(limits));
	app::Log("pool: added %zu items to %llu", added.items.size(), static_cast<unsigned long long>(count));
}

// ---- exceptional and elite ----

// The plugin rolls the tier, with the chances of the game and the weights of the settings, and gives the game the
// class of that tier. The game's own roll is off for that item: its row has no exceptional code for the call.
using MakeFn       = void*(__fastcall*)(uint8_t* game, void* second, int classId, int level, void* random);
using ItemByCodeFn = uint8_t*(__fastcall*)(uint8_t kind, uint32_t code, int* classId);
using DifficultyFn = const uint8_t*(__fastcall*)(uint8_t kind, uint8_t difficulty);

constexpr size_t GameDifficulty = 0x104;
constexpr size_t RowUber        = 0x88; // codes of the exceptional and elite version
constexpr size_t RowUltra       = 0x8C;
constexpr size_t RowGambleUber  = 0x78; // of DifficultyLevels
constexpr size_t RowGambleUltra = 0x7C;
constexpr uint8_t ClassicKind   = 1; // the game makes no better versions there
bool             MakeWorks      = false;

auto HasCode(uint32_t code) -> bool { return code != 0 && code != 0x20202020; }

struct Upgrade {
	int      classId = 0;       // to make
	uint8_t* row     = nullptr; // of the class to make, null if the game's roll stays
};

auto RollUpgrade(const uint8_t* game, int classId, int level, const settings::Values& cfg) -> Upgrade {
	Upgrade out { classId, nullptr };
	uint8_t kind = 0, difficulty = 0;
	if (game == nullptr || !SafeCopy(&kind, game + GameKind, 1) || !SafeCopy(&difficulty, game + GameDifficulty, 1) || kind == ClassicKind || kind > 3) return out;
	const auto baseItem = reinterpret_cast<BaseItemFn>(Context->exeBase + BaseItemRva);
	const auto byCode   = reinterpret_cast<ItemByCodeFn>(Context->exeBase + ItemByCodeRva);
	uint8_t*   row      = baseItem(kind, classId);
	uint32_t   own = 0, uber = 0, ultra = 0;
	if (row == nullptr || !SafeCopy(&own, row + ItemCode, 4) || !SafeCopy(&uber, row + RowUber, 4) || !SafeCopy(&ultra, row + RowUltra, 4)) return out;
	if (!HasCode(uber) || uber == own) return out; // no better version
	const uint8_t* chances = reinterpret_cast<DifficultyFn>(Context->exeBase + DifficultyRva)(kind, difficulty);
	int32_t        perUber = 0, perUltra = 0;
	if (chances == nullptr || !SafeCopy(&perUber, chances + RowGambleUber, 4) || !SafeCopy(&perUltra, chances + RowGambleUltra, 4)) return out;

	// The game's chance: (item level - level of the version) * value + 1, out of 10000.
	struct Version {
		int classId = 0, chance = 0;
	};
	const auto version = [&](uint32_t code, int per) {
		Version  found;
		uint8_t  itemLevel = 0;
		uint8_t* target    = HasCode(code) ? byCode(kind, code, &found.classId) : nullptr;
		if (target != nullptr && SafeCopy(&itemLevel, target + ItemLevel, 1)) found.chance = (level - itemLevel) * per + 1;
		return found;
	};
	const auto exceptional = version(uber, perUber), elite = version(ultra, perUltra);
	const auto weighed = odds::WeighTiers(exceptional.chance, elite.chance, cfg.exceptionalTenths, cfg.eliteTenths);
	const auto tier    = odds::PickTier(weighed, Random(1000000) / 1000000.0);
	if (tier == odds::Tier::Exceptional) out.classId = exceptional.classId;
	if (tier == odds::Tier::Elite) out.classId = elite.classId;
	out.row = baseItem(kind, out.classId);
	if (out.row == nullptr) out.classId = classId;
	return out;
}

void* __fastcall MakeItem(uint8_t* game, void* second, int classId, int level, void* random) noexcept {
	const auto make = reinterpret_cast<MakeFn>(Context->exeBase + MakeRva);
	const auto cfg  = app::ReadSettings();
	if (cfg.exceptionalTenths == 10 && cfg.eliteTenths == 10) return make(game, second, classId, level, random);
	const auto upgrade = RollUpgrade(game, classId, level, cfg);
	uint32_t   uber    = 0;
	const uint32_t none = 0;
	const bool off = upgrade.row != nullptr && SafeCopy(&uber, upgrade.row + RowUber, 4) && SafeCopy(upgrade.row + RowUber, &none, 4);
	void* item = make(game, second, upgrade.classId, level, random);
	if (off) SafeCopy(upgrade.row + RowUber, &uber, 4);
	return item;
}

// Makes the item, and remembers a unique the game recorded with it, if its record can be taken back.
void* __fastcall OnMake(uint8_t* game, void* second, int classId, int level, void* random) noexcept {
	uint8_t before[UniqueBytes] {};
	const auto cfg = app::ReadSettings();
	if (game == nullptr || !(cfg.eventCharms || cfg.boughtUniques) || !SafeCopy(before, game + GameUniques, UniqueBytes)) {
		return MakeItem(game, second, classId, level, random);
	}
	MadeCode.clear();
	void*   item = MakeItem(game, second, classId, level, random);
	uint8_t after[UniqueBytes] {};
	const bool releases = cfg.boughtUniques || (cfg.eventCharms && settings::IsEventCharm(MadeCode));
	if (!releases || MadeCode.empty() || !SafeCopy(after, game + GameUniques, UniqueBytes)) return item;
	const auto bit   = odds::NewBit(before, after, UniqueBytes); // none if it was recorded before
	if (!bit) return item;
	const auto owned = CountUniques(MadeCode);
	if (owned) Offers.push_back({ game, bit->byte, bit->mask, MadeCode, *owned });
	return item;
}

// All three calls or none.
auto RedirectMakes(const D2RL::PluginContext* context) -> bool {
	namespace MU = D2RL::Mutations;
	const auto* mutations = app::Mutations;
	if (!D2RL::CheckExpectedBytesOrCallThrough(context, ItemByCodeRva, ItemByCodeCode, sizeof(ItemByCodeCode))) return false;
	if (!D2RL::CheckExpectedBytesOrCallThrough(context, DifficultyRva, DifficultyCode, sizeof(DifficultyCode))) return false;
	if (!D2RL::CheckExpectedBytesOrCallThrough(context, MakeRva, MakeCode, sizeof(MakeCode))) return false;
	MU::TransactionHandle transaction = MU::InvalidTransactionHandle;
	if (mutations->beginTransaction(context, &transaction) != MU::Result::Success) return false;
	auto result = MU::Result::Success;
	for (const auto& call : MakeCalls) {
		const MU::Rel32PatchRequest request {
			.structSize   = MU::Rel32PatchRequestSize,
			.rva          = call.rva,
			.expected     = call.code,
			.expectedSize = sizeof(call.code),
			.kind         = D2RL::Rel32PatchKind::Call,
			.targetRva    = reinterpret_cast<uint64_t>(&OnMake) - context->exeBase,
			.size         = sizeof(call.code),
		};
		MU::OperationHandle operation = MU::InvalidOperationHandle;
		if (result == MU::Result::Success) result = mutations->stageRel32Patch(context, transaction, &request, &operation);
	}
	MU::CommitResult commit {};
	commit.structSize = MU::CommitResultSize;
	if (result == MU::Result::Success) result = mutations->commit(context, transaction, &commit);
	if (result == MU::Result::Success) return true;
	app::Log("upgrade: the calls were refused (%u)", static_cast<unsigned>(result));
	(void)mutations->cancelTransaction(context, transaction);
	return false;
}

// Writes to the log how many items of the new screen are better versions, to check the chances.
void LogScreen(const uint8_t* game, const settings::Values& cfg) {
	uint8_t kind = 0;
	if (game == nullptr || !SafeCopy(&kind, game + GameKind, 1) || kind < 1 || kind > 3) return;
	const auto table = Table(BankOf(kind), DT::TableId::Items);
	if (!table || table->rowSize != ItemRow) return;
	const auto* rows = static_cast<const uint8_t*>(table->rows);
	const auto  code = [rows](uint32_t row, size_t offset) {
		uint32_t value = 0;
		return SafeCopy(&value, rows + size_t { row } * ItemRow + offset, sizeof(value)) ? CodeText(value) : std::string {};
	};
	size_t uber = 0;
	for (uint32_t i = 0; i < table->rowCount && uber == 0; ++i) {
		if (code(i, ItemCode) == "wnd") uber = UberOffset([&](size_t offset) { return code(i, offset); });
	}
	if (uber == 0) return;
	int normal = 0, exceptional = 0, elite = 0;
	for (const auto row : Rolled) {
		if (row >= table->rowCount) continue;
		const auto own = code(row, ItemCode), first = code(row, uber - 4), second = code(row, uber), third = code(row, uber + 4);
		if (first == second) continue; // no better versions
		if (own == second) ++exceptional;
		else if (own == third) ++elite;
		else if (own == first) ++normal;
	}
	const auto player = LocalPlayer();
	const int  level  = player ? ReadStat(*player, LevelStat, D2RL::Stats::ValueKind::Base).value_or(0) : 0;
	app::Log("screen: level %d, %d normal, %d exceptional, %d elite (settings %s and %s, %zu items made)", level, normal, exceptional, elite,
	    settings::FormatTimes(cfg.exceptionalTenths).c_str(), settings::FormatTimes(cfg.eliteTenths).c_str(), Rolled.size());
}

// ---- the Warlock line ----

auto GameText(const char* key) -> std::string {
	char text[256] {};
	if (app::Strings == nullptr || app::Strings->getStringByKey(Context, key, text, sizeof(text), nullptr) != D2RL::Localization::Result::Success) return {};
	return text;
}

void __cdecl OnTooltip(const D2RL::PluginContext*, D2RL::SharedEvents::ItemTooltipEditEvent* event, void*) noexcept {
	if (event->part != D2RL::SharedEvents::ItemTooltipEditPart::Body || event->text == nullptr || event->replacement == nullptr) return;
	const auto wrong = GameText("d2r:Chatcaps"), right = GameText("d2r:WarOnly");
	if (right.empty()) return;
	const auto fixed = tooltip::ReplaceLine({ event->text, event->length }, wrong, right);
	if (!fixed || fixed->size() + 1 > event->replacementCapacity) return;
	std::memcpy(event->replacement, fixed->c_str(), fixed->size() + 1);
	event->replacementLength = static_cast<uint32_t>(fixed->size());
}

// The screen is made again, so this is the time to apply changed settings.
void __fastcall OnFill(uint8_t* game, int64_t second, void* player) noexcept {
	const auto cfg = app::ReadSettings();
	RestorePool();
	ReleaseOffers(game);
	ChangePool(game);
	Rolled.clear();
	NextFill(game, second, player);
	LogScreen(game, cfg);
}

void __cdecl OnGameLeft(const D2RL::PluginContext*, const D2RL::Lifecycle::GameplayEvent*, void*) noexcept {
	RestorePool();
	Waiting.clear();
	Offers.clear();
	ScanQueued = false;
}

}

auto Register(const D2RL::PluginContext* context) -> bool {
	Context = context;

	II::ItemGenerationListener generation {};
	generation.structSize = II::ItemGenerationListenerSize;
	generation.callback   = OnGenerate;
	II::ItemChangeListener change {};
	change.structSize = II::ItemChangeListenerSize;
	change.callback   = OnChange;
	change.sideMask   = 1U << static_cast<uint32_t>(II::ItemSide::Host);
	II::VendorPriceListener price {};
	price.structSize = II::VendorPriceListenerSize;
	price.callback   = OnPrice;
	II::ListenerHandle handle {};
	if (app::Events->registerItemGenerationListener(context, &generation, &handle) != II::Result::Success) return false;
	if (app::Events->registerItemChangeListener(context, &change, &handle) != II::Result::Success) return false;
	if (app::Events->registerVendorPriceListener(context, &price, &handle) != II::Result::Success) return false;

	D2RL::Lifecycle::GameplayEventListener left {};
	left.structSize = D2RL::Lifecycle::GameplayEventListenerSize;
	left.kind       = D2RL::Lifecycle::GameplayEventKind::GameLeft;
	left.callback   = OnGameLeft;
	D2RL::Lifecycle::ListenerHandle leftHandle {};
	if (app::Lifecycle->registerGameplayEventListener(context, &left, &leftHandle) != D2RL::Lifecycle::Result::Success) return false;

	D2RL::SharedEvents::ItemTooltipEditListener tip {};
	tip.structSize = D2RL::SharedEvents::ItemTooltipEditListenerSize;
	tip.callback   = OnTooltip;
	D2RL::SharedEvents::ListenerHandle tipHandle {};
	if (app::Shared->registerItemTooltipEditListener(context, &tip, &tipHandle) != D2RL::SharedEvents::Result::Success) {
		app::Log("tooltip: the Warlock line is not fixed");
	}

	// The pool, exceptional and elite are left alone on a different game version. Everything else still works.
	const bool fits = D2RL::CheckExpectedBytesOrCallThrough(context, TablesRva, TablesCode, sizeof(TablesCode));
	if (!fits || !context->InstallInlineHook(FillRva, FillCode, sizeof(FillCode), static_cast<FillFn>(OnFill), &NextFill)) {
		context->LogWarn("Gambling Tweaks cannot add items to gambling in this version of the game.");
		app::Log("pool: the game does not match, so no items are added");
	}
	VersionsWork = D2RL::CheckExpectedBytesOrCallThrough(context, BaseItemRva, BaseItemCode, sizeof(BaseItemCode));
	MakeWorks    = VersionsWork && RedirectMakes(context);
	if (!MakeWorks) app::Log("upgrade: the game does not match, so exceptional and elite are the game's");
	return true;
}

void Unload() {
	RestorePool();
}

}
