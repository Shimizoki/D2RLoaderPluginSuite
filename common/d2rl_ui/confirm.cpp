#include "confirm.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstddef>
#include <cstring>

namespace d2rl_ui {

namespace {

constexpr uintptr_t SetMessageTextRva = 0x0BFFA0;
constexpr uintptr_t ShowModalRva      = 0x847C40;

// The native UI message: two strings and an optional payload, which stays zero here.
struct alignas(8) Message {
	static constexpr size_t CommandOffset = 0x88;
	unsigned char           bytes[0x120];
};

using SetMessageTextFn = void(__cdecl*)(void* destination, const char* text);
using ShowModalFn      = void(__cdecl*)(const char* prompt, const char* confirm, const char* dismiss, const Message* onConfirm, const Message* onDismiss, bool show);

// No C++ objects here, because __try does not allow them.
auto Call(uintptr_t base, const char* target, const char* applyCommand, const char* discardCommand, const char* prompt, const char* apply, const char* discard) noexcept -> bool {
	const auto setText   = reinterpret_cast<SetMessageTextFn>(base + SetMessageTextRva);
	const auto showModal = reinterpret_cast<ShowModalFn>(base + ShowModalRva);
	Message    onApply;
	Message    onDiscard;
	std::memset(&onApply, 0, sizeof(onApply));
	std::memset(&onDiscard, 0, sizeof(onDiscard));
	__try {
		setText(onApply.bytes, target);
		setText(onApply.bytes + Message::CommandOffset, applyCommand);
		setText(onDiscard.bytes, target);
		setText(onDiscard.bytes + Message::CommandOffset, discardCommand);
		showModal(prompt, apply, discard, &onApply, &onDiscard, true);
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

}

ConfirmPopup::ConfirmPopup(const D2RL::LocalizationService* strings) : strings_(strings) {}

auto ConfirmPopup::IsVerified(uint32_t loaderVersion) -> bool { return loaderVersion == 0x010402; } // 1.4.2

auto ConfirmPopup::ShowSettingsChanged(const Ui& ui, const char* applyCommand, const char* discardCommand) -> bool {
	if (!IsVerified(ui.context->loaderVersionNumber)) return false;
	// Members, because it is not known if the game copies the texts.
	prompt_  = Text(ui, "d2r:SettingsChangedPrompt", "Settings have changed. Would you like to apply the changes or discard them?");
	apply_   = Text(ui, "d2r:SettingsChangedConfirmationApply", "Apply");
	discard_ = Text(ui, "d2r:SettingsChangedConfirmationDiscard", "Discard");
	return Call(ui.context->exeBase, ui.target, applyCommand, discardCommand, prompt_.c_str(), apply_.c_str(), discard_.c_str());
}

auto ConfirmPopup::IsOpen(const Ui& ui) -> bool {
	WidgetHandle         panel = NoItem;
	D2RL::Widgets::State state {};
	return ui.widgets->findPanel(ui.context, "ConfirmationModal", &panel) == Ok && ui.widgets->getWidgetState(ui.context, panel, &state) == Ok && state.visible;
}

auto ConfirmPopup::Text(const Ui& ui, const char* key, const char* fallback) const -> std::string {
	char buffer[512] {};
	if (strings_ == nullptr || strings_->getStringByKey(ui.context, key, buffer, sizeof(buffer), nullptr) != D2RL::Localization::Result::Success) return fallback;
	return buffer;
}

}
