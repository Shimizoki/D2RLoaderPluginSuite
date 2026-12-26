#include "arrival.hpp"

#include "mover.hpp"
#include "poi.hpp"
#include "relocate.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>

namespace arrival {

namespace {

using D2RL::Native::ActiveRoom;

struct Point {
	int x = 0;
	int y = 0;
};

// room(kind of game, act, level, marker, x, y, size of the unit). Gives a free place at the marker, in subtiles.
constexpr uint64_t FindSpotRva = 0x2EF8B0;
using FindSpotFn               = ActiveRoom*(__fastcall*)(uint8_t, void*, int, int, int*, int*, int);

// The whole function. It has the addresses of the next three and the offset of the map, so this checks them too.
constexpr uint8_t FindSpotCode[] {
	0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x52, 0x70, 0x48, 0x8D, 0x44, 0x24, 0x34, 0x48, 0x89, 0x44, 0x24, 0x28,
	0x48, 0x8D, 0x44, 0x24, 0x30, 0x48, 0x89, 0x44, 0x24, 0x20, 0xC7, 0x44, 0x24, 0x30, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x44,
	0x24, 0x34, 0x00, 0x00, 0x00, 0x00, 0xE8, 0x6D, 0xAD, 0x0E, 0x00, 0x48, 0x8B, 0xD8, 0x48, 0x85, 0xC0, 0x0F, 0x84, 0x88,
	0x00, 0x00, 0x00, 0x48, 0x8D, 0x54, 0x24, 0x34, 0x48, 0x8D, 0x4C, 0x24, 0x30, 0xE8, 0xD2, 0x55, 0x04, 0x00, 0x8B, 0x4C,
	0x24, 0x30, 0x48, 0x8D, 0x54, 0x24, 0x38, 0x44, 0x8B, 0x84, 0x24, 0x80, 0x00, 0x00, 0x00, 0x83, 0xC1, 0x03, 0x89, 0x4C,
	0x24, 0x38, 0x41, 0xB9, 0x09, 0x1C, 0x00, 0x00, 0x8B, 0x4C, 0x24, 0x34, 0x83, 0xC1, 0x03, 0xC7, 0x44, 0x24, 0x20, 0x00,
	0x00, 0x00, 0x00, 0x89, 0x4C, 0x24, 0x3C, 0x48, 0x8B, 0xCB, 0xE8, 0x59, 0x36, 0x07, 0x00, 0x48, 0x85, 0xC0, 0x75, 0x13,
	0x48, 0x8D, 0x4C, 0x24, 0x58, 0x88, 0x44, 0x24, 0x58, 0xE8, 0x46, 0xF7, 0xFF, 0xFF, 0x84, 0xC0, 0x74, 0x01, 0xCC, 0x48,
	0x8B, 0x4C, 0x24, 0x70, 0x8B, 0x44, 0x24, 0x38, 0x44, 0x8B, 0x44, 0x24, 0x3C, 0x89, 0x01, 0x48, 0x8B, 0x44, 0x24, 0x78,
	0x44, 0x89, 0x00, 0x8B, 0x11, 0x48, 0x8B, 0xCB, 0xE8, 0x3F, 0xE6, 0x09, 0x00, 0x48, 0x83, 0xC4, 0x40, 0x5B, 0xC3, 0x48,
	0x83, 0xC4, 0x40, 0x5B, 0xC3,
};
constexpr uint32_t HookSize = 5; // another plugin can have a jump in these first bytes

// room(kind of game, map, level, marker, x, y). Gives the marker itself, in tiles.
constexpr uint64_t FindMarkerRva = 0x3DA650;
using FindMarkerFn               = ActiveRoom*(__fastcall*)(uint8_t, void*, int, int, int*, int*);

// room(room, place, size of the unit, what blocks it, 0). Changes the place to the nearest free one.
constexpr uint64_t FindFreeRva = 0x362F90;
using FindFreeFn               = ActiveRoom*(__fastcall*)(ActiveRoom*, Point*, int, int, int);
constexpr int      Blocked     = 0x1C09;

// room(room, x, y). Looks in the room and its neighbors.
constexpr uint64_t RoomNearRva = 0x38DFB0;
using RoomNearFn               = ActiveRoom*(__fastcall*)(ActiveRoom*, int, int);

// level(kind of game, map, level). The part of the map with the markers.
constexpr uint64_t FindLevelRva = 0x3267C0;
using FindLevelFn               = uint8_t*(__fastcall*)(uint8_t, void*, int);

// The code in FindMarker that calls it, and the start of the search in the markers, with the two offsets below.
constexpr uint64_t FindLevelUseRva = 0x3DA694;
constexpr uint8_t  FindLevelUseCode[] {
	0x48, 0x8B, 0xD7, 0x41, 0x0F, 0xB6, 0xCC, 0x48, 0x8B, 0xE8, 0x41, 0xC7, 0x45, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x41, 0xC7,
	0x06, 0xFF, 0xFF, 0xFF, 0xFF, 0xE8, 0x0E, 0xC1, 0xF4, 0xFF,
};
constexpr uint64_t MarkersUseRva = 0x3DAC38;
constexpr uint8_t  MarkersUseCode[] {
	0x4C, 0x63, 0x9A, 0x00, 0x02, 0x00, 0x00, 0x4C, 0x8D, 0x3D, 0x0A, 0x2E, 0x93, 0x01, 0x49, 0x63, 0xF0, 0x45, 0x33, 0xD2,
	0x4D, 0x8B, 0xF1, 0x48, 0x8B, 0xFA, 0x0F, 0xB6, 0xE9, 0x49, 0x8D, 0x1C, 0xF7, 0x4D, 0x85, 0xDB, 0x0F, 0x8E, 0x8E, 0x00,
	0x00, 0x00, 0x48, 0x83, 0xC2, 0x3C, 0x48, 0x63, 0x02,
};
constexpr uint64_t MarkerPlaceRva = 0x3DAD4C;
constexpr uint8_t  MarkerPlaceCode[] {
	0x48, 0x8D, 0x0C, 0x40, 0x8B, 0x44, 0x8F, 0x34, 0x41, 0x89, 0x06, 0x44, 0x8B, 0x44, 0x8F, 0x38,
};
constexpr size_t MarkersOffset     = 0x34;
constexpr size_t MarkerCountOffset = 0x200;
constexpr int    MaxMarkers        = 32; // more than this is not a list of markers

struct Marker {
	int x; // in tiles
	int y;
	int type;
};

// int(game, owner, room, x, y, level behind it, new portal, class of the object, exact place, unknown). Makes a portal and
// its other end. Without `exact place`, it takes the nearest free place. Returns 0 if it did not work.
constexpr uint64_t MakePortalRva = 0x432CE0;
using MakePortalFn               = int(__fastcall*)(D2RL::Native::Game*, D2RL::Native::Unit*, ActiveRoom*, int, int, int, D2RL::Native::Unit**, int, int, int);

// Its code after the first two instructions, which another plugin can replace, and the use of `exact place`.
constexpr uint64_t MakePortalStartRva = 0x432CE7;
constexpr uint8_t  MakePortalStartCode[] {
	0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x45, 0x8B, 0xF9, 0x49, 0x8B, 0xF8, 0x4C, 0x8B,
	0xF2, 0x48, 0x8B, 0xE9, 0x48, 0x85, 0xC9, 0x75, 0x11, 0x88, 0x48, 0x08, 0x48, 0x8D, 0x48, 0x08, 0xE8, 0x40, 0xF3, 0xFF,
	0xFF, 0x84, 0xC0, 0x74, 0x01, 0xCC, 0x48, 0x85, 0xFF, 0x75, 0x1A, 0x48, 0x8D, 0x8C, 0x24, 0x80, 0x00, 0x00, 0x00, 0x40,
	0x88, 0xBC, 0x24, 0x80, 0x00, 0x00, 0x00, 0xE8, 0xF1, 0xEF, 0xFF, 0xFF, 0x84, 0xC0, 0x74, 0x01, 0xCC, 0x48, 0x8B, 0xB4,
	0x24, 0xB0, 0x00, 0x00, 0x00, 0x48, 0x85, 0xF6, 0x74, 0x07, 0x48, 0xC7, 0x06, 0x00, 0x00, 0x00, 0x00, 0x83, 0xBC, 0x24,
	0xC8, 0x00, 0x00, 0x00, 0x00, 0x44, 0x8B, 0xAC, 0x24, 0xA8, 0x00, 0x00, 0x00, 0x75, 0x44, 0x4D, 0x85, 0xF6, 0x74, 0x3F,
	0x48,
};
constexpr uint64_t MakePortalExactRva = 0x432DDD;
constexpr uint8_t  MakePortalExactCode[] {
	0x83, 0xBC, 0x24, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x8B, 0x9C, 0x24, 0xA0, 0x00, 0x00, 0x00, 0x89, 0x9C, 0x24, 0x94, 0x00,
	0x00, 0x00, 0x44, 0x89, 0xBC, 0x24, 0x90, 0x00, 0x00, 0x00, 0x75, 0x4E, 0xC7, 0x44, 0x24, 0x30, 0x00, 0x00, 0x00, 0x00,
	0x4C, 0x8D, 0x84, 0x24, 0x90, 0x00, 0x00, 0x00, 0xC7, 0x44, 0x24, 0x28, 0x01, 0x0C, 0x00, 0x00, 0x48, 0x8D, 0x94, 0x24,
	0x90, 0x00, 0x00, 0x00, 0x41, 0xB9, 0x03, 0x00, 0x00, 0x00, 0xC7, 0x44, 0x24, 0x20, 0x01, 0x3E, 0x00, 0x00, 0x48, 0x8B,
	0xCF, 0xE8, 0xBD, 0x04, 0xF3, 0xFF, 0x48, 0x85, 0xC0, 0x0F, 0x84, 0x2B, 0x01, 0x00, 0x00, 0x8B, 0x9C, 0x24, 0x94, 0x00,
	0x00, 0x00, 0x44, 0x8B, 0xBC, 0x24, 0x90, 0x00, 0x00, 0x00, 0x44, 0x8B, 0xC3, 0x41, 0x8B, 0xD7, 0x48, 0x8B, 0xCF, 0xE8,
	0x57, 0xB1, 0xF5, 0xFF, 0x48, 0x8B, 0xF8,
};

// The call that opens the red portal: 10 and 5 from Anya, with the level and the class below.
constexpr uint64_t RedPortalUseRva = 0x550632;
constexpr uint8_t  RedPortalUseCode[] {
	0x44, 0x8D, 0x4E, 0x0A, 0xC7, 0x44, 0x24, 0x48, 0x00, 0x00, 0x00, 0x00, 0x4C, 0x8B, 0xC0, 0xC7, 0x44, 0x24, 0x40, 0x01,
	0x00, 0x00, 0x00, 0x33, 0xD2, 0xC7, 0x44, 0x24, 0x38, 0x3C, 0x00, 0x00, 0x00, 0x48, 0xC7, 0x44, 0x24, 0x30, 0x00, 0x00,
	0x00, 0x00, 0xC7, 0x44, 0x24, 0x28, 0x79, 0x00, 0x00, 0x00, 0x89, 0x6C, 0x24, 0x20, 0xE8, 0x73, 0x26, 0xEE, 0xFF,
};
constexpr int RedPortalClass = 60;  // in objects.txt
constexpr int TempleLevel    = 121; // Nihlathak's Temple

constexpr size_t MapOffset = 0x70; // in the act

// The game changes the numbers of the map files (30 and 33) to these, at 0x3E0FC0.
constexpr int SpawnMarker  = 0;
constexpr int PortalMarker = 11;

// lutn.ds1 has a second portal marker here, from the spawn marker, in tiles. lutw.ds1 does not.
constexpr Point NorthSign { 2, -27 };

const D2RL::PluginContext* Context = nullptr;
FindSpotFn                 Next    = nullptr;
MakePortalFn               NextMakePortal = nullptr;

std::array<std::atomic<std::optional<poi::Offset>>, poi::Towns.size()> Stashes; // on the map, from the last arrival in each town

template <typename Function>
auto At(uint64_t rva) -> Function {
	return reinterpret_cast<Function>(Context->exeBase + rva);
}

auto MapOf(void* act) -> void* { return *reinterpret_cast<void**>(static_cast<uint8_t*>(act) + MapOffset); }

// Finds the place of the stash from the markers of the town. The object does not exist yet when the first player comes.
// The game must have looked for a marker in this town before, because that reads the map file.
void FindStash(uint8_t gameKind, void* act, int level) {
	for (const auto& spawn : poi::Pois) {
		if (spawn.kind != poi::Kind::Spawn || poi::TownOf(spawn).level != static_cast<uint32_t>(level)) continue;
		const auto* town = At<FindLevelFn>(FindLevelRva)(gameKind, MapOf(act), level);
		if (town == nullptr) return;
		const auto  count   = *reinterpret_cast<const int*>(town + MarkerCountOffset);
		const auto* markers = reinterpret_cast<const Marker*>(town + MarkersOffset);
		if (count <= 0 || count > MaxMarkers) return;

		// The game takes the first marker if there is none of the right type.
		const auto* const end   = markers + count;
		const auto*       start = std::find_if(markers, end, [](const Marker& marker) { return marker.type == SpawnMarker; });
		if (start == end) start = markers;
		const bool north = std::any_of(markers, end, [&](const Marker& marker) { return marker.x == start->x + NorthSign.x && marker.y == start->y + NorthSign.y; });
		const auto home  = spawn.homes[spawn.act == 2 && !north ? 1 : 0];
		Stashes[static_cast<size_t>(spawn.act - 1)] = poi::Offset { start->x * 5 + 3 - home.x, start->y * 5 + 3 - home.y };
		return;
	}
}

// What the game looks for, if the plugin can move that.
auto IndexOf(int level, int marker) -> std::optional<size_t> {
	if (marker != SpawnMarker && marker != PortalMarker) return std::nullopt;
	const auto kind = marker == PortalMarker ? poi::Kind::Portal : poi::Kind::Spawn;
	for (size_t i = 0; i < poi::Pois.size(); ++i) {
		if (poi::Pois[i].kind == kind && poi::Towns[static_cast<size_t>(poi::Pois[i].act - 1)].level == static_cast<uint32_t>(level)) return i;
	}
	return std::nullopt;
}

// Returns null if the place from the settings cannot be used.
auto FindCustom(uint8_t gameKind, void* act, int level, int marker, const poi::Poi& what, const poi::Settings& settings, int size, Point& result) -> ActiveRoom* {
	Point tile;
	if (At<FindMarkerFn>(FindMarkerRva)(gameKind, MapOf(act), level, marker, &tile.x, &tile.y) == nullptr) return nullptr;
	FindStash(gameKind, act, level);
	const auto stash = StashOf(what.act);
	if (!stash) return nullptr;

	// The room can be in the next level if the place is outside of the town. A player must not start there.
	const auto  isInTown = [&](ActiveRoom* room) { return room != nullptr && relocate::LevelOf(Context, room) == level; };
	Point       place { stash->x + settings.x, stash->y + settings.y };
	auto* const room = relocate::RoomAt(Context, gameKind, act, place.x, place.y);
	if (!isInTown(room) || At<FindFreeFn>(FindFreeRva)(room, &place, size, Blocked, 0) == nullptr) return nullptr;
	auto* const final = At<RoomNearFn>(RoomNearRva)(room, place.x, place.y);
	if (!isInTown(final)) return nullptr;
	result = place;
	Context->LogInfo((std::string(what.name) + " is at " + std::to_string(place.x - stash->x) + ", " + std::to_string(place.y - stash->y) + " from the stash.").c_str());
	return final;
}

auto __fastcall OnFindSpot(uint8_t gameKind, void* act, int level, int marker, int* x, int* y, int size) noexcept -> ActiveRoom* {
	if (const auto index = IndexOf(level, marker); index && act != nullptr) {
		const auto& what     = poi::Pois[*index];
		const auto  settings = mover::Read().settings[*index];
		if (settings.custom) {
			Point place;
			if (auto* room = FindCustom(gameKind, act, level, marker, what, settings, size, place); room != nullptr) {
				*x = place.x;
				*y = place.y;
				return room;
			}
			Context->LogWarn((std::string(what.name) + " cannot be at " + std::to_string(settings.x) + ", " + std::to_string(settings.y) + " from the stash, so it is at the usual place.").c_str());
		}
	}
	auto* const room = Next(gameKind, act, level, marker, x, y, size);
	if (act != nullptr) FindStash(gameKind, act, level);
	return room;
}

auto __fastcall OnMakePortal(D2RL::Native::Game* game, D2RL::Native::Unit* owner, ActiveRoom* room, int x, int y, int level, D2RL::Native::Unit** portal, int classId, int exact, int unknown) noexcept -> int {
	const auto what = std::ranges::find(poi::Pois, poi::Kind::RedPortal, &poi::Poi::kind);
	const int  town = static_cast<int>(poi::TownOf(*what).level);
	if (level == TempleLevel && classId == RedPortalClass && game != nullptr && room != nullptr && relocate::LevelOf(Context, room) == town) {
		const auto settings = mover::Read().settings[static_cast<size_t>(what - poi::Pois.begin())];
		const auto stash    = StashOf(what->act);
		if (settings.custom && stash) {
			const Point place { stash->x + settings.x, stash->y + settings.y };
			auto* const target = relocate::RoomAt(Context, game, what->act, place.x, place.y);
			const auto  text   = std::to_string(settings.x) + ", " + std::to_string(settings.y) + " from the stash";
			if (target != nullptr && relocate::LevelOf(Context, target) == town && NextMakePortal(game, owner, target, place.x, place.y, level, portal, classId, 0, unknown) != 0) {
				Context->LogInfo((std::string(what->name) + " opened near " + text + ".").c_str());
				return 1;
			}
			Context->LogWarn((std::string(what->name) + " cannot be at " + text + ", so it is at the usual place.").c_str());
		}
	}
	return NextMakePortal(game, owner, room, x, y, level, portal, classId, exact, unknown);
}

// Returns the function that the wrapper must call, or null if it did not work.
auto Wrap(const D2RL::MutationService& mutations, uint64_t rva, void* wrapper) -> void* {
	using namespace D2RL::Mutations;
	TransactionHandle transaction = InvalidTransactionHandle;
	if (mutations.beginTransaction(Context, &transaction) != Result::Success) return nullptr;
	const FunctionWrapRequest request {
		.structSize  = FunctionWrapRequestSize,
		.functionRva = rva,
		.wrapper     = wrapper,
	};
	OperationHandle operation = InvalidOperationHandle;
	CommitResult    result { .structSize = CommitResultSize };
	void*           next = nullptr;
	if (mutations.stageFunctionWrap(Context, transaction, &request, &operation) != Result::Success || mutations.commit(Context, transaction, &result) != Result::Success) {
		Context->LogWarn(("D2RLoader refused a change of the arrival places, reason " + std::to_string(static_cast<uint32_t>(result.failureReason)) + ".").c_str());
		(void)mutations.cancelTransaction(Context, transaction);
		return nullptr;
	}
	if (mutations.getFunctionWrapNext(Context, transaction, operation, &next) != Result::Success || next == nullptr) {
		// Without this, the game would call a wrapper that cannot continue.
		(void)mutations.revertTransaction(Context, transaction);
		return nullptr;
	}
	return next;
}

auto MatchesFindSpot() -> bool {
	return Context->CheckExpectedBytes(FindSpotRva + HookSize, FindSpotCode + HookSize, sizeof(FindSpotCode) - HookSize) && Context->CheckExpectedBytes(FindLevelUseRva, FindLevelUseCode, sizeof(FindLevelUseCode))
	    && Context->CheckExpectedBytes(MarkersUseRva, MarkersUseCode, sizeof(MarkersUseCode)) && Context->CheckExpectedBytes(MarkerPlaceRva, MarkerPlaceCode, sizeof(MarkerPlaceCode));
}

auto MatchesMakePortal() -> bool {
	return Context->CheckExpectedBytes(MakePortalStartRva, MakePortalStartCode, sizeof(MakePortalStartCode)) && Context->CheckExpectedBytes(MakePortalExactRva, MakePortalExactCode, sizeof(MakePortalExactCode))
	    && Context->CheckExpectedBytes(RedPortalUseRva, RedPortalUseCode, sizeof(RedPortalUseCode));
}

}

auto Register(const D2RL::PluginContext* context, const D2RL::MutationService* mutations) -> bool {
	Context = context;
	if (mutations == nullptr || !relocate::CanLoad(context) || !MatchesFindSpot()) return false;
	Next = reinterpret_cast<FindSpotFn>(Wrap(*mutations, FindSpotRva, reinterpret_cast<void*>(&OnFindSpot)));
	if (Next == nullptr) return false;
	// The place of the stash comes from the other wrapper, so this one needs it.
	if (MatchesMakePortal()) NextMakePortal = reinterpret_cast<MakePortalFn>(Wrap(*mutations, MakePortalRva, reinterpret_cast<void*>(&OnMakePortal)));
	if (NextMakePortal == nullptr) context->LogWarn("Reposition POI cannot move the red portal in this version of the game.");
	return true;
}

auto Works(poi::Kind kind) -> bool { return kind == poi::Kind::RedPortal ? NextMakePortal != nullptr : Next != nullptr; }

auto StashOf(int act) -> std::optional<poi::Offset> { return Stashes[static_cast<size_t>(act - 1)]; }

}
