// Mal0RendererPatch: switches on the picture / live camera renderer inside Mal0.dll on Skyrim SE
// 1.5.97, which Mal0.dll itself only allows on 1.6.1170. Supported Mal0.dll builds: see kBuilds.
//
// At SKSE's PostLoad (every plugin's Load has run, so the load order does not matter):
//   1. check that the loaded Mal0.dll is exactly one of the builds this was made for (PE header,
//      every patch site, the instructions around its "live feeds off" flag); otherwise change nothing;
//   2. rewrite each 1.6.1170 Address Library ID in Mal0.dll's code with the 1.5.97 one (85-91 sites),
//      and the renderer field offsets that moved in 1.6.1130 (6 sites);
//   3. its renderer init skipped installing because of the version check and set its "off" flag:
//      clear that flag and call its InstallHook, as its init would have done on 1.6.1170.
// Mal0.dll on disk is never changed. See docs/ADDRESS_MAP.md.

#include "IdSites.h"
#include "IdSites425.h"
#include "IdSites437.h"
#include "Log.h"
#include "Win.h"

namespace Mal0RP
{
	namespace
	{
		// One supported Mal0.dll build: how to recognise it, where its patch sites are and where
		// its renderer init, InstallHook and "off" flag sit.
		struct Build
		{
			const char*                   name;
			std::uint32_t                 sizeOfImage;
			std::uint32_t                 timeDateStamp;
			std::span<const IdSite>       ids;
			std::span<const StoredIdSite> storedIds;
			std::span<const OffsetSite>   offsets;
			// added to every site RVA above (a build whose code is another build's, moved)
			std::uint32_t                 siteShift;
			// byte: 1 = the picture / live camera part is off (set when the version check fails)
			std::uint32_t                 offFlag;
			// pointer its renderer init writes first thing: non-zero once that init has run
			std::uint32_t                 initRanMarker;
			// void InstallHook(): its renderer's hooks (frame, water stage, render passes, animation)
			std::uint32_t                 installHook;
			std::uint32_t                 initCheck;     // cmp [rip+x], bl     (init, before calling InstallHook)
			std::uint32_t                 initCall;      // call InstallHook
			std::uint32_t                 initSet;       // mov byte [rip+x], 1 (init, version check failed)
			std::uint32_t                 serviceCheck;  // cmp byte [rip+x], 0 (picture service refusing while off)
			// Its hook space (CommonLib trampoline), see GiveHookSpace. 0 = the build fits without help.
			std::uint32_t                 trampolineOnce{ 0 };     // INIT_ONCE: set once the space is reserved
			std::uint32_t                 trampolineOnceLea{ 0 };  // lea rsi, [rip+x] of it, in the reserving function
			std::uint32_t                 trampoline{ 0 };         // the Trampoline object
			std::uint32_t                 trampolineLea{ 0 };      // lea rax, [rip+x] of it, in its getter
			std::uint32_t                 allocTrampoline{ 0 };    // AllocTrampoline(size, true)
			// A function in the middle changed size: sites from lateFrom on moved by lateShift instead.
			std::uint32_t                 lateFrom{ 0xFFFFFFFF };
			std::uint32_t                 lateShift{ 0 };

			// where a surveyed site is in this build
			constexpr std::uint32_t At(std::uint32_t a_rva) const
			{
				return a_rva + (a_rva >= lateFrom ? lateShift : siteShift);
			}
		};

