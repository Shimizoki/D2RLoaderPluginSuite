#include "arrival.hpp"

#include "mover.hpp"
#include "poi.hpp"
#include "relocate.hpp"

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

// level(room)
constexpr uint64_t LevelOfRva = 0x2EFC10;
using LevelOfFn               = int(__fastcall*)(ActiveRoom*);
constexpr uint8_t LevelOfCode[] {
	0x48, 0x85, 0xC9, 0x75, 0x03, 0x33, 0xC0, 0xC3, 0x48, 0x8B, 0x49, 0x18, 0xE9, 0x9F, 0x13, 0x07, 0x00,
};

constexpr size_t MapOffset = 0x70; // in the act

// The game changes the numbers of the map files (30 and 33) to these, at 0x3E0FC0.
constexpr int SpawnMarker  = 0;
constexpr int PortalMarker = 11;

const D2RL::PluginContext* Context = nullptr;
FindSpotFn                 Next    = nullptr;

template <typename Function>
auto At(uint64_t rva) -> Function {
	return reinterpret_cast<Function>(Context->exeBase + rva);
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
	// The stash does not exist yet when the first player comes. But the distance from the marker to it is known.
	void* map = *reinterpret_cast<void**>(static_cast<uint8_t*>(act) + MapOffset);
	Point tile { -1, -1 };
	if (At<FindMarkerFn>(FindMarkerRva)(gameKind, map, level, marker, &tile.x, &tile.y) == nullptr || tile.x < 0 || tile.y < 0) return nullptr;
	const Point stash { tile.x * 5 + 3 - what.homes[0].x, tile.y * 5 + 3 - what.homes[0].y };

	// The room can be in the next level if the place is outside of the town. A player must not start there.
	const auto  isInTown = [&](ActiveRoom* room) { return room != nullptr && At<LevelOfFn>(LevelOfRva)(room) == level; };
	Point       place { stash.x + settings.x, stash.y + settings.y };
	auto* const room = relocate::RoomAt(Context, gameKind, act, place.x, place.y);
	if (!isInTown(room) || At<FindFreeFn>(FindFreeRva)(room, &place, size, Blocked, 0) == nullptr) return nullptr;
	auto* const final = At<RoomNearFn>(RoomNearRva)(room, place.x, place.y);
	if (!isInTown(final)) return nullptr;
	result = place;
	Context->LogInfo((std::string(what.name) + " is at " + std::to_string(place.x - stash.x) + ", " + std::to_string(place.y - stash.y) + " from the stash.").c_str());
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
	return Next(gameKind, act, level, marker, x, y, size);
}

auto Wrap(const D2RL::MutationService& mutations) -> bool {
	using namespace D2RL::Mutations;
	TransactionHandle transaction = InvalidTransactionHandle;
	if (mutations.beginTransaction(Context, &transaction) != Result::Success) return false;
	const FunctionWrapRequest request {
		.structSize  = FunctionWrapRequestSize,
		.functionRva = FindSpotRva,
		.wrapper     = reinterpret_cast<void*>(&OnFindSpot),
	};
	OperationHandle operation = InvalidOperationHandle;
	CommitResult    result { .structSize = CommitResultSize };
	void*           next = nullptr;
	if (mutations.stageFunctionWrap(Context, transaction, &request, &operation) != Result::Success || mutations.commit(Context, transaction, &result) != Result::Success) {
		Context->LogWarn(("D2RLoader refused the change of the spawn places, reason " + std::to_string(static_cast<uint32_t>(result.failureReason)) + ".").c_str());
		(void)mutations.cancelTransaction(Context, transaction);
		return false;
	}
	if (mutations.getFunctionWrapNext(Context, transaction, operation, &next) != Result::Success || next == nullptr) {
		// Without this, the game would call a wrapper that cannot continue.
		(void)mutations.revertTransaction(Context, transaction);
		return false;
	}
	Next = reinterpret_cast<FindSpotFn>(next);
	return true;
}

}

auto Register(const D2RL::PluginContext* context, const D2RL::MutationService* mutations) -> bool {
	Context = context;
	return mutations != nullptr && relocate::CanLoad(context) && context->CheckExpectedBytes(FindSpotRva + HookSize, FindSpotCode + HookSize, sizeof(FindSpotCode) - HookSize)
	    && context->CheckExpectedBytes(LevelOfRva, LevelOfCode, sizeof(LevelOfCode)) && Wrap(*mutations);
}

auto Works() -> bool { return Next != nullptr; }

}
