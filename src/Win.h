#pragma once

// Thin Win32 helpers. Win.cpp includes <Windows.h>, which does not mix with CommonLib's own
// Windows declarations, so it is built without the precompiled header and exposes plain types.

#include <cstddef>
#include <cstdint>
#include <optional>

namespace Mal0RP::Win
{
	struct Module
	{
		std::uintptr_t base;
		std::uint32_t  sizeOfImage;
		std::uint32_t  timeDateStamp;
	};

	// A module already loaded in this process, with fields from its PE header.
	std::optional<Module> FindModule(const wchar_t* a_name);

	// Copies bytes over (possibly read-only / executable) memory and flushes the instruction cache.
	bool Write(std::uintptr_t a_dst, const void* a_src, std::size_t a_count);

	// Calls a_fn under structured exception handling; on a fault returns false and the code.
	bool CallGuarded(void (*a_fn)(), std::uint32_t& a_exceptionCode);
}