		constexpr std::array kBuilds{
			// sha256 824d0487...de1e1c68
			Build{ "4.20.0", 0x2B0000, 0x6B16F1FF, kIdSites420, kStoredIdSites420, kOffsetSites420, 0x000,
				0x28EE9D, 0x27D240, 0x14E870, 0x14F617, 0x14F623, 0x14F79E, 0x14EE6F },
			// sha256 3711ac0c...0647b721: 4.20.0's renderer code moved by +0x340
			Build{ "4.24.0", 0x2B0000, 0x6B1A124B, kIdSites420, kStoredIdSites420, kOffsetSites420, 0x340,
				0x28EE4D, 0x27D200, 0x14EBB0, 0x14F957, 0x14F963, 0x14FADE, 0x14F1AF },
			// sha256 2e33f8da...1fd6e547: renderer code changed, surveyed afresh (IdSites425.h)
			Build{ "4.25.0", 0x2B6000, 0x6B1B48D1, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x000,
				0x29491E, 0x282250, 0x151D80, 0x152B57, 0x152B63, 0x152CDE, 0x15237F },
			// sha256 27f9d34e...116ad366: 4.25.0's renderer code moved by +0x3810
			Build{ "4.26.2", 0x2BD000, 0x6B1BE91B, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x3810,
				0x29B39A, 0x2872C0, 0x155590, 0x156367, 0x156373, 0x1564EE, 0x155B8F,
				0x295468, 0x15F029, 0x295640, 0x167329, 0x15ECD0 },
			// sha256 68186615...52dd5681: the same renderer code again, +0x11170 from 4.25.0
			Build{ "4.28.11", 0x2CE000, 0x6B1D2108, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x11170,
				0x2AC03C, 0x297310, 0x162EF0, 0x163CC7, 0x163CD3, 0x163E4E, 0x1634EF,
				0x2A6088, 0x16C989, 0x2A62F0, 0x1769B9, 0x16C630 },
			// sha256 4f941751...5f7462da: the same renderer code again, +0x13460 from 4.25.0
			Build{ "4.28.17", 0x2D2000, 0x6B20631C, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x13460,
				0x2B01FC, 0x29B360, 0x1651E0, 0x165FB7, 0x165FC3, 0x16613E, 0x1657DF,
				0x2AA1E8, 0x16EC79, 0x2AA460, 0x178E39, 0x16E920 },
			// sha256 402d6867...0b92b8b: the same renderer code again, +0x151F0 from 4.25.0
			Build{ "4.28.21", 0x2D5000, 0x6B231B46, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x151F0,
				0x2B398C, 0x29E370, 0x166F70, 0x167D47, 0x167D53, 0x167ECE, 0x16756F,
				0x2AD928, 0x170A09, 0x2ADBA0, 0x17ABB9, 0x1706B0 },
			// sha256 0d72ca78...2e9c3ecc: the same renderer code again, +0x18E70 from 4.25.0
			Build{ "4.30.0", 0x2E1000, 0x6B243E0B, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x18E70,
				0x2BDD5E, 0x2A4430, 0x16ABF0, 0x16B9C7, 0x16B9D3, 0x16BB4E, 0x16B1EF,
				0x2B3CF8, 0x174FE9, 0x2B3F50, 0x17EFB9, 0x174C70 },
			// sha256 c524f42b...125b93d4: the picture-file function (4.25.0's 0x14E130, no sites in it)
			// got 0xE0 shorter; the rest is the same code, +0x24890 before it and +0x247B0 after it
			Build{ "4.36.0", 0x2F0000, 0x6B2A5967, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x24890,
				0x2CD1D9, 0x2B33E0, 0x176530, 0x177307, 0x177313, 0x17748E, 0x176B2F,
				0x2C2FF8, 0x180879, 0x2C3280, 0x18A789, 0x180500, 0x14E130, 0x247B0 },
			// sha256 24831b3d...99e238b2: 4.36.0's renderer code moved by +0x540
			Build{ "4.36.2", 0x2F0000, 0x6B2B4E63, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x24DD0,
				0x2CD219, 0x2B3410, 0x176A70, 0x177847, 0x177853, 0x1779CE, 0x17706F,
				0x2C3038, 0x180DB9, 0x2C32C0, 0x18ACC9, 0x180A40, 0x14E130, 0x24CF0 },
			// sha256 25031a63...abf304f4: two renderer functions recompiled, own site list
			Build{ "4.37.0", 0x304000, 0x6B31A03C, kIdSites437, kStoredIdSites437, kOffsetSites437, 0x000,
				0x2DFB09, 0x2C4510, 0x182E80, 0x183C57, 0x183C63, 0x183DDE, 0x18347F,
				0x2D5838, 0x18D199, 0x2D5AC0, 0x197059, 0x18CE20 },
		};

