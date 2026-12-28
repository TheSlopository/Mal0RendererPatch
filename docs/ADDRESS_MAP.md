# Address map: Mal0.dll picture renderer, 1.6.1170 → 1.5.97

All RVAs below are as in Mal0.dll **4.20.0**. Later builds are listed at the end with how their
addresses differ.

Mal0.dll (UBE Mal0 Follower, Nexus 199596) resolves engine addresses through one Address Library lookup
(`call 0x15e320` in the DLL, `mov edx, <id>` just before it). Some calls pick an SE or AE ID at
runtime (CommonLib `RELOCATION_ID` / `VariantID`); those already work on 1.5.97. The ones below are
AE-only immediates, used by the picture / live camera part (`cctv_live`), which the DLL switches
off on anything but 1.6.1170.

The patcher rewrites each AE immediate **at its call site** (not globally: some SE IDs also appear
in the DLL on purpose).

## Mapped by hand and checked in 1.5.97 code

Checked against a memory dump of the running 1.5.97 game (the exe on disk is Steam-DRM encrypted).

| Use in Mal0.dll | AE ID | SE ID | Check |
|---|---|---|---|
| Frame hook: call to `Main::Draw` at +0x11D | 36558 | 35559 | `E8` at 35559+0x11D lands on 35560 (`Main::Draw`) |
| `Main::Draw` (compared with the call target) | 36559 | 35560 | se_ae.csv, confidence 3 |
| Water stage: `jmp` at +0x23 | 106580 | 99935 | `E9` at +0x23 → 99939 |
| Water stage: `call` at +0x18 (BSShaderAccumulator vfunc 43) | 106582 | 99937 | `E8` at +0x18 → 99939 |
| Water stage target | 106584 | 99939 | target of both above |
| NiCamera function called on the picture camera | 70641 | 69271 | sizes 0x460/0x490, neighbours 0x30, 0x1b0 match |
| BSLight function | 108278 | 101291 | size 0x1d0 both; neighbours at constant ID offset 13 |
| `BSGraphics::State::useEarlyZ` (byte) | 411494 | 525013 | AE State+0x59, SE State+0x55 (CommonLib `GetUseEarlyZ`) |

## Renderer state block (RendererShadowState)

AE 388819.. = SE 524773.. (ID + 135954), identical field offsets in both.

| AE ID | SE ID | Offset |
|---|---|---|
| 388819 | 524773 | +0x00 |
| 388820 | 524774 | +0x04 |
| 388822 | 524776 | +0x0C |
| 388823 | 524777 | +0x10 |
| 388824 | 524778 | +0x14 |
| 388840 | 524794 | +0x88 |
| 388841 | 524795 | +0x8C |
| 388845 | 524799 | +0x9C |

## From the public SE↔AE table / CommonLib pairs

| AE ID | SE ID | What |
|---|---|---|
| 38054 | 37026 | `Actor::ModifyAnimationUpdateData` (hooked) |
| 77240 | 75455 | Renderer function |
| 77247 | 75462 | Renderer function |
| 77258 | 75472 | Renderer function |
| 77453 | 75654 | Renderer function |
| 77454 | 75647 | RenderTargetManager function |
| 106436 | 99789 | Renderer function |
| 106516 | 99871 | `BSLightingShaderProperty::GetRenderPasses` (hooked) |
| 106564 | 99920 | BSShaderAccumulator function |
| 106919 | 100211 | BSCullingProcess function |
| 106921 | 100213 | BSCullingProcess function |
| 107362 | 100601 | `BSWaterShader::SetupTechnique` (hooked) |
| 390951 | 513211 | ShadowSceneNode array |
| 411393 | 524907 | Renderer singleton |
| 411451 | 524970 | RenderTargetManager singleton |
| 414660 | 527731 | ImageSpaceManager singleton |

IDs 208965/208967/254668/255404/263373/263374 in the DLL come from runtime SE/AE pairs (vtables)
and need no change.

## Version gates to skip

- `"game version {} - the live feeds are made for 1.6.1170 only: OFF"` (InstallHook, ~0x14f685)
- `"the picture could not be taken (that needs game 1.6.1170)"` (selfie side, ~0x9776e)

## IDs built in memory (`mov qword [rsp+x], imm32`, then CommonLib's REL::ID helper)

These don't go through `mov edx, imm32`. A sweep of every instruction form and of the data
sections found no others.

| Instruction at | AE ID | SE ID | What |
|---|---|---|---|
| 0x14067C | 388819 | 524773 | renderer shadow state |
| 0x14BA2C | 390951 | 513211 | ShadowSceneNode array (picture render) |
| 0x14BAE8 | 390951 | 513211 | ShadowSceneNode array |

## Vtable lookups (AE-only immediates in the renderer)

| AE ID | SE ID | What |
|---|---|---|
| 254668 | 304424 | `BSLightingShaderProperty` vtable |
| 255404 | 305798 | `BSLight` vtable |

## Renderer field offsets (1.6.1130 layout → 1.5.97)

