# OAT IW5 Xbox v0.1.0 Beta 1

Based on upstream OpenAssetTools after v0.34.1. Tags of this fork are `xenon-v<version>` so that they never clash
with upstream tags (this release: `xenon-v0.1.0-beta.1`, a pre-release). The release zip holds Windows x64 binaries
(MinGW build); see [IW5XenonGuide.md](../IW5XenonGuide.md) to get started.

## Added

- New game `IW5XENON`: Call of Duty: Modern Warfare 3, Xbox 360 (TU24). See [IW5Xenon.md](../IW5Xenon.md).
- Every asset type the game loads from a fastfile can be loaded and linked; `Unlinker` dumps the types listed in
  [SupportedAssetTypes.md](../SupportedAssetTypes.md) and the loadable ones link back from their dumped files.
- XMA2 sounds, fonts built from TrueType files (with options), images and `.menu` text.
- Map zones can be unlinked and linked again with the stock fastfile loaded.
- Tools:
  - `Linker` and `Unlinker` support `IW5XENON`.
  - `XenonImageConverter` converts images to and from the Xbox 360 texture format.
  - `MapPackager` builds map packages.
  - `ModMan` knows `IW5XENON` when built from source (it needs an MSVC build with `--modman`; it is not in the release zip).

## Known limits

- Written fastfiles are unsigned; on the console, load them with CoD Xe.
- Zone load and write code is written by hand rather than generated; see [IW5XenonZoneCode.md](../IW5XenonZoneCode.md).
- `ui_map`, `aitype`, `mptype`, `character` and `xmodelalias` are never loaded by the game from a fastfile; zones containing them are rejected.
