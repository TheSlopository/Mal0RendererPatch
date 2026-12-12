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
				0x29B39A, 0x2872C0, 0x155590, 0x156367, 0x156373, 0x1564EE, 0x155B8F },
			// sha256 68186615...52dd5681: the same renderer code again, +0x11170 from 4.25.0
			Build{ "4.28.11", 0x2CE000, 0x6B1D2108, kIdSites425, kStoredIdSites425, kOffsetSites425, 0x11170,
				0x2AC03C, 0x297310, 0x162EF0, 0x163CC7, 0x163CD3, 0x163E4E, 0x1634EF },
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
			const auto shift = a_build.siteShift;
			for (const auto& e : Expected(a_build)) {
				const auto at = reinterpret_cast<const std::uint8_t*>(a_base + e.rva);
				if (std::memcmp(at, e.bytes.data(), e.count) != 0) {
					logger::error("Mal0.dll+{:X} ({}) is {}, expected {}", e.rva, e.what, Hex(at, e.count), Hex(e.bytes.data(), e.count));
					ok = false;
				}
			}
			for (const auto& s : a_build.ids) {
				const auto    at = reinterpret_cast<const std::uint8_t*>(a_base + s.rva + shift);
				std::uint32_t id = 0;
				std::memcpy(&id, at + 1, sizeof(id));
				if (at[0] != 0xBA || id != s.ae) {
					logger::error("Mal0.dll+{:X}: expected mov edx, {} - found {}", s.rva + shift, s.ae, Hex(at, 5));
					ok = false;
				}
			}
			for (const auto& s : a_build.storedIds) {
				const auto    at = reinterpret_cast<const std::uint8_t*>(a_base + s.rva + shift);
				std::uint32_t id = 0;
				std::memcpy(&id, at + s.immAt, sizeof(id));
				const bool rspForm = s.immAt == 5 && at[2] == 0x44 && at[3] == 0x24;
				const bool rbpForm = s.immAt == 4 && at[2] == 0x45;
				if (at[0] != 0x48 || at[1] != 0xC7 || !(rspForm || rbpForm) || id != s.ae) {
					logger::error("Mal0.dll+{:X}: expected mov qword [rsp/rbp+x], {} - found {}", s.rva + shift, s.ae, Hex(at, s.immAt + 4));
					ok = false;
				}
			}
			for (const auto& s : a_build.offsets) {
				std::uint32_t disp = 0;
				std::memcpy(&disp, reinterpret_cast<const void*>(a_base + s.rva + shift), sizeof(disp));
				if (disp != s.ae) {
					logger::error("Mal0.dll+{:X}: expected renderer offset {:X} - found {:X}", s.rva + shift, s.ae, disp);
					ok = false;
				}
			}
			return ok;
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
			const auto shift = build->siteShift;
			const auto initRan = *reinterpret_cast<const std::uintptr_t*>(base + build->initRanMarker) != 0;
			const auto offFlag = reinterpret_cast<volatile std::uint8_t*>(base + build->offFlag);
			logger::info("its renderer init has {}run; off flag {}", initRan ? "" : "NOT ", static_cast<int>(*offFlag));
			if (!initRan) {
				logger::error("Mal0.dll's renderer init never ran - nothing done");
				return;
			}

			std::size_t written = 0;
			for (const auto& s : build->ids) {
				if (!Win::Write(base + s.rva + shift + 1, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} of {} sites - its renderer stays off", s.rva + shift, written, build->ids.size());
					*offFlag = 1;
					return;
				}
				++written;
			}
			for (const auto& s : build->storedIds) {
				if (!Win::Write(base + s.rva + shift + s.immAt, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} IDs - its renderer stays off", s.rva + shift, written);
					*offFlag = 1;
					return;
				}
				++written;
			}
			logger::info("{} Address Library IDs rewritten for 1.5.97", written);

			written = 0;
			for (const auto& s : build->offsets) {
				if (!Win::Write(base + s.rva + shift, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} of {} offsets - its renderer stays off", s.rva + shift, written, build->offsets.size());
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
	SKSE::Init(a_skse);
	logger::info("Mal0RendererPatch {} ({}) on game {}", MAL0RP_VERSION, MAL0RP_BUILD, REL::Module::get().version().string());

	const auto messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(Mal0RP::OnMessage)) {
		logger::critical("could not register for SKSE messages");
		return false;
	}
	return true;
}
