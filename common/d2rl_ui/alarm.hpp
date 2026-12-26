#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace d2rl_ui {

// Plans the next wake-up when timers cannot be canceled. It uses a running timer again if that one ends at the right time,
// so many requests for the same time do not fill the timer queue. Times are in milliseconds.
class Alarm {
public:
	// Returns true if the caller must start a timer for `at`.
	auto Request(uint64_t at) -> bool {
		if (at_ && *at_ <= at) return false;
		at_ = at;
		if (std::any_of(timers_.begin(), timers_.end(), [&](uint64_t timer) { return timer + ClockError >= at && timer <= at + 2 * ClockError; })) return false;
		timers_.push_back(at);
		return true;
	}

	// The timer from the last Request did not start.
	void Failed() {
		at_.reset();
		if (!timers_.empty()) timers_.pop_back();
	}

	// Call this when a timer ends. Returns false if there is nothing to do yet.
	auto Fire(uint64_t now) -> bool {
		if (!timers_.empty()) timers_.erase(std::min_element(timers_.begin(), timers_.end()));
		if (!at_ || *at_ > now + ClockError) return false;
		at_.reset();
		return true;
	}

private:
	static constexpr uint64_t ClockError = 20; // GetTickCount64 moves in steps of up to 16 ms

	std::optional<uint64_t> at_;
	std::vector<uint64_t>   timers_; // running, also the ones that are not needed any more
};

}
