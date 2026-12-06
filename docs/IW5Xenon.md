# IW5 Xenon (Call of Duty: Modern Warfare 3, Xbox 360)

> The main documentation for the IW5 Xbox 360 support is the
> [documentation site](https://xecli.github.io/OpenAssetTools/). This file stays in the repository for reference.

The Xbox 360 build (TU24) is registered as its own game (`IW5Xenon`) because its asset type table and structure
layouts differ from the PC build. Its fastfiles are big-endian and compressed with XMemCompress (LZX).

Every asset type the game loads from a fastfile can be read from fastfiles and written into new ones, so a zone can be
linked from assets loaded out of other IW5 Xbox 360 fastfiles (`-l`). `Unlinker` dumps the types marked in
[SupportedAssetTypes.md](SupportedAssetTypes.md); the loadable ones load back from their dumped files, and menu lists
link from (edited) `.menu` text. As for IW5, a file takes precedence over the asset of the same name in a loaded
fastfile. Written fastfiles are unsigned. The game never loads `uimap`, `aitype`, `mptype`, `character` or
`xmodelalias` from a fastfile, so zones containing them are rejected.

The zone load and write code of this game is written by hand, not generated; see [IW5XenonZoneCode.md](IW5XenonZoneCode.md).

## Linking

The zone definition `Unlinker` writes links again from the dumped files:

- a map zone (one with a clip map, com world or gfx world) is linked with its stock fastfile loaded, for example
  `Linker --base-folder dump/mp_dome --asset-search-path dump/mp_dome --source-search-path dump/mp_dome/zone_source
  -l mp_dome.ff mp_dome`. Its definition lists every asset; the files replace the assets they hold and the loaded
  fastfile provides the rest;
- any other zone is linked from the dumped files alone. Assets that cannot be created from files (streamed images and
  the types not marked as loadable) are listed as references to other zones (`<type>,,<name>`). Change a reference to
  a full entry and load the stock fastfile with `-l` to ship that asset in the zone instead.

Sounds and animations a weapon or vehicle names but the zone does not hold are listed in
`zone_source/assetlist/<zone>_external.csv`, which the definition ignores (`ignore,<zone>_external`).

Stock menus use expressions that compile only permissively, so link a zone with menu lists with `--menu-permissive
--menu-no-optimization`.

A zone whose language cannot be derived from its sounds or streamed images must declare it with the
`>language,<name>` zone property (for example `>language,english`). Dumped zone definitions declare it.

The Linker warns when a map zone (`mp_<name>`, `mp_<name>_load` ...) ships an asset every install shares that no
stock map zone ships: an arena file (the install's map list) or a font. The game takes such an asset in place of its
own while the map is loaded. Stock map zones do ship the `2d` technique set (every `_load` zone), menus and menu lists.

`--log-file <path>` (Linker and Unlinker) also writes the output to a file, headed by the tool version and its
arguments; warnings and errors keep their `WARN:`/`ERROR:` prefix and the stable codes of the checks below
(`[font.*]`, `[sound.*]`). Add `-v` for the detailed messages. That file is what to attach to a problem report.

## Materials, techniques and images

Materials load from the dumped JSON and refer to their technique set and images by name; a technique set every install
has (such as `2d`) can be referenced with `techniqueset,,2d` instead of being shipped. Technique sets compile from
`techsets/<name>.techset` and the `techniques/<name>.tech` files it names, as on IW5 PC; the world vertex format follows
from the name. Shaders are precompiled Xenon microcode: the programs are used as dumped, never compiled from HLSL, and
each `.tech` file lists its passes' shader arguments as stored rather than by HLSL parameter names. Images load from
`images/<name>.xbox360.img` or `images/<name>.dds`; a DDS file is laid out as the console stores it, with the record
fields a texture file does not carry at the values of most stock images.

## Models

`Unlinker` dumps every model twice: as stored (`xmodel/<name>.xbox360.xmodel` and `xmodelsurfs/`), which links again
exactly, and as an IW5 model JSON with one glTF file per LOD, which links again from edited geometry. A model whose
bones store no local translations but have bone bounds is dumped with the type `viewhands` (every stock first-person
arms model). A glTF skin whose joints are already in a storable order keeps it; other skins are reordered breadth first.

The Linker computes, as the stock Xbox 360 models store them:

- the **radius**: the largest distance of a LOD 0 vertex from the model origin;
- the **part classification**: a bone the table names gets its hit location, every other bone that of its parent
  (`partclassification_mp.csv` for `mp_...` models, else `partclassification.csv`; none for `viewhands`);
- the per-surface **surfaceInfo** (the game faults on a model without it) and **memUsage**;
- for skinned models: **even weight classes** (an odd class is filled up with an unused zero vertex, as in stock) and
  **bone bounds** relative to each bone.

Known differences from the stock models: rigid models have their bone bounds in model space; the bone pose goes
through glTF as float32, so it differs very slightly; tangents are computed, so packed tangents differ; and vertices
no triangle uses are not kept, so bounds can be smaller.

A LOD's `surfaces` names the XModelSurfs it uses. When the zone already holds an XModelSurfs of that name, the model
uses it instead of writing a copy.

### Shared surfaces (camo models)

The stock weapon camo models (`viewmodel_type95_iw5_snow`, `..._gold` ...) are the base model with other materials:
they point at the base model's XModelSurfs and bone arrays, so a zone stores the mesh once. A model JSON with
`surfacesFrom` is built the same way:

```json
{
    "_type": "xmodel",
    "_version": 2,
    "_game": "iw5",
    "surfacesFrom": "viewmodel_type95_iw5",
    "materials": {
        "mq/mtl_weapon_type95": "mq/mtl_weapon_type95_snow"
    }
}
```

- `surfacesFrom` names the base model. It must be built in the same zone (a full entry, or a dependency of one); a
  model of another zone (a reference) cannot be shared.
- `materials` changes the base model's materials, by name (base material to new material) or as the whole list (one
  per surface of all LODs). Names the base model does not use, or a list of the wrong length, are refused.
- Everything else comes from the base model. The JSON takes no other keys.

The surfaces and bone arrays stay the base model's, and the model dumps like the stock camo models. **Not tried on a
console yet**; the camo models that work on the console are copies of the base model's glTF files.

## Fonts

Fonts compile from a TrueType file with the IW5 font JSON (`file`, `fontSize`, `yOffset`, `generatedMaterialName`,
`generatedGlowMaterialName`), baking glyphs 0x20 to 0xFF into their own atlas. Optional fields keep the stock button
icons (`keepGlyphsFrom`), place and size the text like the stock font (`alignTo`, `fitWidthTo`, `glyphScale`,
`centerScaled`, `keptGlyphsOffsetY`, `matchAdvanceOf`, `fallbackFile`) and replace glyphs with PNG files
(`glyphImages`). A font that replaces a stock font needs the fastfile holding it loaded with `-l`.

Every field, the button glyph codepoints and the placement details are on the site's
[Font fields and checks](https://xecli.github.io/OpenAssetTools/reference/fonts/) page.

### Checks against the stock font

Every compiled font is compared with the stock font it replaces (the one named by `alignTo` or `keepGlyphsFrom`, else
the font of the same name in a loaded fastfile). The Linker prints one metrics line per font and a warning with a
stable code for each rule broken:

- `[font.emptyGlyph]`: a letter of 0x21-0x7E with ink in the stock font has none. Always an error.
- `[font.missingGlyph]`: the TrueType file (and its fallback) has no glyph for a letter of 0x21-0x7E.
- `[font.capBottom]`: the capitals end more than 1 px from where stock ends them.
- `[font.capTop]`: the capitals start more than max(1, 5% of `fontSize`) px from stock.
- `[font.lineBottom]`, `[font.lineTop]`: glyphs reach more than 1 px below or above the stock glyphs.
- `[font.advance]`: a digit's advance differs by more than 1 px.
- `[font.width]`: the capitals or the lower case together are more than 10% narrower or wider.
- `[font.space]`: the space advance differs by more than 1 px.

`"metricsCheck"` is `"warn"` (the default), `"error"` (refuse the font on any rule) or `"off"`.

## Images

Streamed images keep their pixels in the game's `imagefile<n>.pak` files. Pass the folders holding them (the game folder
and any DLC package folders) with `--search-path` to dump these images.

`XenonImageConverter` turns `.png` and `.dds` files (drop them on the exe) into the console form of an image: a
`<name>.xbox360.img` file holding the 112-byte GfxImage record followed by the tiled, byte-swapped texture memory. PNG
files become DXT1 (opaque) or DXT5 with a full mip chain; DDS files keep their format. The semantic, category, flags and
component swizzle, which a texture file does not carry, default to those of most stock images and can be set with
`--semantic`, `--category`, `--flags` and `--swizzle`. With `--png`, the `.dds` files after it (such as dumped images)
are written as `<name>.png` instead: the base level, each face of a cube map separately; one-channel formats become grey
images and two-channel normal maps get their rebuilt blue channel.

```
XenonImageConverter loadscreen_mp_example.png
XenonImageConverter --category 3 --semantic 2 tree_bark_col.dds
XenonImageConverter --png images/weapon_camo_classic.dds
```

The Windows command prompt does not expand `*`; for a whole folder use
`for %f in (images\*.dds) do XenonImageConverter --png "%f"`.

## Sounds

Sound alias lists load from `soundaliases/<name>.csv` as `Unlinker` dumps it (one row per alias and language
variant). Loaded sounds load from `sound/<name>.xma`, a RIFF XMA2 file. The game plays loaded sounds only as XMA, so
a file or record in another format is refused.

Encode new sounds with the Xbox 360 SDK's `xma2encode` in 2 KB blocks:

```
xma2encode in.wav /TargetFile out.xma /Quality 60 /BlockSize 2
```

The encoder's default 64 KB blocks can freeze the console. Files written by the Unlinker carry the stock record
(`iw5r` chunk) and are taken as they are. A file without the record (an encoder file, or a dump whose record chunk was
left out) is checked, and only what no stock loaded sound has is refused:

Errors: `[sound.blockSize]` (blocks neither 2 KB nor one block the data fills), `[sound.packetChain]` (a block
after the first starts mid-frame), `[sound.dataSize]` (data not whole 2048-byte packets or short of the block count),
`[sound.seek]` (seek table neither the encoder's nor the stock layout).

Warnings: `[sound.streams]` (more than one stream or two channels), `[sound.sampleRate]` (outside 7988 to 48617 Hz),
`[sound.size]` (data above 1054 KB, the largest stock loaded sound), `[sound.loopPoints]` (loop points, which are not
used).

A file without the record and without data links as an empty record, as a few stock loaded sounds are.

## MapPackager

`MapPackager` builds a custom map package from a map folder (drop it on the exe): the
map zone (`<zone>.ff`), its loading screen (`loadscreen_<zone>` or `loadscreen`, `.dds` or `.png`), optional preview
images (`preview_<zone>`, `preview_<zone>_lobby`, `preview_<zone>_vote`) and an optional `map.json`
(`{"name": "...", "description": "...", "modes": "dm war"}`; `--name`, `--description` and `--modes` override it).
The zone must be named `mp_<name>`, at most 31 characters from `a-z`, `0-9` and `_`. It writes, to `<folder>/package`
or `--output`:

- `<zone>.ff`, copied unchanged;
- `<zone>_load.ff`: the localized name and description, `loadscreen_<zone>` and the materials `$levelbriefing` and
  `preview_<zone>`;
- `<zone>_preview.ff`: the map list, lobby and map vote pictures, with the same localized name and description;
- `map.arena` with the map, its localize keys, the modes and the preview material (at most 47 characters of modes;
  without a request, the supported modes in menu order, as many as fit);
- `<zone>.modes`: the same modes, for a loader to check `map.arena` against.

A mode is listed when the map has the entities its TU24 mode script (`maps/mp/gametypes/<mode>.gsc`) cannot start
without: the spawn points it looks up by `classname` and the objective entities it looks up by `targetname` (for
example `bombzone` and `sd_bomb_pickup_trig` for `sd`). The modes are the 16 with a mode script:
`dm war sd dom koth sab ctf dd conf grnd tdef infect gun oic jugg tjugg`.

The name and the description are stored as localize entries in both the preview and the loading screen zone, and
`map.arena` names their keys, as the stock arena files do.

The interface materials use the `2d` technique set with the values every stock interface material carries
(`MapPackager.cpp` lists what each one means), and the zones contain no arena file. `MapPackager --modes-of <file>.ents`
prints the modes a dumped entity file supports.
