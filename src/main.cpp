// Mal0RendererPatch: switches on the picture / live camera renderer inside Mal0.dll 4.20.0 on
// Skyrim SE 1.5.97, which Mal0.dll itself only allows on 1.6.1170.
//
// At SKSE's PostLoad (every plugin's Load has run, so the load order does not matter):
//   1. check that the loaded Mal0.dll is exactly the build this was made for (PE header, every
//      patch site, the instructions around its "live feeds off" flag); otherwise change nothing;
//   2. rewrite each 1.6.1170 Address Library ID in Mal0.dll's code with the 1.5.97 one (82 sites),
//      and the renderer field offsets that moved in 1.6.1130 (6 sites);
//   3. its renderer init skipped installing because of the version check and set its "off" flag:
//      clear that flag and call its InstallHook, as its init would have done on 1.6.1170.
// Mal0.dll on disk is never changed. See docs/ADDRESS_MAP.md.

#include "IdSites.h"
#include "Win.h"

namespace Mal0RP
{
	namespace
	{
		// Mal0.dll 4.20.0 (sha256 824d0487...de1e1c68)
		constexpr std::uint32_t kSizeOfImage = 0x2B0000;
		constexpr std::uint32_t kTimeDateStamp = 0x6B16F1FF;

		// byte: 1 = the picture / live camera part is off (set when the version check fails)
		constexpr std::uint32_t kOffFlag = 0x28EE9D;
		// pointer its renderer init writes first thing: non-zero once that init has run
		constexpr std::uint32_t kInitRanMarker = 0x27D240;
		// void InstallHook(): its renderer's hooks (frame, water stage, render passes, animation)
		constexpr std::uint32_t kInstallHook = 0x14E870;

		struct Expect
		{
			std::uint32_t                rva;
			std::array<std::uint8_t, 16> bytes;
			std::size_t                  count;
			const char*                  what;
		};

		// Instructions that must be as surveyed before anything is written.
		constexpr std::array kExpect{
			// cmp [rip+0x13F880 -> kOffFlag], bl ; in its init, right before the call to InstallHook
			Expect{ 0x14F617, { 0x38, 0x1D, 0x80, 0xF8, 0x13, 0x00 }, 6, "init's check of the off flag" },
			// call InstallHook
			Expect{ 0x14F623, { 0xE8, 0x48, 0xF2, 0xFF, 0xFF }, 5, "init's call to InstallHook" },
			// mov byte [rip+0x13F6F8 -> kOffFlag], 1 ; the version check's failure path
			Expect{ 0x14F79E, { 0xC6, 0x05, 0xF8, 0xF6, 0x13, 0x00, 0x01 }, 7, "init setting the off flag" },
			// cmp byte [rip+0x140027 -> kOffFlag], 0 ; the picture service refusing while off
			Expect{ 0x14EE6F, { 0x80, 0x3D, 0x27, 0x00, 0x14, 0x00, 0x00 }, 7, "picture service's check of the off flag" },
			// InstallHook's prologue
			Expect{ kInstallHook, { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x70, 0x10, 0x48, 0x89, 0x78, 0x18, 0x4C }, 16, "InstallHook's start" },
		};

		std::string Hex(const std::uint8_t* a_bytes, std::size_t a_count)
		{
			std::string out;
			for (std::size_t i = 0; i < a_count; ++i) {
				out += std::format("{:02X}", a_bytes[i]);
			}
			return out;
		}

		bool Verify(std::uintptr_t a_base)
		{
			bool ok = true;
			for (const auto& e : kExpect) {
				const auto at = reinterpret_cast<const std::uint8_t*>(a_base + e.rva);
				if (std::memcmp(at, e.bytes.data(), e.count) != 0) {
					logger::error("Mal0.dll+{:X} ({}) is {}, expected {}", e.rva, e.what, Hex(at, e.count), Hex(e.bytes.data(), e.count));
					ok = false;
				}
			}
			for (const auto& s : kIdSites) {
				const auto    at = reinterpret_cast<const std::uint8_t*>(a_base + s.rva);
				std::uint32_t id = 0;
				std::memcpy(&id, at + 1, sizeof(id));
				if (at[0] != 0xBA || id != s.ae) {
					logger::error("Mal0.dll+{:X}: expected mov edx, {} - found {}", s.rva, s.ae, Hex(at, 5));
					ok = false;
				}
			}
			for (const auto& s : kStoredIdSites) {
				const auto    at = reinterpret_cast<const std::uint8_t*>(a_base + s.rva);
				std::uint32_t id = 0;
				std::memcpy(&id, at + 5, sizeof(id));
				if (at[0] != 0x48 || at[1] != 0xC7 || at[2] != 0x44 || at[3] != 0x24 || id != s.ae) {
					logger::error("Mal0.dll+{:X}: expected mov qword [rsp+x], {} - found {}", s.rva, s.ae, Hex(at, 9));
					ok = false;
				}
			}
			for (const auto& s : kOffsetSites) {
				std::uint32_t disp = 0;
				std::memcpy(&disp, reinterpret_cast<const void*>(a_base + s.rva), sizeof(disp));
				if (disp != s.ae) {
					logger::error("Mal0.dll+{:X}: expected renderer offset {:X} - found {:X}", s.rva, s.ae, disp);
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
			if (mal0->sizeOfImage != kSizeOfImage || mal0->timeDateStamp != kTimeDateStamp) {
				logger::error("this is not Mal0.dll 4.20.0 (expected image size {:X}, timestamp {:X}) - nothing done", kSizeOfImage, kTimeDateStamp);
				return;
			}
			if (!Verify(mal0->base)) {
				logger::error("Mal0.dll's code is not as surveyed (another patch, or a different build) - nothing done");
				return;
			}

			const auto base = mal0->base;
			const auto initRan = *reinterpret_cast<const std::uintptr_t*>(base + kInitRanMarker) != 0;
			const auto offFlag = reinterpret_cast<volatile std::uint8_t*>(base + kOffFlag);
			logger::info("its renderer init has {}run; off flag {}", initRan ? "" : "NOT ", static_cast<int>(*offFlag));
			if (!initRan) {
				logger::error("Mal0.dll's renderer init never ran - nothing done");
				return;
			}

			std::size_t written = 0;
			for (const auto& s : kIdSites) {
				if (!Win::Write(base + s.rva + 1, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} of {} sites - its renderer stays off", s.rva, written, kIdSites.size());
					*offFlag = 1;
					return;
				}
				++written;
			}
			for (const auto& s : kStoredIdSites) {
				if (!Win::Write(base + s.rva + 5, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} IDs - its renderer stays off", s.rva, written);
					*offFlag = 1;
					return;
				}
				++written;
			}
			logger::info("{} Address Library IDs rewritten for 1.5.97", written);

			written = 0;
			for (const auto& s : kOffsetSites) {
				if (!Win::Write(base + s.rva, &s.se, sizeof(s.se))) {
					logger::critical("could not write Mal0.dll+{:X} after {} of {} offsets - its renderer stays off", s.rva, written, kOffsetSites.size());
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
			const auto    install = reinterpret_cast<void (*)()>(base + kInstallHook);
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
