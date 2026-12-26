#include "mouse.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace d2rl_ui {

void Mouse::Update() {
	const bool down = (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) != 0 ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0;
	pressed_        = down && !down_;
	down_           = down;
}

void Mouse::Reset() {
	pressed_ = false;
	down_    = true;
}

auto Mouse::Position(const Ui& ui) const -> std::optional<D2RL::Widgets::Point> {
	const HWND window  = GetForegroundWindow();
	DWORD      process = 0;
	POINT      mouse {};
	if (window == nullptr || GetWindowThreadProcessId(window, &process) == 0 || process != GetCurrentProcessId()) return std::nullopt;
	if (!GetCursorPos(&mouse) || !ScreenToClient(window, &mouse)) return std::nullopt;
	const D2RL::Widgets::Point input { static_cast<float>(mouse.x), static_cast<float>(mouse.y) };
	D2RL::Widgets::Point       output {};
	if (ui.widgets->overlayToUiPoint(ui.context, &input, &output) != Ok) return std::nullopt;
	return output;
}

}