		struct Expect
		{
			std::uint32_t                rva;
			std::array<std::uint8_t, 16> bytes;
			std::size_t                  count;
			const char*                  what;
		};

		std::int32_t Rel32(std::uint32_t a_from, std::uint32_t a_insnSize, std::uint32_t a_to)
		{
			return static_cast<std::int32_t>(a_to - (a_from + a_insnSize));
		}

		std::array<std::uint8_t, 16> WithValue(std::array<std::uint8_t, 16> a_bytes, std::size_t a_at, std::int32_t a_value)
		{
			std::memcpy(a_bytes.data() + a_at, &a_value, sizeof(a_value));
			return a_bytes;
		}

		// Instructions that must be as surveyed before anything is written: the three that touch
		// the off flag (each must point at it), the init's call (must land on InstallHook) and
		// InstallHook's prologue.
		std::array<Expect, 5> Expected(const Build& b)
		{
			return { {
				{ b.initCheck, WithValue({ 0x38, 0x1D }, 2, Rel32(b.initCheck, 6, b.offFlag)), 6, "init's check of the off flag" },
				{ b.initCall, WithValue({ 0xE8 }, 1, Rel32(b.initCall, 5, b.installHook)), 5, "init's call to InstallHook" },
				{ b.initSet, WithValue({ 0xC6, 0x05, 0, 0, 0, 0, 0x01 }, 2, Rel32(b.initSet, 7, b.offFlag)), 7, "init setting the off flag" },
				{ b.serviceCheck, WithValue({ 0x80, 0x3D, 0, 0, 0, 0, 0x00 }, 2, Rel32(b.serviceCheck, 7, b.offFlag)), 7, "picture service's check of the off flag" },
				{ b.installHook, { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x70, 0x10, 0x48, 0x89, 0x78, 0x18, 0x4C }, 16, "InstallHook's start" },
			} };
		}

		// Same, for what GiveHookSpace relies on: where the trampoline and its INIT_ONCE are, and
		// InstallHook reserving 0x80 bytes itself.
		std::array<Expect, 4> ExpectedTrampoline(const Build& b)
		{
			const auto size = b.installHook + 0x9F;
			const auto call = b.installHook + 0xA4;
			return { {
				{ b.trampolineOnceLea, WithValue({ 0x48, 0x8D, 0x35 }, 3, Rel32(b.trampolineOnceLea, 7, b.trampolineOnce)), 7, "hook space's INIT_ONCE" },
				{ b.trampolineLea, WithValue({ 0x48, 0x8D, 0x05 }, 3, Rel32(b.trampolineLea, 7, b.trampoline)), 7, "hook space's object" },
				{ size, { 0xB9, 0x80, 0x00, 0x00, 0x00 }, 5, "InstallHook's hook space size" },
				{ call, WithValue({ 0xE8 }, 1, Rel32(call, 5, b.allocTrampoline)), 5, "InstallHook reserving hook space" },
			} };
		}

		std::string Hex(const std::uint8_t* a_bytes, std::size_t a_count)
		{
			std::string out;
			for (std::size_t i = 0; i < a_count; ++i) {
				out += std::format("{:02X}", a_bytes[i]);
			}
			return out;
		}

