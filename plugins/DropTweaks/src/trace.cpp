#include "trace.hpp"

#include "report.hpp"

#include <Windows.h>
#include <intrin.h>

#include <cstdint>
#include <cstdio>
#include <set>
#include <string>

namespace trace {

namespace {

constexpr int      MaxTraces = 100;   // per start of the game
constexpr int      MaxFrames = 16;
constexpr uint32_t MaxCode   = 8192; // bytes of one function

int                Traces = 0;
std::set<uint32_t> Dumped;

// True if the bytes before `at` are a call.
auto AfterCall(const uint8_t* at) -> bool {
	if (at[-5] == 0xE8) return true;
	for (int length = 2; length <= 7; ++length) {
		if (at[-length] == 0xFF && ((at[-length + 1] >> 3) & 7) == 2) return true;
	}
	return false;
}

void Dump(uintptr_t exe, uint32_t begin, uint32_t end) {
	if (!Dumped.insert(begin).second) return;
	const uint32_t size = end - begin < MaxCode ? end - begin : MaxCode;
	std::string    hex;
	hex.reserve(size * 2);
	for (uint32_t i = 0; i < size; ++i) {
		char byte[3];
		std::snprintf(byte, sizeof(byte), "%02X", reinterpret_cast<const uint8_t*>(exe + begin)[i]);
		hex += byte;
	}
	char head[64];
	std::snprintf(head, sizeof(head), "CODE\t0x%X\t0x%X\t", begin, end);
	report::Line(head + hex);
}

// The start of the function that has this part. A large function can be in several parts.
auto Primary(uintptr_t exe, const RUNTIME_FUNCTION* function) -> uint32_t {
	for (int depth = 0; depth < 8; ++depth) {
		const auto* info = reinterpret_cast<const uint8_t*>(exe + function->UnwindData);
		if ((info[0] >> 3 & UNW_FLAG_CHAININFO) == 0) break;
		const int codes = (info[2] + 1) & ~1;
		function        = reinterpret_cast<const RUNTIME_FUNCTION*>(info + 4 + codes * 2);
	}
	return function->BeginAddress;
}

// Scans the stack, because the unwind data can stop at the jumps of other plugins.
void Scan(uintptr_t exe) {
	const auto* dos  = reinterpret_cast<const IMAGE_DOS_HEADER*>(exe);
	const auto* nt   = reinterpret_cast<const IMAGE_NT_HEADERS*>(exe + dos->e_lfanew);
	const auto  size = nt->OptionalHeader.SizeOfImage;
	const auto* slot = static_cast<const uintptr_t*>(_AddressOfReturnAddress());
	const auto* top  = reinterpret_cast<const uintptr_t*>(reinterpret_cast<const NT_TIB*>(NtCurrentTeb())->StackBase);

	std::string list;
	int         found = 0;
	for (; slot < top && found < MaxFrames; ++slot) {
		const uintptr_t value = *slot;
		if (value < exe + 0x1000 || value >= exe + size) continue;
		DWORD64     base     = 0;
		const auto* function = RtlLookupFunctionEntry(value, &base, nullptr);
		if (function == nullptr || base != exe || !AfterCall(reinterpret_cast<const uint8_t*>(value))) continue;
		const auto     rva   = static_cast<uint32_t>(value - exe);
		const uint32_t begin = Primary(exe, function);
		char           frame[48];
		std::snprintf(frame, sizeof(frame), "\t0x%X(0x%X)", rva, begin);
		list += frame;
		// The part that starts the function, and the part with the call.
		DWORD64 ignored = 0;
		if (const auto* first = RtlLookupFunctionEntry(exe + begin, &ignored, nullptr)) Dump(exe, first->BeginAddress, first->EndAddress);
		Dump(exe, function->BeginAddress, function->EndAddress);
		++found;
	}
	report::Line("STACK" + list);
}

// The dispatcher of object operations loads the table of operate functions here: lea rbx, [rip + table].
constexpr uint32_t TableUseRva = 0x593887;
constexpr uint32_t MaxNumber   = 80;

void DumpOperate(uintptr_t exe, uint32_t number) {
	const auto* use = reinterpret_cast<const uint8_t*>(exe + TableUseRva);
	if (number >= MaxNumber || use[0] != 0x48 || use[1] != 0x8D || use[2] != 0x1D) return;
	const auto*     table = reinterpret_cast<const uintptr_t*>(use + 7 + *reinterpret_cast<const int32_t*>(use + 3));
	const uintptr_t value = table[number];
	char            line[64];
	std::snprintf(line, sizeof(line), "OPFN\t%u\t0x%llX", number, static_cast<unsigned long long>(value - exe));
	report::Line(line);
	DWORD64     base     = 0;
	const auto* function = value > exe ? RtlLookupFunctionEntry(value, &base, nullptr) : nullptr;
	if (function != nullptr && base == exe) Dump(exe, function->BeginAddress, function->EndAddress);
}

}

void Callers(const D2RL::PluginContext* context) noexcept {
	if (context == nullptr || Traces >= MaxTraces) return;
	++Traces;
	__try {
		Scan(context->exeBase);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		Traces = MaxTraces;
	}
}

void OperateFunction(const D2RL::PluginContext* context, uint32_t number) noexcept {
	if (context == nullptr) return;
	__try {
		DumpOperate(context->exeBase, number);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
	}
}

}
