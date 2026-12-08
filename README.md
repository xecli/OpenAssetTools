<p align="center"><img src="docs/images/header.png" width="888" alt="OpenAssetTools xenon-v1.0.0: open source modding tools for old Call of Duty games, with MW3 Xbox 360 support"></p>

<p align="center">
  <a href="https://github.com/xecli/OpenAssetTools/releases"><img src="docs/images/badge-release.svg" alt="Release xenon-v1.0.0"></a>
  <a href="#requirements"><img src="docs/images/badge-platform.svg" alt="Platform: Xbox 360, MW3 TU24"></a>
  <a href="LICENSE"><img src="docs/images/badge-licence.svg" alt="Licence: GPL-3.0"></a>
</p>

<p align="center">
  <a href="https://discord.gg/7fyndzCjkk"><img src="docs/images/button-discord.svg" width="250" height="40" alt="Join us on Discord"></a>
  <a href="https://www.patreon.com/c/XeCLI"><img src="docs/images/button-patreon.svg" width="250" height="40" alt="Support us on Patreon"></a>
  <a href="https://x.com/saveeditors"><img src="docs/images/button-x.svg" width="250" height="40" alt="Follow us on X: @saveeditors"></a>
</p>

# OpenAssetTools IW5 Xbox 360

**Release: OpenAssetTools IW5 Xbox 360 v1.0.0** (tag `xenon-v1.0.0`)

