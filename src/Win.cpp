#include "Win.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <cstring>

namespace Mal0RP::Win
{
	std::optional<Module> FindModule(const wchar_t* a_name)
	{
		const auto handle = ::GetModuleHandleW(a_name);
		if (!handle) {
			return std::nullopt;
		}
		const auto base = reinterpret_cast<std::uintptr_t>(handle);
		const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
		if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
			return std::nullopt;
		}
		const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + static_cast<std::uintptr_t>(dos->e_lfanew));
		if (nt->Signature != IMAGE_NT_SIGNATURE) {
			return std::nullopt;
		}
		return Module{ base, nt->OptionalHeader.SizeOfImage, nt->FileHeader.TimeDateStamp };
	}

	bool Write(std::uintptr_t a_dst, const void* a_src, std::size_t a_count)
	{
		const auto dst = reinterpret_cast<void*>(a_dst);
		DWORD      old = 0;
		if (!::VirtualProtect(dst, a_count, PAGE_EXECUTE_READWRITE, &old)) {
			return false;
		}
		std::memcpy(dst, a_src, a_count);
		DWORD unused = 0;
		::VirtualProtect(dst, a_count, old, &unused);
		::FlushInstructionCache(::GetCurrentProcess(), dst, a_count);
		return true;
	}

	bool CallGuarded(void (*a_fn)(), std::uint32_t& a_exceptionCode)
	{
		a_exceptionCode = 0;
		__try {
			a_fn();
			return true;
		} __except (a_exceptionCode = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
			return false;
		}
	}
}
