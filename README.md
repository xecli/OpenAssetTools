<p align="center"><img src="docs/images/header.jpg" width="888" alt="OpenAssetTools IW5 Xbox 360: fastfile tools for Modern Warfare 3 on Xbox 360"></p>

<p align="center">
  <a href="https://github.com/xecli/OpenAssetTools/releases"><img src="https://img.shields.io/badge/release-xenon--v0.1.0--beta.1-orange" alt="Release xenon-v0.1.0-beta.1"></a>
  <a href="#requirements"><img src="https://img.shields.io/badge/platform-Xbox%20360%20%7C%20MW3%20TU24-107C10" alt="Platform: Xbox 360, MW3 TU24"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPL--3.0-blue" alt="Licence: GPL-3.0"></a>
  <a href="https://www.patreon.com/c/XeCLI"><img src="https://img.shields.io/badge/Patreon-Support-F96854?logo=patreon&logoColor=white" alt="Support on Patreon"></a>
  <!-- DISCORD_INVITE: put the invite code in place of DISCORD_INVITE and move the next line out of this comment.
  <a href="https://discord.gg/DISCORD_INVITE"><img src="https://img.shields.io/badge/Discord-Join-5865F2?logo=discord&logoColor=white" alt="Discord"></a>
  -->
</p>

# OpenAssetTools IW5 Xbox 360

**Release: OpenAssetTools IW5 Xbox xenon-v0.1.0-beta.1** (pre-release, tag `xenon-v0.1.0-beta.1`)

