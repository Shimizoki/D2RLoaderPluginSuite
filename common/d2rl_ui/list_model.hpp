// The math of a scrolling list (design/scroll-list). No game or SDK dependencies.
#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace d2rl_ui::list_model {

inline constexpr int      WheelUnits  = 90;  // a wheel notch, as in the key bindings of the game
inline constexpr uint64_t RepeatDelay = 400; // of a held arrow, before the first repeat (ours)
inline constexpr uint64_t RepeatEvery = 100; // buttonScrollDelayMS of the game
inline constexpr float    StickDead   = 0.5F;

// The rows that fit whole. Always one.
constexpr auto Slots(int height, int rowHeight, int gap) -> int { return std::max(1, (height + gap) / std::max(1, rowHeight + gap)); }

// The rows of one wheel notch.
constexpr auto WheelRows(int pitch) -> int { return std::max(1, (WheelUnits + pitch / 2) / std::max(1, pitch)); }

// The entry in a slot of a list that starts at `first`, or nothing.
constexpr auto ItemOf(int slot, int slots, int first, int count) -> std::optional<int> {
	if (slot < 0 || slot >= slots || first + slot >= count) return std::nullopt;
	return first + slot;
}

// How far to scroll so that `item` is on the screen. Zero if it is.
constexpr auto ToShow(int item, int first, int slots) -> int {
	if (item < first) return item - first;
	if (item >= first + slots) return item - (first + slots - 1);
	return 0;
}

// The slot of a widget path such as "Rulesrow3/Remove", for the list "Rules".
inline auto SlotInPath(std::string_view path, std::string_view list) -> std::optional<int> {
	const std::string mark = std::string(list) + "Row";
	for (size_t at = path.find(mark); at != std::string_view::npos; at = path.find(mark, at + 1)) {
		if (at != 0 && path[at - 1] != '/') continue;
		const char* first = path.data() + at + mark.size();
		const char* last  = path.data() + path.size();
		int         slot  = 0;
		const auto  read  = std::from_chars(first, last, slot);
		if (read.ec == std::errc {} && (read.ptr == last || *read.ptr == '/')) return slot;
	}
	return std::nullopt;
}

// The time between two steps of a right stick, from its Y axis. Zero while it rests.
constexpr auto StickInterval(float axis) -> uint64_t {
	const float push = axis < 0 ? -axis : axis;
	if (push < StickDead) return 0;
	return static_cast<uint64_t>(200.0F - 150.0F * (std::min(push, 1.0F) - StickDead) / (1.0F - StickDead));
}

// A button that is held: steps again after a delay, and then at a steady rate.
struct Repeat {
	uint64_t next  = 0; // zero while nothing is held
	bool     fired = false;

	void Start(uint64_t now) { next = now + RepeatDelay, fired = false; }
	void Stop() { next = 0; }

	// True when a step is due.
	auto Tick(uint64_t now) -> bool {
		if (next == 0 || now < next) return false;
		next  = now + RepeatEvery;
		fired = true;
		return true;
	}
};

}
