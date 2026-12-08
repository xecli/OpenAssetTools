# OpenAssetTools IW5 Xbox 360 v1.0.0 (tag `xenon-v1.0.0`)

Based on Laupetin's OpenAssetTools after v0.34.1. Tags of this fork are `xenon-v<version>` so that they never clash
with Laupetin's tags (this release: `xenon-v1.0.0`). The release zip holds 64-bit Windows binaries
(MSVC, Release, x64); see [IW5XenonGuide.md](../IW5XenonGuide.md) to get started.

## Added

- New game `IW5Xenon`: Call of Duty: Modern Warfare 3, Xbox 360 (TU24). See [IW5Xenon.md](../IW5Xenon.md).
- Every asset type the game loads from a fastfile can be loaded and linked; `Unlinker` dumps the types listed in
  [SupportedAssetTypes.md](../SupportedAssetTypes.md) and the loadable ones link back from their dumped files.
- XMA2 sounds, fonts built from TrueType files (with options), images and `.menu` text.
- Models built from glTF files: rigid models (weapons, props, multi-bone props with moving parts) and skinned models
  (viewhands, player bodies), with surface info, bone bounds and `memUsage` written as the game expects; camo models
  that share the surfaces of their base model (`surfacesFrom`; links on the PC, not tried on a console yet).
- Animations (`xanim`) from the IW5 PC compiled format or the dumped Xbox 360 file, with rotations packed for the
  console.
- Materials and technique sets built from files (technique sets from dumped shader binaries), effects (FX),
  skybox cube maps and localized strings.
- Run on a console: sounds, images, materials, effects, weapons, viewhands, player models,
  animations, props and menus. Details on the documentation site's
  [Status](https://xecli.github.io/OpenAssetTools/status/) page.
- Map zones can be unlinked and linked again with the stock fastfile loaded (checked on the PC; an edited stock map
  zone was not loaded on a console).
- Tools:
  - `Linker` and `Unlinker` support `IW5Xenon`.
  - `XenonImageConverter` converts images to and from the Xbox 360 texture format.
  - `MapPackager` builds map packages.
  - `ModMan` knows `IW5Xenon` (experimental in Laupetin's OpenAssetTools; it is in the release zip, built with
    `--modman`).

## Known limits

- Written fastfiles are unsigned; running them on a console needs a loader such as
  [CodXe IW5](https://github.com/xecli/codxe/blob/iw5/README.md).
- Zone load and write code is written by hand rather than generated; see [IW5XenonZoneCode.md](../IW5XenonZoneCode.md).
- `uimap`, `aitype`, `mptype`, `character` and `xmodelalias` are never loaded by the game from a fastfile; zones
  containing them are rejected.