**Documentation: [xecli.github.io/OpenAssetTools](https://xecli.github.io/OpenAssetTools/)**, the guide and full
reference for the IW5 Xbox 360 support.

This fork of [OpenAssetTools](https://github.com/Laupetin/OpenAssetTools) (OAT) adds support for the **Xbox 360 build
of Call of Duty: Modern Warfare 3, title update 24** (game `IW5XENON`). It reads and writes MW3 Xbox 360 fastfiles for
every asset type the game loads, dumps them to editable files, builds custom map packages and converts images to and
from the console's texture format. It is for modders who make maps and mods for MW3 on the Xbox 360, played with
[CodXe IW5](https://github.com/xecli/codxe). The other games OAT supports work as they do upstream.

## Requirements

| | |
|---|---|
| Computer | 64-bit Windows 10 or 11 with the Microsoft Visual C++ 2015-2022 Redistributable (x64) for the release binaries; Linux when built from source |
| Game files | Your own copy of Modern Warfare 3 for the Xbox 360 with **title update 24**. OAT ships no game content |
| To play the results | [CodXe IW5](https://github.com/xecli/codxe) on an Xbox 360 that runs unsigned code (RGH, JTAG or a development kit), or in Xenia Canary. Written fastfiles are unsigned, and CodXe IW5 loads them |
| For new sounds | The Xbox 360 SDK's `xma2encode` ([Sounds](docs/IW5XenonGuide.md#sounds)) |

## Download and install

1. Download `oat-xenon-v0.1.0-beta.1.zip` from the [Releases page](https://github.com/xecli/OpenAssetTools/releases).
2. Extract it to any folder (not inside the game folder). The tools need no installation.
3. Open a command prompt there and run a tool with `--help`, or drop map folders and images on `MapPackager.exe` and
   `XenonImageConverter.exe`.
4. Start with [the IW5 Xbox 360 guide](docs/IW5XenonGuide.md).

```
Unlinker --search-path "<game folder>" -o dump/mp_dome mp_dome.ff
Linker --base-folder dump/mp_dome --asset-search-path dump/mp_dome --source-search-path dump/mp_dome/zone_source -l mp_dome.ff mp_dome
MapPackager mp_example
```

## Features

### Fastfiles

| Feature | Details |
|---|---|
| Read every asset type | MW3 Xbox 360 fastfiles (big-endian, LZX compressed) load with every asset type the game loads from a fastfile. [IW5 Xenon](docs/IW5Xenon.md) |
| Dump (Unlinker) | Lists or dumps a fastfile to files plus a zone definition that links it again; streamed images are read from the game's `imagefile<n>.pak` files. [Unlinking](docs/IW5XenonGuide.md#unlinking-dumping-a-fastfile) |
| Build (Linker) | Builds fastfiles from files and from assets of loaded stock fastfiles (`-l`); a file replaces the stock asset of the same name, and assets can be referenced instead of shipped (`<type>,,<name>`). [Linking](docs/IW5XenonGuide.md#linking-building-a-fastfile), [Building on a stock fastfile](docs/IW5XenonGuide.md#building-on-a-stock-fastfile) |
| Map zones | Stock map zones (clip map, world, paths, effects, entities) can be dumped, edited and linked again. [Linking](docs/IW5Xenon.md#linking) |
| Mod fastfiles | `mod.ff` override zones for CodXe IW5: scripts, rawfiles, string tables, menus, materials, fonts. [Linking](docs/IW5XenonGuide.md#linking-building-a-fastfile) |
| Menus | Menu lists decompile to `.menu` text and link back from (edited) text. [Supported asset types](docs/SupportedAssetTypes.md#iw5-xenon-call-of-duty-modern-warfare-3-xbox-360) |
| Log files | `--log-file <file>` writes the output with the tool version and arguments, for problem reports. [The tools](docs/IW5XenonGuide.md#the-tools) |
| Safety checks | Zones with assets the game never loads from a fastfile are refused, and map zones that ship an arena file or font get a warning. [Linking](docs/IW5Xenon.md#linking) |

### Dump formats

| Assets | Format |
|---|---|
| Materials, technique sets, shaders | IW5 material JSON with the Xbox 360 fields; `.techset` and `.tech` text; shader programs as stored (precompiled Xenon microcode) |
| Images | DDS with all mip levels (untiled and byte-swapped); load back from `.dds` or `.xbox360.img` |
| Models and animations | As stored (`.xbox360.xmodel`, `.xbox360.xmodelsurfs`, `.xbox360.xanim`); models also from the model JSON and glTF LODs |
| World assets | JSON with binary arrays: clip map, com world, gfx world, glass world, path data, effects world, vehicle tracks; map entities as `.ents` text |
| Sounds | Alias lists as CSV; loaded sounds as RIFF XMA2 (`.xma`) |
| Game data | Weapons, attachments, vehicles, tracers and physics presets as IW5 info strings or JSON; effects, impact and surface effect tables as JSON; string tables, rawfiles, localize entries; scripts as `.gscbin` |

The full table, with the notes for each asset type, is in
[SupportedAssetTypes.md](docs/SupportedAssetTypes.md#iw5-xenon-call-of-duty-modern-warfare-3-xbox-360).

### Tools

| Tool | Details |
|---|---|
| `Unlinker` | Lists and dumps MW3 Xbox 360 fastfiles. [Unlinking](docs/IW5XenonGuide.md#unlinking-dumping-a-fastfile) |
| `Linker` | Builds MW3 Xbox 360 fastfiles. [Linking](docs/IW5XenonGuide.md#linking-building-a-fastfile) |
| `MapPackager` (new) | Turns a map folder (map zone, loading screen, optional preview pictures and `map.json`) into a CodXe IW5 usermaps package: loading screen and preview zones, `map.arena` and the modes the map's entities support. [Custom maps](docs/IW5XenonGuide.md#custom-maps-mappackager), [MapPackager reference](docs/IW5Xenon.md#mappackager) |
| `XenonImageConverter` (new) | Turns `.png` and `.dds` files into console images (`.xbox360.img`, DXT1 or DXT5 with a full mip chain), and dumped `.dds` images into `.png`. [Images](docs/IW5XenonGuide.md#images) |

### Fonts

| Feature | Details |
|---|---|
| TrueType fonts | Fonts compile from a TrueType file and the IW5 font JSON. [Fonts](docs/IW5XenonGuide.md#fonts) |
| Button icons | `keepGlyphsFrom` keeps the stock controller button icons; `glyphImages` replaces glyphs with PNG files. [Fonts reference](docs/IW5Xenon.md#fonts) |
| Layout options | `alignTo`, `fitWidthTo`, `glyphScale`, `matchAdvanceOf`, `fallbackFile` place and size the text like the stock font. [Fonts reference](docs/IW5Xenon.md#fonts) |
| Stock font checks | Each font is compared with the stock font it replaces, with `[font.*]` warning codes; `"metricsCheck": "error"` refuses a font that breaks a rule. [Checks against the stock font](docs/IW5Xenon.md#checks-against-the-stock-font) |

### Sounds

Loaded sounds link from XMA2 files. Files without the stock record are checked, and layouts no stock sound has
(xma2encode blocks larger than 2 KB, the encoding the console froze on) are refused with `[sound.*]` codes. [Sounds](docs/IW5Xenon.md#sounds)

### Round-trip checks

The hand-written zone load and write code is held to a corpus round trip (every stock zone unlinked, linked again and
compared), byte-identical relinks between tool builds, a content gate on the rebuilt zones, and unit and system tests
in the repository. [What protects it](docs/IW5XenonZoneCode.md#what-protects-it)

## Documentation

| Document | Contents |
|---|---|
| [Documentation site](https://xecli.github.io/OpenAssetTools/) | The main documentation for the IW5 Xbox 360 support: guide, reference and asset types |
| [docs/IW5XenonGuide.md](docs/IW5XenonGuide.md) | Start here: the tools, dumping, linking, images, custom maps, fonts, sounds, limits |
| [docs/IW5Xenon.md](docs/IW5Xenon.md) | Full reference: linking rules, materials and images, font fields and checks, sound checks, MapPackager |
| [docs/SupportedAssetTypes.md](docs/SupportedAssetTypes.md#iw5-xenon-call-of-duty-modern-warfare-3-xbox-360) | Dump and load support for each asset type |
| [docs/IW5XenonZoneCode.md](docs/IW5XenonZoneCode.md) | Why the zone code is hand-written, how it is checked, and the plan for generated code |
| [docs/release-notes/iw5xenon-1.md](docs/release-notes/iw5xenon-1.md) | Release notes for xenon-v0.1.0-beta.1 |
| [openassettools.dev](https://openassettools.dev) | Upstream OAT documentation (all games) |
| [README.upstream.md](README.upstream.md) | The upstream OpenAssetTools README |

## Known limits

- Only the TU24 build of MW3 for the Xbox 360 is supported; other title updates, betas and platforms are not.
- Written fastfiles are unsigned; on the console, load them with CodXe IW5.
- **Use offline only:** maps and mods built with it are for private matches, split screen and System Link, not for
  Xbox Live.
- Shaders are used as dumped: technique sets can be rebuilt from their dumped files, but not compiled from HLSL.
- Maps cannot yet be ported from the PC games or other platforms: there is no world asset converter yet. Stock map
  zones can be dumped, edited and linked again.
- The game's material pool holds 4704 materials and the largest stock maps use nearly all of it, so a map or mod that
  adds many materials can fail to load. CodXe IW5 lists at most 16 custom maps.
- `ui_map`, `aitype`, `mptype`, `character` and `xmodelalias` are never loaded by the game from a fastfile, so zones
  containing them are refused.
- `ModMan` (the upstream GUI) is in the release zip but is experimental upstream and was not tested further for `IW5XENON`.
- The other games are as upstream; they were not tested further for this release.

More in [Limits](docs/IW5XenonGuide.md#limits).

## Reporting problems

Open an issue on [xecli/OpenAssetTools](https://github.com/xecli/OpenAssetTools/issues) (not upstream) for anything
about `IW5XENON`. Run the Linker or Unlinker again with `--log-file <file>` (and `-v` for detailed messages) and
attach that file; it starts with the tool version and the arguments. Name the release (`xenon-v0.1.0-beta.1`) and the
fastfile or zone you used.

## Building from source

Clone with Git (the submodules are needed), then:

- **Windows**: run `generate.bat` and build `build/OpenAssetTools.sln` with Visual Studio 2026.
  - Visual Studio 2022 or the Build Tools for Visual Studio 2022 (the "Desktop development with C++" workload, MSVC
    v143 and a Windows 10/11 SDK) also work: run `generate.bat` once (it fetches premake and the submodules), then
    `build\premake5.exe vs2022` and, in a developer command prompt,
    `msbuild /m /p:Configuration=Release /p:Platform=x64 build`. The release zip is built this way (Release, x64;
    upstream releases Win32). A Win32 build also works, map zones included: it links the gate zones to the same bytes
    as the x64 build.
  - ModMan: add `--modman` to the premake command and run `npm install` and `npm run build` (Node.js with npm 11.10
    or later) before building.
- **Linux**: run `generate.sh`, then `./scripts/make-release.sh` (g++ 13 or later with multilib).

The binaries are written to `build/bin/`. The full instructions are in
[README.upstream.md](README.upstream.md#building-oat).

## Support

The IW5 Xbox 360 support is free. If you would like to support its further development and testing on real consoles, you can do so on [Patreon](https://www.patreon.com/c/XeCLI). Bug reports help too: see [Reporting problems](#reporting-problems).

## Credits and upstream

This repository is a fork of [Laupetin/OpenAssetTools](https://github.com/Laupetin/OpenAssetTools), based on upstream
after v0.34.1. Upstream provides the tool suite itself (Linker, Unlinker, ImageConverter, ModMan), the asset formats
and support for the PC games; this fork adds the `IW5XENON` game, `MapPackager`, `XenonImageConverter` and fixes in the
shared code that also apply to the PC games. Upstream's README is kept as [README.upstream.md](README.upstream.md).

- OpenAssetTools by [Laupetin](https://github.com/Laupetin) and the OpenAssetTools contributors.
- IW5 Xbox 360 support in this fork by XeCLI.
- The Xbox 360 texture tiling follows the [Xenia](https://github.com/xenia-project/xenia) emulator (BSD licence).
- LZX decompression is based on cabextract, as modified in Wine (GPL-2.0-or-later).

## Licence

GNU General Public License v3.0, as upstream OpenAssetTools: see [LICENSE](LICENSE). Extracting the contents of game
files does not grant you any rights to them; all rights remain with their owners.
