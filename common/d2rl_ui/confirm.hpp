// Opens the native "Settings have changed" popup of the Options menu.
//
// The SDK has no function for this, so it calls the game by address, exactly as D2RLoader does for its own settings page.
// The addresses belong to the engine image of one D2RLoader version. With any other version, Show() returns false and
// does nothing, and the plugin must ask in its own panel. To support a new version, confirm the addresses and add it to
// IsVerified().
#pragma once

#include "ui.hpp"

#include <cstdint>
#include <string>

namespace d2rl_ui {

class ConfirmPopup {
public:
	explicit ConfirmPopup(const D2RL::LocalizationService* strings);

	static auto IsVerified(uint32_t loaderVersion) -> bool;

	// Asks to apply or discard changes. The answer arrives as a click message with one of the two commands. True means
	// that the game took the call. Check IsOpen() a moment later to be sure.
	auto ShowSettingsChanged(const Ui& ui, const char* applyCommand, const char* discardCommand) -> bool;

	static auto IsOpen(const Ui& ui) -> bool;

private:
	auto Text(const Ui& ui, const char* key, const char* fallback) const -> std::string;

	const D2RL::LocalizationService* strings_ = nullptr;
	std::string                      prompt_;
	std::string                      apply_;
	std::string                      discard_;
};

}