		bool Verify(std::uintptr_t a_base, const Build& a_build)
		{
			bool       ok = true;
			const auto check = [&](const Expect& e) {
				const auto at = reinterpret_cast<const std::uint8_t*>(a_base + e.rva);
				if (std::memcmp(at, e.bytes.data(), e.count) != 0) {
					logger::error("Mal0.dll+{:X} ({}) is {}, expected {}", e.rva, e.what, Hex(at, e.count), Hex(e.bytes.data(), e.count));
					ok = false;
				}
			};
			for (const auto& e : Expected(a_build)) {
				check(e);
			}
			if (a_build.trampolineOnce) {
				for (const auto& e : ExpectedTrampoline(a_build)) {
					check(e);
				}
			}
			for (const auto& s : a_build.ids) {
				const auto    at = reinterpret_cast<const std::uint8_t*>(a_base + a_build.At(s.rva));
				std::uint32_t id = 0;
				std::memcpy(&id, at + 1, sizeof(id));
				if (at[0] != 0xBA || id != s.ae) {
					logger::error("Mal0.dll+{:X}: expected mov edx, {} - found {}", a_build.At(s.rva), s.ae, Hex(at, 5));
					ok = false;
				}
			}
			for (const auto& s : a_build.storedIds) {
				const auto    at = reinterpret_cast<const std::uint8_t*>(a_base + a_build.At(s.rva));
				std::uint32_t id = 0;
				std::memcpy(&id, at + s.immAt, sizeof(id));
				const bool rspForm = s.immAt == 5 && at[2] == 0x44 && at[3] == 0x24;
				const bool rbpForm = s.immAt == 4 && at[2] == 0x45;
				if (at[0] != 0x48 || at[1] != 0xC7 || !(rspForm || rbpForm) || id != s.ae) {
					logger::error("Mal0.dll+{:X}: expected mov qword [rsp/rbp+x], {} - found {}", a_build.At(s.rva), s.ae, Hex(at, s.immAt + 4));
					ok = false;
				}
			}
			for (const auto& s : a_build.offsets) {
				std::uint32_t disp = 0;
				std::memcpy(&disp, reinterpret_cast<const void*>(a_base + a_build.At(s.rva)), sizeof(disp));
				if (disp != s.ae) {
					logger::error("Mal0.dll+{:X}: expected renderer offset {:X} - found {:X}", a_build.At(s.rva), s.ae, disp);
					ok = false;
				}
			}
			return ok;
		}

		// Mal0.dll reserves hook space once; later requests are ignored. On 1.6.1170 its renderer asks
		// first, for 0x80 bytes. On 1.5.97 the renderer is skipped, so the 0x40 asked for by the rest of
		// the plugin is all there is: from 4.26.2 (its Lag hook) the renderer's hooks no longer fit and
		// CommonLib closes the game ("Failed to handle allocation request"). Resetting the INIT_ONCE lets
		// InstallHook's own request through, so its hooks get a new block. The hooks already in stay in
		// the old block, which is SKSE's and is not freed.
		bool HookSpaceIsAsExpected(std::uintptr_t a_base, const Build& a_build)
		{
			if (!a_build.trampolineOnce) {
				return true;
			}
			const auto at = [&](std::size_t a_offset) { return *reinterpret_cast<const std::uint64_t*>(a_base + a_build.trampoline + a_offset); };
			const auto once = *reinterpret_cast<const std::uint64_t*>(a_base + a_build.trampolineOnce);
			const auto release = at(0x78), data = at(0x80), capacity = at(0x88), used = at(0x90);
			logger::info("its hook space: {} of {} bytes used", used, capacity);
			// 2 = INIT_ONCE complete. A release function would free the block its hooks are in.
			return once == 2 && data != 0 && release == 0 && used <= capacity;
		}

		void GiveHookSpace(std::uintptr_t a_base, const Build& a_build)
		{
			if (a_build.trampolineOnce) {
				*reinterpret_cast<volatile std::uint64_t*>(a_base + a_build.trampolineOnce) = 0;
				logger::info("its renderer will reserve hook space of its own");
			}
		}

