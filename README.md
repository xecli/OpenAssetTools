<p align="center"><img src="docs/images/header.jpg" width="888" alt="OpenAssetTools IW5 Xbox 360: fastfile tools for Modern Warfare 3 on Xbox 360"></p>

<p align="center">
  <a href="https://github.com/xecli/OpenAssetTools/releases"><img src="https://img.shields.io/badge/release-xenon--v1.0.0-blue" alt="Release xenon-v1.0.0"></a>
  <a href="#requirements"><img src="https://img.shields.io/badge/platform-Xbox%20360%20%7C%20MW3%20TU24-107C10" alt="Platform: Xbox 360, MW3 TU24"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPL--3.0-blue" alt="Licence: GPL-3.0"></a>
</p>

<p align="center">
  <a href="https://discord.gg/7fyndzCjkk"><img src="docs/images/button-discord.svg" width="250" height="40" alt="Join us on Discord"></a>
  <a href="https://www.patreon.com/c/XeCLI"><img src="docs/images/button-patreon.svg" width="250" height="40" alt="Support us on Patreon"></a>
  <a href="https://x.com/saveeditors"><img src="docs/images/button-x.svg" width="250" height="40" alt="Follow us on X: @saveeditors"></a>
</p>

# OpenAssetTools IW5 Xbox 360

**Release: OAT IW5 Xbox v1.0.0** (tag `xenon-v1.0.0`)