1.6.1130 appended two render targets (indices unchanged), so everything in `BSGraphics::Renderer`
after the render-target array sits 0x60 further in (CommonLib: `depthStencils` SE 0x1FB8, AE1130
0x2018). Found by surveying every non-stack displacement 0x1FB8..0x2A00 in Mal0.dll.

| disp32 at | AE | SE | Instruction |
|---|---|---|---|
| 0x13F9B8 | 0x2020 | 0x1FC0 | `mov rax, [rax+rbx+0x2020]` (helper the picture render checks) |
| 0x1423F3 | 0x2020 | 0x1FC0 | `mov rcx, [rax+rbx+0x2020]` |
| 0x1487AE | 0x2020 | 0x1FC0 | `mov rdx, [rax+rbx+0x2020]` |
| 0x1494C4 | 0x2020 | 0x1FC0 | `mov rdx, [rax+rbx+0x2020]` |
| 0x14E202 | 0x2018 | 0x1FB8 | `mov rdi, [rax+0x2018]` |
| 0x14E68E | 0x2440 | 0x23E0 | `mov r13, [rax+0x2440]` |

`RenderTargetManager` also changed at 1.6.1130 (depth-stencil properties 0xC78 → 0xCB0), but
Mal0.dll only passes it as `this` to the game's own functions, so nothing to patch there.

## Open risk

Structure offsets compiled into the DLL's renderer code. Among rendering classes CommonLib only marks
`BSGraphics::State` as differing between SE and AE; no full offset survey has been done.

## Sources

- SE/AE ID table and offsets: https://github.com/alandtse/skyrim_vr_address_library (`se_ae.csv`, `offsets-1-5-97-0.csv`, `offsets-1-6-1170.0.csv`)
- AE function names: https://github.com/meh321/AddressLibraryDatabase (`skyrimae.rename`)

## Hook space (trampoline)

Mal0.dll reserves its CommonLib trampoline once (`InitOnceBeginInitialize`); later `AllocTrampoline`
calls are ignored. On 1.6.1170 InstallHook asks first, for 0x80 bytes. On 1.5.97 it is skipped, so the
0x40 bytes asked for by the rest of the plugin are all there is. Each hook target takes 14 bytes:

| Build | Rest of the plugin | InstallHook | Total | Fits 64 |
|---|---|---|---|---|
| 4.25.0 and older | 28 | 28 | 56 | yes |
| 4.26.2 to 4.37.0 | 42 (Lag hook added) | 28 | 70 | no: the game closes at startup |

For those builds the patcher zeroes the INIT_ONCE before calling InstallHook, so its own 0x80 request
goes through. The first block is SKSE's, has no release function and is left alone.

| Build | INIT_ONCE | Trampoline object | AllocTrampoline |
|---|---|---|---|
| 4.26.2 | 0x295468 | 0x295640 | 0x15ECD0 |
| 4.28.11 | 0x2A6088 | 0x2A62F0 | 0x16C630 |
| 4.28.17 | 0x2AA1E8 | 0x2AA460 | 0x16E920 |
| 4.28.21 | 0x2AD928 | 0x2ADBA0 | 0x1706B0 |
| 4.30.0 | 0x2B3CF8 | 0x2B3F50 | 0x174C70 |
| 4.36.0 | 0x2C2FF8 | 0x2C3280 | 0x180500 |
| 4.36.2 | 0x2C3038 | 0x2C32C0 | 0x180A40 |
| 4.37.0 | 0x2D5838 | 0x2D5AC0 | 0x18CE20 |

## Supported builds

| Build | TimeDateStamp | sha256 (start) | Sites | Off flag | Init-ran marker | InstallHook |
|---|---|---|---|---|---|---|
| 4.20.0 | 0x6B16F1FF | 824d0487 | `IdSites.h` | 0x28EE9D | 0x27D240 | 0x14E870 |
| 4.24.0 | 0x6B1A124B | 3711ac0c | `IdSites.h` +0x340 | 0x28EE4D | 0x27D200 | 0x14EBB0 |
| 4.25.0 | 0x6B1B48D1 | 2e33f8da | `IdSites425.h` | 0x29491E | 0x282250 | 0x151D80 |
| 4.26.2 | 0x6B1BE91B | 27f9d34e | `IdSites425.h` +0x3810 | 0x29B39A | 0x2872C0 | 0x155590 |
| 4.28.11 | 0x6B1D2108 | 68186615 | `IdSites425.h` +0x11170 | 0x2AC03C | 0x297310 | 0x162EF0 |
| 4.28.17 | 0x6B20631C | 4f941751 | `IdSites425.h` +0x13460 | 0x2B01FC | 0x29B360 | 0x1651E0 |
| 4.28.21 | 0x6B231B46 | 402d6867 | `IdSites425.h` +0x151F0 | 0x2B398C | 0x29E370 | 0x166F70 |
| 4.30.0 | 0x6B243E0B | 0d72ca78 | `IdSites425.h` +0x18E70 | 0x2BDD5E | 0x2A4430 | 0x16ABF0 |
| 4.36.0 | 0x6B2A5967 | c524f42b | `IdSites425.h` +0x24890, from 0x14E130 on +0x247B0 | 0x2CD1D9 | 0x2B33E0 | 0x176530 |
| 4.36.2 | 0x6B2B4E63 | 24831b3d | `IdSites425.h` +0x24DD0, from 0x14E130 on +0x24CF0 | 0x2CD219 | 0x2B3410 | 0x176A70 |
| 4.37.0 | 0x6B31A03C | 25031a63 | `IdSites437.h` | 0x2DFB09 | 0x2C4510 | 0x182E80 |

