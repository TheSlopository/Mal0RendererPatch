# Mal0RendererPatch

An SKSE plugin that switches on the picture renderer inside Mal0.dll from
[UBE Mal0 Follower](https://www.nexusmods.com/skyrimspecialedition/mods/199596) on Skyrim SE
1.5.97. The DLL only turns that renderer on for 1.6.1170. With this patch, on 1.5.97:

- Mal0 takes her selfies with her own renderer, finish and toast included
- the live TV feeds in her holding cell work

## How it works

At startup it patches Mal0.dll **in memory**: each Address Library ID that exists only for
1.6.1170 is rewritten to its 1.5.97 equivalent, a few renderer field offsets are moved to the
1.5.97 layout, and the renderer is switched on. Mal0.dll on disk is never changed.

It checks everything first. If the game isn't 1.5.97, or the loaded Mal0.dll isn't one of the exact
builds it supports, it changes nothing and says why in its log
(`Documents\My Games\Skyrim Special Edition\SKSE\Mal0RendererPatch.log`). Each new Mal0.dll
build therefore needs a new version of this patch.

[docs/ADDRESS_MAP.md](docs/ADDRESS_MAP.md) lists every patched address, its 1.5.97 match and how it
was checked.

## Requirements

- Skyrim SE 1.5.97
- SKSE64
- Address Library for SKSE Plugins
- UBE Mal0 Follower with Mal0.dll 4.20.0 to 4.37.0 (builds 4.20.0, 4.24.0, 4.25.0, 4.26.2, 4.28.11, 4.28.17, 4.28.21, 4.30.0, 4.36.0, 4.36.2 and 4.37.0)

## Install

Install the archive with your mod manager; load order doesn't matter.

Mal0's own picture writer needs the game's screenshot name to be a plain name, not a full path.
This comes from Mal0.dll, not this patch: the patch only switches her renderer on and doesn't
touch how she names or saves files. In
`Documents\My Games\Skyrim Special Edition\Skyrim.ini`, under `[Display]`, use:

```
sScreenShotBaseName=ScreenShot
```

With a full path there, the thumbnail overwrites the picture and the loading-screen texture
lands in the wrong folder.

## Building

GitHub Actions builds it (`Build` workflow, run by hand or by pushing a `v*` tag). CommonLibSSE-NG
is a submodule pinned to v19.0.0.

## Credits and license

- Mal0, Mal0.dll and all her assets belong to UBE Mal0 Follower's author; her model is by Scragboy.
- [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) by alandtse and contributors.
- [SKSE64](https://skse.silverlock.org/) by the SKSE team (ianpatt, behippo, purple pillow, Silverlock).
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) by meh321.
- The SE/AE ID tables from [skyrim_vr_address_library](https://github.com/alandtse/skyrim_vr_address_library)
  and [AddressLibraryDatabase](https://github.com/meh321/AddressLibraryDatabase).
- Written with Claude (Anthropic).

GPL-3.0-or-later, since it links CommonLibSSE-NG.
