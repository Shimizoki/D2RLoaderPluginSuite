// When a loading screen is up, from the events around it. No SDK here, so that the test can run it on its own.
#pragma once

#include <atomic>
#include <cstdint>

namespace fastload {

class Loading {
public:
	static constexpr std::uint64_t MinMs = 150;    // a panel that unloads right after the click is not the loading screen
	static constexpr std::uint64_t MaxMs = 15'000; // a load that is never seen to end
	static constexpr std::uint64_t MaxMenuMs = 120'000; // the same for the way to the menu: a start of the game takes long

	// A load starts (or is already running, then the first start counts). A panel unload before `ignoreMs` does not end it.
	void Begin(std::uint64_t now, std::uint64_t ignoreMs = MinMs) noexcept {
		if (Active(now) && !leaving.load()) return;
		leaving.store(false);
		ignore.store(ignoreMs);
		since.store(now);
	}
	// The screen on the way to the main menu, at the start of the game and after leaving one. No panel unload and no
	// cancel ends it, only the menu being ready.
	void Leave(std::uint64_t now) noexcept {
		Begin(now, 0);
		leaving.store(true);
	}
	auto Leaving(std::uint64_t now) const noexcept -> bool { return leaving.load() && Active(now); }
	// The main menu is ready. True when that ends the screen on the way to it.
	auto Arrived(std::uint64_t now, std::uint64_t& lasted) noexcept -> bool { return Leaving(now) && Finish(now, lasted); }
	// The game unloaded a panel. True when that ends a load, with its length in `lasted`.
	auto End(std::uint64_t now, std::uint64_t& lasted) noexcept -> bool {
		return !leaving.load() && Finish(now, lasted);
	}
	void Cancel() noexcept {
		if (!leaving.load()) since.store(0);
	}
	auto Active(std::uint64_t now) const noexcept -> bool {
		const auto began = since.load();
		return began != 0 && now - began <= Max();
	}

private:
	auto Max() const noexcept -> std::uint64_t { return leaving.load() ? MaxMenuMs : MaxMs; }
	auto Finish(std::uint64_t now, std::uint64_t& lasted) noexcept -> bool {
		auto began = since.load();
		if (began == 0 || now - began < ignore.load() || !since.compare_exchange_strong(began, 0)) return false;
		lasted = now - began;
		return lasted <= Max();
	}

	std::atomic_bool     leaving { false };
	std::atomic_uint64_t since { 0 };
	std::atomic_uint64_t ignore { MinMs };
};

}
