# IW5 Xbox 360 guide (Modern Warfare 3, TU24)

> The main documentation for the IW5 Xbox 360 support is the
> [documentation site](https://xecli.github.io/OpenAssetTools/). This file stays in the repository for reference.

This guide shows how to use the OpenAssetTools tools with the Xbox 360 build of Modern Warfare 3 (title update 24),
which OAT calls `IW5Xenon`. The full reference, with every file format and option, is [IW5Xenon.md](IW5Xenon.md); the
asset types each tool handles are listed in [SupportedAssetTypes.md](SupportedAssetTypes.md).

You need your own copy of the game's files. OAT does not come with any game content, and dumping game files does not
give you any rights to them.

## The tools

- `Unlinker` lists or dumps the assets of a fastfile (`.ff`) to files.
- `Linker` builds a fastfile from a zone definition (`.zone`), files and other loaded fastfiles.
- `MapPackager` builds a custom map package from a map folder.
- `XenonImageConverter` turns `.png` and `.dds` files into console images, and dumped `.dds` images into `.png`.
- `ImageConverter` is the image converter from Laupetin's OpenAssetTools (IWI and DDS of the PC games).

All tools are command line programs. Run any of them with `--help` to see its options, and `--version` to see its
version. `MapPackager` and `XenonImageConverter` also accept files and folders dropped on the exe.

When something goes wrong, run the Linker or Unlinker again with `--log-file <file>` (and `-v` for detailed messages)
and attach that file to the problem report. It starts with the tool version and the arguments.

## Unlinking (dumping) a fastfile

List what a fastfile holds:

```
Unlinker --list mp_dome.ff
```

Dump it to files:

```
Unlinker --search-path "<game folder>" -o dump/mp_dome mp_dome.ff
```

- Streamed images keep their pixels in the game's `imagefile<n>.pak` files. The folder of the fastfile is searched
  for them; `--search-path` adds other folders (the game folder and any DLC package folders, separated by `;`).
  Streamed images whose `.pak` file is not found are not dumped.
- `-o` sets the output folder. Without it, the dump goes to `zone_dump/iw5xenon/<zone>` in the folder you run the
  tool from.
- The dump holds the asset files and a zone definition in `zone_source/` that links the zone again.
- Images are written as `.dds`. Use `XenonImageConverter --png` to look at them as `.png`.

## Linking (building) a fastfile

A zone definition is a text file, `zone_source/<name>.zone`. Its first lines name the game and the language, and the
rest lists the assets, one per line, as `<type>,<name>`:

```
>game,IW5Xenon
>language,english

rawfile,vision/mp_dome.vision
material,my_material
```

Build it from the folder that holds `zone_source/` and the asset files:

```
Linker --base-folder my_mod --asset-search-path my_mod --source-search-path my_mod/zone_source my_zone
```

The fastfile is written to `zone_out/<zone>/` in the base folder (`--output-folder` changes it).

### Building on a stock fastfile

Load a stock fastfile with `-l` to use its assets: an asset found as a file replaces the stock asset of the same name,
and the loaded fastfile provides everything there is no file for. This is how a dumped map zone is linked again:

```
Linker --base-folder dump/mp_dome --asset-search-path dump/mp_dome --source-search-path dump/mp_dome/zone_source -l mp_dome.ff mp_dome
```

- An asset that another zone already holds can be listed as a reference, `<type>,,<name>` (for example
  `techniqueset,,2d`), so it is not shipped twice.
- Zones with menus: add `--menu-permissive --menu-no-optimization`; the stock menus need both.
- A map zone that ships an arena file or a font gets a warning: the game takes such an asset in place of its own while
  the map is loaded.

Written fastfiles are unsigned, so the stock game refuses them. Running them on a console needs a loader such as
[CodXe IW5](https://github.com/xecli/codxe/blob/iw5/README.md); see
[Testing on the console](https://xecli.github.io/OpenAssetTools/guide/console/).

## Images

`XenonImageConverter` writes `<name>.xbox360.img` next to each file it is given. The Linker loads images from
`images/<name>.xbox360.img` or `images/<name>.dds`.

```
XenonImageConverter loadscreen_mp_example.png
XenonImageConverter --category 3 --semantic 2 tree_bark_col.dds
XenonImageConverter --png images/weapon_camo_classic.dds
```

- PNG files become DXT1 (opaque) or DXT5 (with alpha), with a full mip chain.
- DDS files keep their format.
- `--semantic`, `--category`, `--flags` and `--swizzle` set the record fields a texture file does not carry; the
  defaults are those of most stock images.
- With `--png`, the `.dds` files are written as `.png` instead (the base level; each face of a cube map separately).
  The Windows command prompt does not expand `*`; for a whole folder use
  `for %f in (images\*.dds) do XenonImageConverter --png "%f"`.

## Custom maps (MapPackager)

`MapPackager` turns a map folder into the files of a custom map package. Drop the folder on
`MapPackager.exe`, or run:

```
MapPackager mp_example
```

The folder is named after the map zone and holds:

- `mp_example.ff`: the map zone, named `mp_<name>`, at most 31 characters from `a-z`, `0-9` and `_`.
- `loadscreen_mp_example.png` (or `.dds`, or `loadscreen.png`): the loading screen. Required.
- `preview_mp_example.png`: optional; the picture in the map list, defaulting to the loading screen.
- `preview_mp_example_lobby.png`, `preview_mp_example_vote.png`: optional lobby and map vote pictures.
- `map.json`: optional, `{"name": "Example", "description": "A small map", "modes": "dm war"}`.

It writes `mp_example/package/` (or `--output <folder>`) with:

- `mp_example.ff`, copied unchanged;
- `mp_example_load.ff`, the loading screen with the map's name and description;
- `mp_example_preview.ff`, the map list, lobby and vote pictures;
- `map.arena`, the map's entry in the map list;
- `mp_example.modes`, the modes the map supports.

The `package` folder is what a loader on the console needs to offer the map.

- `--name`, `--description` and `--modes` override `map.json` (one map folder at a time).
- A mode is listed only when the map has the spawn points and objective entities its mode script needs. Without
  `modes`, every supported mode is listed, as many as fit 47 characters. `MapPackager --modes-of <file>.ents` prints
  the modes of a dumped entity file.
- An existing output folder is never overwritten: delete it or choose another one.

## Fonts

Fonts compile from a TrueType file and the font JSON:

`fonts/smallFont.json` (the font asset `fonts/smallFont`, replacing the stock one):

```json
{
  "_type": "font",
  "_game": "iw5",
  "_version": 1,
  "file": "fonts/myfont.ttf",
  "fontSize": 27,
  "generatedMaterialName": "fonts/my_smallFont",
  "keepGlyphsFrom": "fonts/smallFont",
  "alignTo": "fonts/smallFont"
}
```

- `fontSize` is the pixel height of a line; keep the stock font's (27 for `fonts/smallFont`, the `pixelHeight` of its
  dump), since the menus are laid out for it.
- `generatedMaterialName` names the new material that holds the baked glyphs (its glow material defaults to
  `<name>_glow`).
- `keepGlyphsFrom` keeps the controller button icons of a stock font. Load the fastfile that holds the stock font with
  `-l` (for example `code_post_gfx_mp.ff`).
- `alignTo` places the text where the stock font places it, so menus and the HUD line up.
- `fitWidthTo`, `glyphScale`, `matchAdvanceOf` and `fallbackFile` adjust the width and size of the text.
- `glyphImages` replaces glyphs (such as button icons) with PNG files.
- The Linker compares each compiled font with the stock font and prints a warning with a `[font.*]` code for each
  difference that can break a menu layout. `"metricsCheck": "error"` refuses such a font instead.

The fields are described in [IW5Xenon.md](IW5Xenon.md#fonts).

## Sounds

Loaded sounds are XMA2 files (`sound/<name>.xma`). Encode them with the Xbox 360 SDK's `xma2encode` in 2 KB blocks
(`/BlockSize 2`); the Linker refuses larger blocks, because the encoder's default 64 KB blocks can freeze the
console. Dumped sounds link with or without their record chunk. See [IW5Xenon.md](IW5Xenon.md#sounds).

## Camo models

A weapon camo is a model of its own per camo (`gunModel2` ... `gunModel16` of the weapon file) that differs from the
base model only in its materials. Build each camo model from a copy of the base model's glb files with the camo
materials named in them. The documentation site's
[Weapons and attachments](https://xecli.github.io/OpenAssetTools/game-assets/weapons/#camos) page has the steps.

Camo models that share the base model's surfaces (a model JSON with `surfacesFrom`, see
[IW5Xenon.md](IW5Xenon.md#shared-surfaces-camo-models)) link on the PC but are not tried on a console yet.

## Limits

- Written fastfiles are unsigned; the stock game refuses them.
- The game never loads `uimap`, `aitype`, `mptype`, `character` or `xmodelalias` from a fastfile, so zones that contain
  them are refused.
- Shaders are used as dumped: technique sets can be rebuilt from their dumped files, but not compiled from HLSL.
- World assets (clip map, com world, gfx world and the others of a map) can be dumped and linked again from a stock map,
  but there is no converter from the PC games or other platforms yet, so a map cannot be ported from them. A stock map
  zone dumped, edited, linked again and loaded in place of the stock map is not tried on a console yet.
- A menu list under a new name is not tried on a console yet; add new menus to a stock menu list instead.
- The game's material pool holds 4704 materials. The largest stock maps use nearly all of it, so a map or mod that adds
  many materials can fail to load with the engine's error.
- Models built from glTF files carry no model collision: the `collLod` number is stored, but no collision surfaces
  are written. Placed props need collision from elsewhere, for example from the map or a script.
- Only the TU24 build is supported. Fastfiles of other title updates, betas or other platforms are not.
