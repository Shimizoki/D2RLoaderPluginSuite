#include "present.hpp"

#include <windows.h>

#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <atomic>

using Microsoft::WRL::ComPtr;

namespace fastload::present {
namespace {

constexpr std::size_t PresentSlot  = 8;  // IDXGISwapChain::Present
constexpr std::size_t Present1Slot = 22; // IDXGISwapChain1::Present1

using PresentFn  = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using Present1Fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);

std::atomic<SkipFn>     Skip { nullptr };
std::atomic<PresentFn>  Original { nullptr };
std::atomic<Present1Fn> Original1 { nullptr };
void**                  Table = nullptr;
std::atomic_uint64_t    Presents { 0 };
std::atomic_uint64_t    Skipped { 0 };
std::atomic_uint32_t    LastAsked { 0 };
std::atomic_uint64_t    Torn { 0 };
std::atomic_uint32_t    ChainFlags { 0 };
std::atomic_uint32_t    Buffers { 0 };
std::atomic_bool        Exclusive { false };
thread_local int        Depth = 0; // Present can call Present1 inside

auto Interval(UINT asked, UINT flags) noexcept -> UINT {
	if (Depth > 0 || (flags & DXGI_PRESENT_TEST) != 0) return asked;
	++Presents;
	LastAsked        = asked;
	const auto check = Skip.load();
	if (asked == 0 || check == nullptr || !check()) return asked;
	++Skipped;
	return 0;
}

// Without the tearing flag, a flip model swap chain still hands out its buffers at the pace of the display, only
// more than one per refresh. The flag is only valid on a chain made for it, outside exclusive fullscreen.
auto Tearing(IDXGISwapChain* chain) noexcept -> UINT {
	DXGI_SWAP_CHAIN_DESC desc {};
	if (FAILED(chain->GetDesc(&desc))) return 0;
	BOOL exclusive = FALSE;
	if (FAILED(chain->GetFullscreenState(&exclusive, nullptr))) exclusive = FALSE;
	ChainFlags = desc.Flags;
	Buffers    = desc.BufferCount;
	Exclusive  = exclusive != FALSE;
	return (desc.Flags & DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) != 0 && !exclusive ? DXGI_PRESENT_ALLOW_TEARING : 0;
}

HRESULT STDMETHODCALLTYPE OnPresent(IDXGISwapChain* chain, UINT interval, UINT flags) {
	const UINT used = Interval(interval, flags);
	++Depth;
	const UINT    tear   = used != interval ? Tearing(chain) : 0;
	HRESULT       result = Original.load()(chain, used, flags | tear);
	if (tear != 0 && result == DXGI_ERROR_INVALID_CALL) result = Original.load()(chain, used, flags);
	else if (tear != 0) ++Torn;
	--Depth;
	return result;
}

HRESULT STDMETHODCALLTYPE OnPresent1(IDXGISwapChain1* chain, UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS* parameters) {
	const UINT used = Interval(interval, flags);
	++Depth;
	const UINT    tear   = used != interval ? Tearing(chain) : 0;
	HRESULT       result = Original1.load()(chain, used, flags | tear, parameters);
	if (tear != 0 && result == DXGI_ERROR_INVALID_CALL) result = Original1.load()(chain, used, flags, parameters);
	else if (tear != 0) ++Torn;
	--Depth;
	return result;
}

auto Swap(void** slot, void* from, void* to) noexcept -> bool {
	DWORD protect = 0;
	if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &protect)) return false;
	const bool swapped = InterlockedCompareExchangePointer(slot, to, from) == from;
	DWORD      unused  = 0;
	VirtualProtect(slot, sizeof(void*), protect, &unused);
	return swapped;
}

// A swap chain of our own on a hidden window, only to reach the shared method table.
auto FindTable() noexcept -> void** {
	ComPtr<ID3D12Device>       device;
	ComPtr<ID3D12CommandQueue> queue;
	ComPtr<IDXGIFactory4>      factory;
	ComPtr<IDXGISwapChain1>    chain;
	D3D12_COMMAND_QUEUE_DESC   queueDesc {};
	if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))) || FAILED(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue)))
	    || FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return nullptr;

	const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr, nullptr, nullptr);
	if (window == nullptr) return nullptr;
	DXGI_SWAP_CHAIN_DESC1 desc {};
	desc.Width            = 8;
	desc.Height           = 8;
	desc.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.BufferUsage      = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.BufferCount      = 2;
	desc.SwapEffect       = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	void** table = nullptr;
	if (SUCCEEDED(factory->CreateSwapChainForHwnd(queue.Get(), window, &desc, nullptr, nullptr, &chain))) table = *reinterpret_cast<void***>(chain.Get());
	chain.Reset();
	DestroyWindow(window);
	return table;
}

}

auto Install(SkipFn skip) noexcept -> bool {
	if (Table != nullptr) return false;
	void** table = FindTable();
	if (table == nullptr) return false;
	// The table can be patched over by others later, so this code must never be unloaded.
	HMODULE self = nullptr;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&OnPresent), &self)) return false;

	Skip = skip;
	void* present  = table[PresentSlot];
	void* present1 = table[Present1Slot];
	Original       = reinterpret_cast<PresentFn>(present);
	Original1      = reinterpret_cast<Present1Fn>(present1);
	if (!Swap(&table[PresentSlot], present, reinterpret_cast<void*>(&OnPresent))) return false;
	if (!Swap(&table[Present1Slot], present1, reinterpret_cast<void*>(&OnPresent1))) {
		Swap(&table[PresentSlot], reinterpret_cast<void*>(&OnPresent), present);
		return false;
	}
	Table = table;
	return true;
}

void Remove() noexcept {
	Skip = nullptr; // from here the hooks only pass through, also where another hook sits on top of them
	if (Table == nullptr) return;
	Swap(&Table[PresentSlot], reinterpret_cast<void*>(&OnPresent), reinterpret_cast<void*>(Original.load()));
	Swap(&Table[Present1Slot], reinterpret_cast<void*>(&OnPresent1), reinterpret_cast<void*>(Original1.load()));
	Table = nullptr;
}

auto Read() noexcept -> Counts { return { Presents.load(), Skipped.load(), LastAsked.load(), Torn.load(), ChainFlags.load(), Buffers.load(), Exclusive.load() }; }

}