**Documentation: [xecli.github.io/OpenAssetTools](https://xecli.github.io/OpenAssetTools/)**: the guide, a page for
every asset type and the full reference for the IW5 Xbox 360 support.

This fork of [OpenAssetTools](https://github.com/Laupetin/OpenAssetTools) (OAT) adds support for the **Xbox 360 build of
Call of Duty: Modern Warfare 3, title update 24** (game `IW5Xenon`). It reads and writes MW3 Xbox 360 fastfiles for
every asset type the game loads, dumps them to editable files, builds custom map packages and converts images to and
from the console's texture format. OpenAssetTools itself is the work of Laupetin and the OpenAssetTools contributors;
the other games it supports work here as they do in Laupetin's OpenAssetTools.

<table>
  <tr>
    <td align="center" width="33%"><a href="docs/images/link.png"><img src="docs/images/link.png" width="280" alt="Linker output: a zone with two localized strings and a vision file built into mod.ff with 0 warnings and 0 errors, then listed with Unlinker"></a><br><sub>The Linker builds a <code>mod.ff</code>, and the Unlinker lists it</sub></td>
    <td align="center" width="33%"><a href="docs/images/dump-tree.png"><img src="docs/images/dump-tree.png" width="280" alt="Unlinker output and the folder tree of the dump: the string file, the vision file and the zone file"></a><br><sub>The Unlinker dumps it to editable files</sub></td>
    <td align="center" width="33%"><a href="docs/images/custom-maps-list.jpg"><img src="docs/images/custom-maps-list.jpg" width="280" alt="The console map list with the CUSTOM MAPS row that lists maps packaged with MapPackager"></a><br><sub>Maps packaged with <code>MapPackager</code> in the console's <b>CUSTOM MAPS</b> row</sub></td>
  </tr>
</table>

## OpenAssetTools and this fork

It keeps the tools of Laupetin's OpenAssetTools (Linker, Unlinker, ImageConverter, ModMan) and its PC games: IW3
(Modern Warfare), IW4 (Modern Warfare 2), IW5 (Modern Warfare 3), QOS (Quantum of Solace), T4 (World at War), T5
(Black Ops) and T6 (Black Ops II). It adds:

- the Xbox 360 build of MW3 TU24 (`IW5Xenon`): big-endian, LZX-compressed fastfiles, streamed images from
  `imagefile<n>.pak`, tiled textures converted to and from DDS and PNG;
- `MapPackager`, for custom map packages (loading screen, preview zones, `map.arena`, modes), and
  `XenonImageConverter`;
- fonts from TrueType files checked against the stock font each one replaces;
- a page for each asset type at [xecli.github.io/OpenAssetTools](https://xecli.github.io/OpenAssetTools/) (Laupetin's
  OpenAssetTools documentation: [openassettools.dev](https://openassettools.dev)).

Fixes in the shared code also change the PC games:

- the Linker builds a zone definition that has no assets, builds the targets a definition names, reports an invalid
  language or build time instead of crashing, stops cleanly on a zone without a game and removes a half-written
  fastfile;
- CSV files with quoted fields are read correctly;
- a texture with only part of its mip levels is decompressed and converted without reading past its data;
- menus: adjacent strings in `enableDvar`, `showDvar` and the related blocks are joined again, and the IW5-only
  keywords are parsed only for IW5;
- IW5: menu list conversion, and the loading and dumping of weapons, attachments, physics presets, scripts and
  leaderboards; speeds in miles per hour are dumped so that they link back to the same value.

## How the Xbox 360 support is built

Every other game in OpenAssetTools reads and writes its fastfiles with code that a generator (ZoneCodeGenerator)
writes from a description of the game's data structures. The MW3 Xbox 360 support cannot use it yet, so its fastfile
reading and writing code is written by hand, one file per asset type:

- the Xbox 360 fastfile stores every value big-endian, in the console build's own record layouts, which have other
  sizes and offsets than the PC structures the generator works from;
- a pointer in a record is either a block offset or a marker for data that follows, and data the game's own linker
  shares between assets (strings, sound names, model surfaces, clip map planes) has to be shared the same way for a
  stock fastfile to come out byte for byte the same;
- some asset types store their counts and sub-records in the order the game's loader reads them, not in the order of
  the structure.

The files use the same names and folders as the generated code of the other games, so an asset type can move to
generated code once the generator supports console layouts. Every stock fastfile is dumped and built again before a
release to check this code. The details: [docs/IW5XenonZoneCode.md](docs/IW5XenonZoneCode.md).

## Requirements

- **Computer:** 64-bit Windows 10 or 11 with the Microsoft Visual C++ 2015-2022 Redistributable (x64); Linux when built
  from source.
- **Game files:** your own copy of Modern Warfare 3 for the Xbox 360 with **title update 24**. OAT ships no game
  content.
- **To run the results:** an Xbox 360 that runs unsigned code (RGH, JTAG or a development kit) and a loader such as
  [CodXe IW5](https://github.com/xecli/codxe/tree/iw5); see
  [Testing on the console](https://xecli.github.io/OpenAssetTools/guide/console/).
- **For new sounds:** the Xbox 360 SDK's `xma2encode` ([Sounds](docs/IW5XenonGuide.md#sounds)).

## Download and install

1. Download `oat-xenon-v1.0.0.zip` from the [Releases page](https://github.com/xecli/OpenAssetTools/releases).
2. Extract it to any folder (not inside the game folder). The tools need no installation.
3. Open a command prompt there and run a tool with `--help`, or drop map folders and images on `MapPackager.exe` and
   `XenonImageConverter.exe`.
4. Follow the [tutorial](https://xecli.github.io/OpenAssetTools/guide/first-mod/): dump stock zones, change two assets,
   build a `mod.ff` and check it (about 15 minutes). Then find your asset type under
   [Game Assets](https://xecli.github.io/OpenAssetTools/game-assets/).

In short: dump a stock map, rebuild it, and package a map folder (here one named `mp_example`):

```
Unlinker --search-path "<game folder>" -o dump/mp_dome mp_dome.ff
Linker --base-folder dump/mp_dome --asset-search-path dump/mp_dome --source-search-path dump/mp_dome/zone_source -l mp_dome.ff mp_dome
MapPackager mp_example
```

## Features

- **Every asset type** the game loads from a fastfile reads and writes ([IW5 Xenon](docs/IW5Xenon.md)); the dump format
  of each is in [SupportedAssetTypes.md](docs/SupportedAssetTypes.md#iw5-xenon-call-of-duty-modern-warfare-3-xbox-360).
- **`Unlinker`** lists or dumps a fastfile to editable files plus a zone definition that links it again
  ([Unlinking](docs/IW5XenonGuide.md#unlinking-dumping-a-fastfile)).
- **`Linker`** builds fastfiles from files and from loaded stock fastfiles (`-l`); a file replaces the stock asset of
  the same name ([Linking](docs/IW5XenonGuide.md#linking-building-a-fastfile),
  [Building on a stock fastfile](docs/IW5XenonGuide.md#building-on-a-stock-fastfile)).
- **Override zones** (`mod.ff`): scripts, rawfiles, string tables, localized strings, menus (from `.menu` text),
  materials, fonts, sounds, models, animations, weapons, effects.
- **`MapPackager`** turns a map folder into a custom map package
  ([Custom maps](docs/IW5XenonGuide.md#custom-maps-mappackager), [reference](docs/IW5Xenon.md#mappackager)).
- **`XenonImageConverter`** turns `.png` and `.dds` files into console images, and dumped `.dds` into `.png`
  ([Images](docs/IW5XenonGuide.md#images)).
- **Fonts** compile from TrueType files, keep the stock button icons and are checked against the stock font with
  `[font.*]` codes ([Fonts](docs/IW5XenonGuide.md#fonts), [reference](docs/IW5Xenon.md#fonts)).
- **Sounds** link from XMA2 files; layouts that can freeze the console are refused with `[sound.*]` codes
  ([Sounds](docs/IW5Xenon.md#sounds)).
- **Safety checks:** zones with assets the game never loads from a fastfile are refused, and map zones that ship an
  arena file or font get a warning. `--log-file <file>` writes the output for problem reports.

### Round-trip checks

Every stock fastfile is dumped, rebuilt and compared before a release. Details:
[docs/IW5XenonZoneCode.md](docs/IW5XenonZoneCode.md#what-protects-it).

## Documentation

- [Documentation site](https://xecli.github.io/OpenAssetTools/): the main documentation, with the guide and reference.
- [docs/IW5XenonGuide.md](docs/IW5XenonGuide.md): a shorter offline copy of the guide.
- [docs/IW5Xenon.md](docs/IW5Xenon.md): reference for linking, materials, models, fonts, sounds and MapPackager.
- [docs/SupportedAssetTypes.md](docs/SupportedAssetTypes.md#iw5-xenon-call-of-duty-modern-warfare-3-xbox-360): each
  asset type and its dump format.
- [docs/IW5XenonZoneCode.md](docs/IW5XenonZoneCode.md): why the zone code is hand-written and how it is checked.
- [docs/release-notes/iw5xenon-1.md](docs/release-notes/iw5xenon-1.md): release notes.
- [openassettools.dev](https://openassettools.dev) and [Laupetin's README](README.upstream.md): OpenAssetTools by
  Laupetin.

## Known limits

- Only MW3 TU24 for the Xbox 360. Written fastfiles are unsigned; the stock game refuses them
  ([Testing on the console](https://xecli.github.io/OpenAssetTools/guide/console/)).
- Shaders are used as dumped; there is no HLSL compiler.
- No map ports from other games yet (no world asset converter). Edited stock map zones are not tried on a console yet.
- The material pool holds 4704 materials and the largest stock maps use nearly all of it, so a map or mod that adds
  many materials can fail to load.
- New sounds need the Xbox 360 SDK's `xma2encode` (2 KB blocks), which is not a public download.
- Models built from glTF carry no collision; new attachment tags are not supported.
- `ModMan` and the other games are as in Laupetin's OpenAssetTools and were not checked further for this release.

What is proven and what is not: the [Status](https://xecli.github.io/OpenAssetTools/status/) page. More in
[Limits](docs/IW5XenonGuide.md#limits).

## Get help

- **Discord:** ask in `#help` on the XeCLI Discord: https://discord.gg/7fyndzCjkk
- **GitHub Issues:** report a bug on [xecli/OpenAssetTools](https://github.com/xecli/OpenAssetTools/issues), not on
  Laupetin's OpenAssetTools, for anything about `IW5Xenon`. See [CONTRIBUTING.md](CONTRIBUTING.md).
- **Docs:** the [Get help](https://xecli.github.io/OpenAssetTools/guide/get-help/) page says what to check first.

Attach to a report:

1. the release, `xenon-v1.0.0`, and the fastfile or zone you used;
2. the tool output: run the Linker or Unlinker again with `--log-file <file>` (and `-v` for detailed messages). The
   file starts with the tool version and the arguments;
3. the zone file you linked.

## Building from source

Clone with Git (the submodules are needed), then:

- **Windows**: Visual Studio 2022 or newer (or its Build Tools) with the C++ desktop workload. Run `generate.bat`
  (it fetches Premake and the submodules and writes a Visual Studio 2026 solution; for 2022 run
  `build\premake5.exe vs2022`), then build `build/OpenAssetTools.sln`, or in a Developer Command Prompt:
  `msbuild build\OpenAssetTools.sln -p:Configuration=Release -p:Platform=x64 -m`. The release zip is a Release x64
  build.
  - ModMan: add `--modman` to the premake command and run `npm install` and `npm run build` (Node.js with npm 11.10
    or later) before building.
- **Linux**: run `generate.sh`, then `./scripts/make-release.sh` (g++ 13 or later with multilib).

The binaries are written to `build/bin/<Configuration>_<platform>/`. The full instructions are on the site's
[Building from source](https://xecli.github.io/OpenAssetTools/development/building/) page and in
[Laupetin's README](README.upstream.md#building-oat).

## Related projects

[CodXe IW5](https://github.com/xecli/codxe/tree/iw5) loads the fastfiles these tools build on the console.
It is a separate project with its own documentation.

## Support

If you'd like to support development, you can do so on Patreon: https://www.patreon.com/c/XeCLI.

## Credits

This repository is a fork of [Laupetin/OpenAssetTools](https://github.com/Laupetin/OpenAssetTools), based on its state
after v0.34.1. Laupetin's OpenAssetTools provides the tool suite itself (Linker, Unlinker, ImageConverter, ModMan), the
asset formats and support for the PC games; this fork adds the `IW5Xenon` game, `MapPackager`, `XenonImageConverter` and
fixes in the shared code that also apply to the PC games. Laupetin's README is kept as
[README.upstream.md](README.upstream.md).

- OpenAssetTools by [Laupetin](https://github.com/Laupetin) and the OpenAssetTools contributors.
- IW5 Xbox 360 support in this fork by XeCLI.
- The Xbox 360 texture tiling follows the [Xenia](https://github.com/xenia-project/xenia) emulator (BSD licence).
- LZX decompression is based on cabextract, as modified in Wine (GPL-2.0-or-later).

## Licence

GNU General Public License v3.0, as OpenAssetTools: see [LICENSE](LICENSE). Extracting the contents of game
files does not grant you any rights to them; all rights remain with their owners.
