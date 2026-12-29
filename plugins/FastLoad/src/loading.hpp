// When a loading screen is up, from the events around it. No SDK here, so that the test can run it on its own.
#pragma once

#include <atomic>
#include <cstdint>

namespace fastload {

class Loading {
public:
	static constexpr std::uint64_t MinMs = 150;    // a panel that unloads right after the click is not the loading screen
	static constexpr std::uint64_t MaxMs = 15'000; // a load that is never seen to end

	// A load starts (or is already running, then the first start counts). A panel unload before `ignoreMs` does not end it.
	void Begin(std::uint64_t now, std::uint64_t ignoreMs = MinMs) noexcept {
		if (Active(now)) return;
		ignore.store(ignoreMs);
		since.store(now);
	}
	// The game unloaded a panel. True when that ends a load, with its length in `lasted`.
	auto End(std::uint64_t now, std::uint64_t& lasted) noexcept -> bool {
		auto began = since.load();
		if (began == 0 || now - began < ignore.load() || !since.compare_exchange_strong(began, 0)) return false;
		lasted = now - began;
		return lasted <= MaxMs;
	}
	void Cancel() noexcept { since.store(0); }
	auto Active(std::uint64_t now) const noexcept -> bool {
		const auto began = since.load();
		return began != 0 && now - began <= MaxMs;
	}

private:
	std::atomic_uint64_t since { 0 };
	std::atomic_uint64_t ignore { MinMs };
};

}
