// The loading state, the frame rate cap, and the hook on a real swap chain: what it sends on, and that it comes off again.
#include "../src/cap.hpp"
#include "../src/loading.hpp"
#include "../src/present.hpp"

#include <windows.h>

#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <cstdio>
#include <cstring>

using Microsoft::WRL::ComPtr;

namespace {

int  Failures = 0;
bool Skipping = false;

void Check(bool ok, const char* what) {
	if (ok) return;
	std::printf("FAILED: %s\n", what);
	++Failures;
}

}

int main() {
	fastload::Loading screen;
	std::uint64_t     lasted = 0;
	Check(!screen.Active(1000), "no load at first");
	screen.Begin(1000);
	screen.Begin(1100);
	Check(screen.Active(1100), "a load runs");
	Check(!screen.End(1100, lasted), "a panel right after the click does not end it");
	Check(screen.End(3000, lasted) && lasted == 2000, "a later one does, from the first start");
	Check(!screen.Active(3000) && !screen.End(3001, lasted), "once");
	screen.Begin(5000);
	Check(!screen.Active(5000 + fastload::Loading::MaxMs + 1), "it gives up after a while");
	screen.Cancel();
	Check(!screen.Active(5000), "cancel");
	screen.Begin(6000, 0);
	Check(screen.End(6050, lasted) && lasted == 50, "a screen that is up already can end at once");
	screen.Leave(7000);
	screen.Cancel();
	Check(!screen.End(7500, lasted) && screen.Leaving(7500), "leaving a game is not ended by a panel or a cancel");
	Check(screen.Arrived(8000, lasted) && lasted == 1000 && !screen.Active(8000), "the main menu ends it");
	Check(!screen.Arrived(8001, lasted), "once");
	screen.Leave(20'000);
	Check(screen.Active(20'000 + fastload::Loading::MaxMs + 1) && !screen.Active(20'000 + fastload::Loading::MaxMenuMs + 1), "the way to the menu may take longer");
	Check(screen.Arrived(60'000, lasted) && lasted == 40'000, "and still end");
	screen.Leave(9000);
	screen.Begin(9100);
	Check(!screen.Leaving(9100) && screen.End(9500, lasted), "a load after it is a normal one");

	// A console variable as the game lays it out: its name, held in the object, and the value as float and int.
	alignas(8) unsigned char variable[fastload::Cap::Size] {};
	const auto value = [&] { std::uint32_t v = 0; std::memcpy(&v, variable + fastload::Cap::IntOffset, sizeof(v)); return v; };
	const auto real  = [&] { float v = 0; std::memcpy(&v, variable + fastload::Cap::FloatOffset, sizeof(v)); return v; };
	const auto set   = [&](std::uint32_t v) {
		const float f = static_cast<float>(v);
		std::memcpy(variable + fastload::Cap::IntOffset, &v, sizeof(v));
		std::memcpy(variable + fastload::Cap::FloatOffset, &f, sizeof(f));
	};
	fastload::Cap cap;
	set(60);
	cap.Lift(variable);
	cap.Lift(nullptr);
	Check(value() == 60 && cap.Lifted() == 0, "something else at the address is left alone");
	const void*       text   = variable + 0x18;
	const std::size_t length = 13;
	std::memcpy(variable, &text, sizeof(text));
	std::memcpy(variable + 8, &length, sizeof(length));
	std::memcpy(variable + 0x18, "r_frame_limit", 14);
	cap.Lift(variable);
	cap.Lift(variable);
	Check(value() == 0 && real() == 0.0F && cap.Lifted() == 60, "lifted");
	cap.Restore(variable);
	cap.Restore(variable);
	Check(value() == 60 && real() == 60.0F, "put back");
	set(0);
	cap.Lift(variable);
	cap.Restore(variable);
	Check(value() == 0 && cap.Lifted() == 0, "no cap stays no cap");
	set(60);
	cap.Lift(variable);
	set(144);
	cap.Restore(variable);
	Check(value() == 144, "a cap set in between stays");

	ComPtr<ID3D12Device>       device;
	ComPtr<ID3D12CommandQueue> queue;
	ComPtr<IDXGIFactory4>      factory;
	D3D12_COMMAND_QUEUE_DESC   queueDesc {};
	if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))) || FAILED(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue)))
	    || FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
		std::printf("no Direct3D 12 here, only the loading state was tested\n");
		return Failures == 0 ? 0 : 1;
	}

	Check(fastload::present::Install([]() noexcept { return Skipping; }), "install");
	const HWND            window = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, nullptr, nullptr, nullptr, nullptr);
	DXGI_SWAP_CHAIN_DESC1 desc {};
	desc.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.BufferUsage      = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.BufferCount      = 2;
	desc.SwapEffect       = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	ComPtr<IDXGISwapChain1> chain;
	Check(SUCCEEDED(factory->CreateSwapChainForHwnd(queue.Get(), window, &desc, nullptr, nullptr, &chain)), "a second swap chain");
	if (!chain) return 1;

	const auto run = [&](int count) {
		const auto start = GetTickCount64();
		for (int i = 0; i < count; ++i) Check(SUCCEEDED(chain->Present(1, 0)), "present");
		return GetTickCount64() - start;
	};
	const auto waited = run(60);
	Check(fastload::present::Read().presents == 60 && fastload::present::Read().skipped == 0, "seen and left alone");
	Skipping         = true;
	const auto quick = run(60);
	Check(fastload::present::Read().skipped == 60 && fastload::present::Read().lastAsked == 1, "sent on without the wait");
	DXGI_PRESENT_PARAMETERS parameters {};
	Check(SUCCEEDED(chain->Present1(1, 0, &parameters)) && fastload::present::Read().skipped == 61, "Present1 too");
	std::printf("60 presents: %llu ms with the wait, %llu ms without\n", waited, quick);

	// A swap chain made for tearing gets the flag, where the system has it.
	const HWND              other = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, nullptr, nullptr, nullptr, nullptr);
	ComPtr<IDXGISwapChain1> tearing;
	desc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
	if (SUCCEEDED(factory->CreateSwapChainForHwnd(queue.Get(), other, &desc, nullptr, nullptr, &tearing))) {
		Check(fastload::present::Read().torn == 0, "no tearing on a chain without the flag");
		for (int i = 0; i < 10; ++i) Check(SUCCEEDED(tearing->Present(1, 0)), "present with tearing");
		Check(fastload::present::Read().torn == 10, "tearing on a chain with the flag");
	} else {
		std::printf("no tearing support here\n");
	}

	fastload::present::Remove();
	const auto before = fastload::present::Read().presents;
	run(2);
	Check(fastload::present::Read().presents == before, "removed");
	DestroyWindow(window);
	return Failures == 0 ? 0 : 1;
}
