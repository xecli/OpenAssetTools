# IW5 Xbox 360 release 1

Based on upstream OpenAssetTools v0.34.0. Tag scheme for this fork: `v0.34.0-iw5xenon.N` (this release: `v0.34.0-iw5xenon.1`).
Release artifacts keep their names: `oat-windows.zip` and `oat-linux.tar.gz`.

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
  - `ModMan` supports `IW5XENON` (Windows MSVC builds only; not part of the MinGW or Linux packages).

## Known limits

- Written fastfiles are unsigned; only unsigned zones can be loaded.
- Zone load and write code is written by hand rather than generated; see [IW5XenonZoneCode.md](../IW5XenonZoneCode.md).
- `ui_map`, `aitype`, `mptype`, `character` and `xmodelalias` are never loaded by the game from a fastfile; zones containing them are rejected.