**4.24.0**: the renderer region (0x13F000..0x150200 in 4.20.0) is the same code moved by +0x340: the
same 85 Address Library IDs in the same order, the same renderer offsets, and instruction-for-
instruction identical apart from rip-relative and branch displacements and one switch jump table.

**4.25.0**: the renderer changed (it now holds an upscaler's dynamic resolution off while it takes a
picture), so it was surveyed afresh with the same method:

- the same 82 direct ID sites, plus 6 new ones for three `BSGraphics::State` fields, all
  1.6.1170-only and absent from the public SE/AE table, mapped by the State layout (CommonLib:
  State singleton SE 524998 / AE 411479; the two tables line up entry for entry around them):

| AE ID | SE ID | Field | AE / SE offset in State |
|---|---|---|---|
| 411505 | 525023 | `dynamicResolutionWidthRatio` | 0x104 / 0xFC |
| 411506 | 525024 | `dynamicResolutionHeightRatio` | 0x108 / 0x100 |
| 411509 | 525027 | `dynamicResolutionLock` | 0x118 / 0x110 |

- the 3 stored IDs; two of them are now built as `mov qword [rbp-0x58], imm32` (48 C7 45 A8,
  imm32 at +4) instead of the `[rsp+x]` form;
- the same 6 renderer offsets (a fresh survey of every non-stack displacement 0x1FB8..0x2A00);
- a sweep of every ID-sized immediate in the whole DLL against 4.20.0: every other new value is a
  runtime SE/AE pair, a format-argument constant or data read as code.

**4.26.2**: the renderer region (0x142000..0x153400 in 4.25.0) is the same code moved by +0x3810:
instruction-for-instruction identical apart from rip-relative and branch displacements and one
switch jump table, with the same 91 IDs and 6 renderer offsets. The only new Address Library IDs in
the DLL are a runtime SE/AE pair (40436 / 41453), which needs no patch.

**4.28.11**: the same renderer code once more, +0x11170 from 4.25.0 (+0xD960 from 4.26.2), with the
same 91 IDs and 6 renderer offsets. New IDs elsewhere in the DLL are all runtime SE/AE pairs
(22289 / 22769, 230692 / 187407, 514417 / 400564), which need no patch.

**4.28.17**: the same renderer code once more, +0x13460 from 4.25.0 (+0x22F0 from 4.28.11), with the
same 91 IDs and 6 renderer offsets, and the same 70 bytes of hooks. New IDs elsewhere in the DLL are a
runtime SE/AE pair (37588 / 38538), which needs no patch.

**4.28.21**: the same renderer code once more, +0x151F0 from 4.25.0 (+0x1D90 from 4.28.17), with the
same 91 IDs and 6 renderer offsets, and the same 70 bytes of hooks. New IDs elsewhere in the DLL are
runtime SE/AE pairs (12176 / 12315, 15833 / 16072, 66859 / 68115, 66977 / 68234, 66983 / 68240,
186711 / 229553), which need no patch.

**4.30.0**: the same renderer code once more, +0x18E70 from 4.25.0 (+0x3C80 from 4.28.21), with the
same 91 IDs and 6 renderer offsets, and the same 70 bytes of hooks. No new Address Library IDs
anywhere in the DLL (the new ID-sized numbers are jump tables, flag masks and a `std::format`
argument descriptor).

**4.36.0**: one renderer function changed, the one that writes a picture's file (0x14E130 in 4.25.0):
it no longer converts the path to narrow text for its log line and is 0xE0 bytes shorter. It has no
patch sites. Everything else in the renderer is the same code, moved by two amounts: +0x24890 from
4.25.0 before that function, +0x247B0 after it. Same 91 IDs, 6 renderer offsets and 70 bytes of hooks.
New IDs elsewhere are runtime SE/AE pairs (12204 / 12332, 36407 / 37401, 37618 / 38571,
523657 / 410196, 523928 / 410508, 524907 / 411393), which need no patch.

**4.36.2**: the same renderer code as 4.36.0, moved by +0x540. Same IDs, offsets and hooks.

**4.37.0**: two renderer functions were recompiled (0x168120 and 0x173710 in 4.36.2; 0x174610 and
0x17FBF0 here). The first now builds two of its IDs in memory (388819 and 411393) instead of passing
them in `edx`: 86 `mov edx` sites + 5 stored ones, still 91 in all. The same IDs, the same structure
offsets, 6 renderer offsets and 70 bytes of hooks. The rest is the same code, moved by three amounts.

Every patch site and check was verified against each file before release.
