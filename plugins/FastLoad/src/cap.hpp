// Lifts the game's frame rate cap for a while. No SDK here, so that the test can run it on its own.
//
// The limiter follows the console variable `r_frame_limit`, not the `Framerate Cap` setting: the game copies the setting
// into the variable when the options change it.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace fastload {

class Cap {
public:
	// D2R build 95032. The game keeps a pointer to the variable here, stored by the code that makes it.
	static constexpr std::uintptr_t PointerRva = 0x32F0978;
	static constexpr std::uintptr_t WitnessRva = 0x404AF; // `mov [PointerRva], rax`, right after making the variable
	static constexpr std::uint8_t   Witness[]  = { 0x48, 0x89, 0x05, 0xC2, 0x04, 0x2B, 0x03 };
	static constexpr std::size_t    Size       = 0xB8; // as much of the variable as is looked at
	static constexpr std::size_t    FloatOffset = 0xB0; // the cap as a float, 0 is no cap
	static constexpr std::size_t    IntOffset   = 0xB4; // and as an int

	// True when `variable` is named `r_frame_limit`, the name held in the object itself.
	static auto Matches(const void* variable) noexcept -> bool {
		constexpr char Name[] = "r_frame_limit";
		if (variable == nullptr) return false;
		const auto* bytes  = static_cast<const std::byte*>(variable);
		const void* text   = nullptr;
		std::size_t length = 0;
		std::memcpy(&text, bytes, sizeof(text));
		std::memcpy(&length, bytes + 8, sizeof(length));
		return text == bytes + 0x18 && length == sizeof(Name) - 1 && std::memcmp(bytes + 0x18, Name, sizeof(Name)) == 0;
	}

	// Removes the cap, and remembers it. Safe to call every frame.
	void Lift(void* variable) noexcept {
		if (!Matches(variable)) return;
		auto                whole = Int(variable);
		const std::uint32_t now   = whole.load();
		if (now == 0) return;
		saved.store(now);
		last.store(now);
		Float(variable).store(0.0F);
		whole.store(0);
	}
	// Puts the cap back, unless something else has set one since. Safe to call every frame.
	void Restore(void* variable) noexcept {
		std::uint32_t before = saved.exchange(0);
		std::uint32_t none   = 0;
		if (before != 0 && Int(variable).compare_exchange_strong(none, before)) Float(variable).store(static_cast<float>(before));
	}
	// The cap that was lifted last, since this was last asked. 0 when none was.
	auto Lifted() noexcept -> std::uint32_t { return last.exchange(0); }

private:
	static auto Int(void* variable) noexcept -> std::atomic_ref<std::uint32_t> {
		return std::atomic_ref<std::uint32_t>(*reinterpret_cast<std::uint32_t*>(static_cast<std::byte*>(variable) + IntOffset));
	}
	static auto Float(void* variable) noexcept -> std::atomic_ref<float> {
		return std::atomic_ref<float>(*reinterpret_cast<float*>(static_cast<std::byte*>(variable) + FloatOffset));
	}

	std::atomic_uint32_t saved { 0 };
	std::atomic_uint32_t last { 0 };
};

}
