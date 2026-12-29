// Makes the game present without waiting for the display while `skip` says so.
// It patches the method table that all DXGI swap chains of the process share, so it needs no game address.
#pragma once

#include <cstdint>

namespace fastload::present {

using SkipFn = bool (*)() noexcept;

// False when the swap chain methods cannot be found or patched. The module stays in memory from then on.
auto Install(SkipFn skip) noexcept -> bool;
void Remove() noexcept;

struct Counts {
	std::uint64_t presents  = 0; // all
	std::uint64_t skipped   = 0; // asked to wait, sent on without
	std::uint32_t lastAsked = 0; // the sync interval the caller last gave
	std::uint64_t torn      = 0; // of the skipped, sent on with tearing allowed
	std::uint32_t chainFlags = 0; // of the swap chain that last skipped
	std::uint32_t buffers   = 0;
	bool          exclusive = false; // it was in exclusive fullscreen
};
auto Read() noexcept -> Counts;

}
