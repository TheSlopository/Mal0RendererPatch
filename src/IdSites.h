// Patch sites surveyed in Mal0.dll 4.20.0 (also used for 4.24.0, whose code is the same moved by +0x340;
// see main.cpp kBuilds). 4.25.0 has its own survey in IdSites425.h.
// Each entry: RVA of a `mov edx, imm32` (BA xx xx xx xx) that feeds an Address Library lookup,
// the 1.6.1170 ID it holds, and the 1.5.97 ID to write instead.
#pragma once

#include <array>
#include <cstdint>

namespace Mal0RP
{
	struct IdSite
	{
		std::uint32_t rva;
		std::uint32_t ae;
		std::uint32_t se;
	};

	inline constexpr std::array<IdSite, 82> kIdSites420{ {
		{ 0x13F8D7, 411393, 524907 },
		{ 0x13F90D, 411393, 524907 },
		{ 0x13F95D, 411393, 524907 },
		{ 0x13F9A7, 411393, 524907 },
		{ 0x13FD3F, 388819, 524773 },
		{ 0x13FD6B, 388819, 524773 },
		{ 0x13FD97, 388819, 524773 },
		{ 0x13FDC3, 388819, 524773 },
		{ 0x140066, 411494, 525013 },
		{ 0x1400E3, 388822, 524776 },
		{ 0x140104, 388823, 524777 },
		{ 0x140125, 388824, 524778 },
		{ 0x140168, 388820, 524774 },
		{ 0x140195, 388819, 524773 },
		{ 0x140249, 388819, 524773 },
		{ 0x14026A, 411393, 524907 },
		{ 0x1407DE, 388819, 524773 },
		{ 0x140B73, 388820, 524774 },
		{ 0x140BA9, 388822, 524776 },
		{ 0x140BD0, 388823, 524777 },
		{ 0x140BF7, 388824, 524778 },
		{ 0x1423E2, 411393, 524907 },
		{ 0x14281F, 411393, 524907 },
		{ 0x143500, 390951, 513211 },
		{ 0x144B50, 108278, 101291 },
		{ 0x144C6B, 255404, 305798 },
		{ 0x145CBB, 414660, 527731 },
		{ 0x1463EB, 411393, 524907 },
		{ 0x147EB3, 390951, 513211 },
		{ 0x147F2E, 106564, 99920 },
		{ 0x1482EA, 70641, 69271 },
		{ 0x1483D9, 77453, 75654 },
		{ 0x1483FA, 77454, 75647 },
		{ 0x14841B, 411451, 524970 },
		{ 0x148455, 411451, 524970 },
		{ 0x14848D, 411451, 524970 },
		{ 0x1484C7, 411451, 524970 },
		{ 0x1484FE, 411451, 524970 },
		{ 0x148538, 411451, 524970 },
		{ 0x148572, 411451, 524970 },
		{ 0x1485AC, 411451, 524970 },
		{ 0x1485E6, 77240, 75455 },
		{ 0x148607, 411393, 524907 },
		{ 0x148634, 411451, 524970 },
		{ 0x148668, 77247, 75462 },
		{ 0x148689, 411393, 524907 },
		{ 0x1486AF, 388819, 524773 },
		{ 0x1486D0, 388840, 524794 },
		{ 0x1486F1, 388841, 524795 },
		{ 0x14874A, 411393, 524907 },
		{ 0x148787, 411393, 524907 },
		{ 0x1487C8, 411393, 524907 },
		{ 0x148970, 411494, 525013 },
		{ 0x148C3D, 106919, 100211 },
		{ 0x148CA9, 106921, 100213 },
		{ 0x148F05, 388845, 524799 },
		{ 0x148F2A, 388819, 524773 },
		{ 0x148F5A, 106436, 99789 },
		{ 0x148F9B, 388845, 524799 },
		{ 0x148FC0, 388819, 524773 },
		{ 0x14917D, 411494, 525013 },
		{ 0x149468, 411393, 524907 },
		{ 0x1494A5, 411393, 524907 },
		{ 0x14970E, 390951, 513211 },
		{ 0x14A450, 411393, 524907 },
		{ 0x14A490, 411393, 524907 },
		{ 0x14A4D0, 411393, 524907 },
		{ 0x14A53A, 411393, 524907 },
		{ 0x14B76D, 390951, 513211 },
		{ 0x14E6CB, 411393, 524907 },
		{ 0x14E766, 77258, 75472 },
		{ 0x14E787, 411393, 524907 },
		{ 0x14E7C4, 411393, 524907 },
		{ 0x14E8B8, 36558, 35559 },
		{ 0x14E8F4, 36559, 35560 },
		{ 0x14E98D, 106580, 99935 },
		{ 0x14E9B2, 106582, 99937 },
		{ 0x14E9D7, 106584, 99939 },
		{ 0x14EB07, 107362, 100601 },
		{ 0x14EC0C, 38054, 37026 },
		{ 0x14EC89, 254668, 304424 },
		{ 0x14ECAA, 106516, 99871 },
	} };

	// Field offsets into BSGraphics::Renderer past its render-target array. 1.6.1130 added two
	// render targets (appended, so target indices are unchanged), moving everything after the
	// array 0x60 further in (CommonLib: depthStencils SE 0x1FB8, AE1130 0x2018). Each entry: RVA
	// of the disp32 inside the instruction, its 1.6.1130 value, the 1.5.97 value.
	struct OffsetSite
	{
		std::uint32_t rva;
		std::uint32_t ae;
		std::uint32_t se;
	};

	inline constexpr std::array<OffsetSite, 6> kOffsetSites420{ {
		{ 0x13F9B8, 0x2020, 0x1FC0 },  // mov rax, [rax+rbx+depthStencils[0] + 8]
		{ 0x1423F3, 0x2020, 0x1FC0 },  // mov rcx, [rax+rbx+...]
		{ 0x1487AE, 0x2020, 0x1FC0 },  // mov rdx, [rax+rbx+...]
		{ 0x1494C4, 0x2020, 0x1FC0 },  // mov rdx, [rax+rbx+...]
		{ 0x14E202, 0x2018, 0x1FB8 },  // mov rdi, [rax+depthStencils[0]]
		{ 0x14E68E, 0x2440, 0x23E0 },  // mov r13, [rax+0x2440] (inside depthStencils)
	} };

	// IDs built in memory for CommonLib's REL::ID helper: `mov qword ptr [rsp+disp8], imm32`
	// (48 C7 44 24 xx imm32, imm32 at +5) or, from 4.25.0 also `mov qword ptr [rbp+disp8], imm32`
	// (48 C7 45 xx imm32, imm32 at +4), then `lea rcx, [...]; call`.
	struct StoredIdSite
	{
		std::uint32_t rva;
		std::uint32_t immAt;  // offset of the imm32 inside the instruction
		std::uint32_t ae;
		std::uint32_t se;
	};

	inline constexpr std::array<StoredIdSite, 3> kStoredIdSites420{ {
		{ 0x14067C, 5, 388819, 524773 },  // renderer shadow state
		{ 0x14BA2C, 5, 390951, 513211 },  // ShadowSceneNode array (the picture render)
		{ 0x14BAE8, 5, 390951, 513211 },  // ShadowSceneNode array
	} };
}
