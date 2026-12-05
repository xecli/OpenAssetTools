# OpenAssetTools IW5 Xbox xenon-v1.0.0

Based on upstream OpenAssetTools after v0.34.1. Tags of this fork are `xenon-v<version>` so that they never clash
with upstream tags (this release: `xenon-v1.0.0`). The release zip holds 64-bit Windows binaries
(MSVC, Release, x64); see [IW5XenonGuide.md](../IW5XenonGuide.md) to get started.

## Added

- New game `IW5XENON`: Call of Duty: Modern Warfare 3, Xbox 360 (TU24). See [IW5Xenon.md](../IW5Xenon.md).
- Every asset type the game loads from a fastfile can be loaded and linked; `Unlinker` dumps the types listed in
  [SupportedAssetTypes.md](../SupportedAssetTypes.md) and the loadable ones link back from their dumped files.
- XMA2 sounds, fonts built from TrueType files (with options), images and `.menu` text.
- Models built from glTF files: rigid models (weapons, props, multi-bone props with moving parts) and skinned models
  (viewhands, player bodies), with surface info, bone bounds and `memUsage` written as the game expects; camo models
  that share the surfaces of their base model (`surfacesFrom`; links on the PC, not tested on a console).
- Animations (`xanim`) from the IW5 PC compiled format or the dumped Xbox 360 file, with rotations packed for the
  console.
- Materials and technique sets built from files (technique sets from dumped shader binaries), effects (FX),
  skybox cube maps and localized strings.
- Checked on a console with CodXe IW5 (2026-11-28 to 2026-12-04): sounds (weapon fire, footsteps, menu music and the
  announcer included), visions, localized strings, per-map and loading-screen images, a skybox, a new material and a
  new technique set, effects (one written from scratch included), new weapons from another game, a gun made in
  Blender, a new weapon with its own HUD and kill icon, viewhands (a reshaped mesh included), custom player models (in
  free-for-all and prone too), animations (first-person, sprint, death and ladder animations under their stock names,
  and a new animation name), map props and an animated prop, and menus (a replaced stock popup, the replaced HUD menu
  list and a new menu opened by a script). The Starter Pack's example mods show how; see the documentation site's
  Status page.
- Map zones can be unlinked and linked again with the stock fastfile loaded (checked on the PC; an edited stock map
  zone was not loaded on a console).
- Tools:
  - `Linker` and `Unlinker` support `IW5XENON`.
  - `XenonImageConverter` converts images to and from the Xbox 360 texture format.
  - `MapPackager` builds map packages.
  - `ModMan` knows `IW5XENON` (experimental upstream; it is in the release zip, built with `--modman`).

## Known limits

- Written fastfiles are unsigned; on the console, load them with CodXe IW5.
- Zone load and write code is written by hand rather than generated; see [IW5XenonZoneCode.md](../IW5XenonZoneCode.md).
- `ui_map`, `aitype`, `mptype`, `character` and `xmodelalias` are never loaded by the game from a fastfile; zones containing them are rejected.