		void Patch()
		{
			const auto version = REL::Module::get().version();
			if (version != REL::Version(1, 5, 97, 0)) {
				logger::info("game {}: made for 1.5.97 only - nothing done", version.string());
				return;
			}

			const auto mal0 = Win::FindModule(L"Mal0.dll");
			if (!mal0) {
				logger::warn("Mal0.dll is not loaded - nothing done");
				return;
			}
			logger::info("Mal0.dll at {:X}, image size {:X}, timestamp {:X}", mal0->base, mal0->sizeOfImage, mal0->timeDateStamp);
			const Build* build = nullptr;
			for (const auto& b : kBuilds) {
				if (mal0->sizeOfImage == b.sizeOfImage && mal0->timeDateStamp == b.timeDateStamp) {
					build = &b;
				}
			}
			if (!build) {
				std::string known;
				for (const auto& b : kBuilds) {
					known += std::format("{}{}", known.empty() ? "" : ", ", b.name);
				}
				logger::error("this Mal0.dll build is not one this patch knows ({}) - nothing done; a new Mal0 version needs a new version of this patch", known);
				return;
			}
			logger::info("Mal0.dll {}", build->name);
			if (!Verify(mal0->base, *build)) {
				logger::error("Mal0.dll's code is not as surveyed (another patch, or a different build) - nothing done");
				return;
			}

			const auto base = mal0->base;
			const auto initRan = *reinterpret_cast<const std::uintptr_t*>(base + build->initRanMarker) != 0;
			const auto offFlag = reinterpret_cast<volatile std::uint8_t*>(base + build->offFlag);
			logger::info("its renderer init has {}run; off flag {}", initRan ? "" : "NOT ", static_cast<int>(*offFlag));
			if (!initRan) {
				logger::error("Mal0.dll's renderer init never ran - nothing done");
				return;
			}
			if (!HookSpaceIsAsExpected(base, *build)) {
				logger::error("Mal0.dll's hook space is not as expected - nothing done");
				return;
			}

			std::size_t written = 0;
			for (const auto& s : build->ids) {
				if (!Win::Write(base + build->At(s.rva) + 1, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} of {} sites - its renderer stays off", build->At(s.rva), written, build->ids.size());
					*offFlag = 1;
					return;
				}
				++written;
			}
			for (const auto& s : build->storedIds) {
				if (!Win::Write(base + build->At(s.rva) + s.immAt, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} IDs - its renderer stays off", build->At(s.rva), written);
					*offFlag = 1;
					return;
				}
				++written;
			}
			logger::info("{} Address Library IDs rewritten for 1.5.97", written);

			written = 0;
			for (const auto& s : build->offsets) {
				if (!Win::Write(base + build->At(s.rva), &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} of {} offsets - its renderer stays off", build->At(s.rva), written, build->offsets.size());
					*offFlag = 1;
					return;
				}
				++written;
			}
			logger::info("{} renderer field offsets moved to the 1.5.97 layout (depth-stencil block 0x60 earlier)", written);

			if (*offFlag == 0) {
				logger::warn("its off flag is already clear: its init installed the renderer itself - InstallHook not called again");
				return;
			}

			GiveHookSpace(base, *build);
			*offFlag = 0;
			std::uint32_t code = 0;
			const auto    install = reinterpret_cast<void (*)()>(base + build->installHook);
			logger::info("calling its InstallHook (its own log, SKSE\\Mal0.log, says how it went)");
			if (!Win::CallGuarded(install, code)) {
				*offFlag = 1;
				logger::critical("InstallHook faulted (exception {:08X}) - its renderer switched off again", code);
				return;
			}
			if (*offFlag != 0) {
				logger::warn("InstallHook turned the renderer off again - see SKSE\\Mal0.log for why");
				return;
			}
			logger::info("InstallHook done: Mal0's picture renderer is on");
		}

		void OnMessage(SKSE::MessagingInterface::Message* a_msg)
		{
			if (a_msg->type == SKSE::MessagingInterface::kPostLoad) {
				Patch();
			}
		}
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .log = false });
	Mal0RP::Log::Open();
	logger::info("Mal0RendererPatch {} ({}) on game {}", MAL0RP_VERSION, MAL0RP_BUILD, REL::Module::get().version().string());

	const auto messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(Mal0RP::OnMessage)) {
		logger::critical("could not register for SKSE messages");
		return false;
	}
	return true;
}