**Documentation: [xecli.github.io/OpenAssetTools](https://xecli.github.io/OpenAssetTools/)**, the guide and full
reference for the IW5 Xbox 360 support.

This fork of [OpenAssetTools](https://github.com/Laupetin/OpenAssetTools) (OAT) adds support for the **Xbox 360 build
of Call of Duty: Modern Warfare 3, title update 24** (game `IW5Xenon`). It reads and writes MW3 Xbox 360 fastfiles for
every asset type the game loads, dumps them to editable files, builds custom map packages and converts images to and
from the console's texture format. It is for modders who make maps and mods for MW3 on the Xbox 360, played with
[CodXe IW5](https://github.com/xecli/codxe). The other games OAT supports work as they do upstream.

<table>
  <tr>
    <td align="center" width="33%"><a href="docs/images/link.png"><img src="docs/images/link.png" width="280" alt="Linker output: the Starter Pack's cx_examples zone built into mod.ff with 0 warnings and 0 errors"></a><br><sub>The Linker builds a <code>mod.ff</code></sub></td>
    <td align="center" width="33%"><a href="docs/images/dump-tree.png"><img src="docs/images/dump-tree.png" width="280" alt="Unlinker output and the folder tree of the dump: localized strings, effect JSON, sound, alias CSV, vision file and zone file"></a><br><sub>The Unlinker dumps it to editable files</sub></td>
    <td align="center" width="33%"><a href="docs/images/test-room-loading.jpg"><img src="docs/images/test-room-loading.jpg" width="280" alt="Loading screen of Test Room 2 on the console"></a><br><sub>Test Room 2 on the console, packaged with <code>MapPackager</code></sub></td>
  </tr>
</table>

## Upstream OpenAssetTools and this fork

It keeps upstream's tools (Linker, Unlinker, ImageConverter, ModMan) and PC games (IW3, IW4, IW5, QOS, T4, T5, T6),
and adds:

- the Xbox 360 build of MW3 TU24 (`IW5Xenon`): big-endian, LZX-compressed fastfiles, streamed images from
  `imagefile<n>.pak`, tiled textures converted to and from DDS and PNG;
- `MapPackager`, for CodXe IW5 usermaps packages (loading screen, preview zones, `map.arena`, modes), and
  `XenonImageConverter`;
- fonts from TrueType files checked against the stock font each one replaces;
- guides for each asset type at [xecli.github.io/OpenAssetTools](https://xecli.github.io/OpenAssetTools/) (upstream:
  [openassettools.dev](https://openassettools.dev)).

Fixes in the shared code also apply to the PC games.

## Requirements

- **Computer:** 64-bit Windows 10 or 11 with the Microsoft Visual C++ 2015-2022 Redistributable (x64); Linux when built
  from source.
- **Game files:** your own copy of Modern Warfare 3 for the Xbox 360 with **title update 24**. OAT ships no game
  content.
- **To play the results:** [CodXe IW5](https://github.com/xecli/codxe) on an Xbox 360 that runs unsigned code (RGH,
  JTAG or a development kit). Xenia Canary was not tried for this release.
- **For new sounds:** the Xbox 360 SDK's `xma2encode` ([Sounds](docs/IW5XenonGuide.md#sounds)).

## Download and install

1. Download `oat-xenon-v1.0.0.zip` from the [Releases page](https://github.com/xecli/OpenAssetTools/releases).
2. Extract it to any folder (not inside the game folder). The tools need no installation.
3. Open a command prompt there and run a tool with `--help`, or drop map folders and images on `MapPackager.exe` and
   `XenonImageConverter.exe`.
4. Make [your first mod](https://xecli.github.io/OpenAssetTools/guide/first-mod/) (about 15 minutes), then read the [documentation site](https://xecli.github.io/OpenAssetTools/).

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
- **`mod.ff` zones** for CodXe IW5: scripts, rawfiles, string tables, menus (from `.menu` text), materials, fonts,
  sounds, models, animations, effects.
- **`MapPackager`** turns a map folder into a CodXe IW5 usermaps package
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
- [openassettools.dev](https://openassettools.dev) and [README.upstream.md](README.upstream.md): upstream OAT.

## Known limits

- Only MW3 TU24 for the Xbox 360; written fastfiles are unsigned and load with CodXe IW5.
- **For Private Match, System Link and Split Screen.** Never public matches. Read the
  [Xbox Live note](https://github.com/xecli/codxe#xbox-live) in the CodXe IW5 README before you sign in.
- Shaders are used as dumped; there is no HLSL compiler.
- No map ports from other games yet (no world asset converter). Edited stock map zones are not tried on a console yet.
- The material pool holds 4704 materials and the largest stock maps use nearly all of it, so a map or mod that adds
  many materials can fail to load; CodXe IW5 refuses such a start in the lobby. At most 16 custom maps are listed.
- New sounds need the Xbox 360 SDK's `xma2encode` (2 KB blocks), which is not a public download.
- Models built from glTF carry no collision; new attachment tags are not supported.
- `ModMan` and the other games are as upstream and were not checked further for this release.

What is proven and what is not: the [Status](https://xecli.github.io/OpenAssetTools/status/) page. More in
[Limits](docs/IW5XenonGuide.md#limits).

## Get help

- **Discord:** ask in `#help` on the XeCLI Discord: https://discord.gg/7fyndzCjkk
- **GitHub Issues:** report a bug on [xecli/OpenAssetTools](https://github.com/xecli/OpenAssetTools/issues), not upstream, for anything about `IW5Xenon`. See [CONTRIBUTING.md](CONTRIBUTING.md).
- **Docs:** the [Get help](https://xecli.github.io/OpenAssetTools/guide/get-help/) page says what to check first.

Attach to a report:

1. the release, `xenon-v1.0.0`, and the fastfile or zone you used;
2. the tool output: run the Linker or Unlinker again with `--log-file <file>` (and `-v` for detailed messages). The file starts with the tool version and the arguments;
3. for a problem on the console: `codxe.log` from `_codxe\games\iw5\`, `codxe.prev.log` after a crash or freeze, your `codxe.json` and the CodXe IW5 build string from the first line of `codxe.log`.

## Building from source

Clone with Git (the submodules are needed), then:

- **Windows**: Visual Studio 2022 or newer (or its Build Tools) with the C++ desktop workload. Run `generate.bat`
  (it fetches Premake and the submodules and writes a Visual Studio 2026 solution; for 2022 run
  `build\premake5.exe vs2022`), then build `build/OpenAssetTools.sln`, or in a Developer Command Prompt:
  `msbuild build\OpenAssetTools.sln -p:Configuration=Release -p:Platform=x64 -m`. The release zip is a Release x64 build.
  - ModMan: add `--modman` to the premake command and run `npm install` and `npm run build` (Node.js with npm 11.10
    or later) before building.
- **Linux**: run `generate.sh`, then `./scripts/make-release.sh` (g++ 13 or later with multilib).

The binaries are written to `build/bin/<Configuration>_<platform>/`. The full instructions are on the site's
[Building from source](https://xecli.github.io/OpenAssetTools/development/building/) page and in
[README.upstream.md](README.upstream.md#building-oat).

## MW3 Xbox 360 projects

- [CodXe IW5](https://github.com/xecli/codxe): loads custom maps and mods in MW3 multiplayer on the Xbox 360; a fork of
  CoD Xe by Michael Oliver.
- [OpenAssetTools IW5 Xbox 360](https://github.com/xecli/OpenAssetTools): this repository.
- [Starter Pack](https://github.com/xecli/codxe/releases): menu theme, fonts, Global Thermonuclear War, two test rooms
  and 20 example mods with source; a zip on the CodXe IW5 release.
- [Bot Warfare 2.4.1-XenonSE](https://github.com/xecli/iw5-bot-warfare-xenon): bots with a host menu made for a TV and
  a controller.
- [IW5 Xbox Script Collection](https://github.com/xecli/IW5-Xbox-Script-Collection): 34 Plutonium IW5 scripts by Resxt,
  ported to the Xbox 360.

Modding guide for all of them: [xecli.github.io/OpenAssetTools](https://xecli.github.io/OpenAssetTools/).

## Support

If you'd like to support development, you can do so on Patreon: https://www.patreon.com/c/XeCLI.

## Credits and upstream

This repository is a fork of [Laupetin/OpenAssetTools](https://github.com/Laupetin/OpenAssetTools), based on upstream
after v0.34.1. Upstream provides the tool suite itself (Linker, Unlinker, ImageConverter, ModMan), the asset formats
and support for the PC games; this fork adds the `IW5Xenon` game, `MapPackager`, `XenonImageConverter` and fixes in the
shared code that also apply to the PC games. Upstream's README is kept as [README.upstream.md](README.upstream.md).

- OpenAssetTools by [Laupetin](https://github.com/Laupetin) and the OpenAssetTools contributors.
- IW5 Xbox 360 support in this fork by XeCLI.
- The Xbox 360 texture tiling follows the [Xenia](https://github.com/xenia-project/xenia) emulator (BSD licence).
- LZX decompression is based on cabextract, as modified in Wine (GPL-2.0-or-later).

## Licence

GNU General Public License v3.0, as upstream OpenAssetTools: see [LICENSE](LICENSE). Extracting the contents of game
files does not grant you any rights to them; all rights remain with their owners.
