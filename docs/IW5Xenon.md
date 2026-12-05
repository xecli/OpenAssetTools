# IW5 Xenon (Call of Duty: Modern Warfare 3, Xbox 360)

> The main documentation for the IW5 Xbox 360 support is the
> [documentation site](https://xecli.github.io/OpenAssetTools/). This file stays in the repository for reference.

The Xbox 360 build (TU24) is registered as its own game (`IW5Xenon`) because its asset type table and structure
layouts differ from the PC build. Its fastfiles are big-endian and compressed with XMemCompress (LZX).

Every asset type the game loads from a fastfile can be read from fastfiles and written into new ones, so a zone can be
linked from assets loaded out of other IW5 Xbox 360 fastfiles (`-l`). `Unlinker` dumps the types marked below.
The types marked as loadable in the table in [SupportedAssetTypes.md](SupportedAssetTypes.md) also load back from their
dumped files, and menu lists link from (edited) `.menu` text. As for IW5, an asset found as a file
takes precedence over the asset of the same name in a loaded fastfile, so an edited file replaces the stock asset while
the loaded fastfile provides everything there is no file for. Assets of several loaded fastfiles can be combined: the
script strings an asset taken from a loaded fastfile uses (bone and notetrack names, path node and weapon tags) are
written by value into the new zone's table, which holds only the script strings of the zone's own assets.
Written fastfiles are unsigned. The game never loads `uimap`, `aitype`, `mptype`, `character` or `xmodelalias` from a
fastfile, so zones containing them are rejected.

The zone load and write code of this game is written by hand, not generated; see [IW5XenonZoneCode.md](IW5XenonZoneCode.md).

## Linking

The zone definition `Unlinker` writes links again from the dumped files:

- a map zone (one with a clip map, com world or gfx world) is linked with its stock fastfile loaded, for example
  `Linker --base-folder dump/mp_dome --asset-search-path dump/mp_dome --source-search-path dump/mp_dome/zone_source
  -l mp_dome.ff mp_dome`. Its definition lists every asset; the files replace the assets they hold and the loaded
  fastfile provides the rest;
- any other zone is linked from the dumped files alone. Its definition lists the assets that cannot be created from
  files (streamed images and the types not marked as loaded below) as references to the
  assets of other zones (`<type>,,<name>`), and leaves out the empty rawfile every zone carries, for which no file is
  dumped. A menu of another zone that a menu list holds is listed as a reference before its menu list, which takes it in
  place of the menu file. Change a reference to a full entry and load the stock fastfile with `-l` to ship that asset in
  the zone instead.

Weapons and vehicles name the sounds and animations they use; many of these are in other zones (the sounds of
`common`). `Unlinker` lists the ones the zone does not hold in `zone_source/assetlist/<zone>_external.csv`, and the
definition ignores them (`ignore,<zone>_external`), so the Linker does not look for them.

A light's place in the falloff lightmap follows from the width of the attenuation image of the light before it. When
that image is only referenced (berlin's lights use `falloff_linear`, which code_post_gfx holds), the dumped light file
ends with the width the zone gave it, so the next light is placed without the zone that holds the image.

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

`Unlinker` dumps every model twice: as stored (`xmodel/<name>.xbox360.xmodel` and `xmodelsurfs/`), which links
again exactly, and as an IW5 model JSON with one glTF file per LOD, which links again from edited geometry. As for the
other games, a model whose bones store no local translations but do have bone bounds is dumped with the type
`viewhands` (every stock first-person arms model), and the Linker writes its translations as zero again. A glTF skin
whose joints are already in an order an XModel can store (root bones first, every other bone after its parent) keeps
that order, so a dumped model links again with its bones where they were; other skins are reordered breadth first.

Two values are computed as the stock Xbox 360 models store them, which differs on purpose from the upstream loaders
of the other games:

- the **radius** is the largest distance of a LOD 0 vertex from the model origin (upstream: the half size of the
  bounds);
- the **part classification** (the hit location of each bone): a bone the table names gets its hit location, and every
  other bone that of its parent (upstream: none). A model named `mp_...` uses `partclassification_mp.csv`, any other
  `partclassification.csv`, as the stock models do; first-person arms (`viewhands`) have none, as in stock. In
  `raw/iw5xenon` both tables also give `tag_weapon_left` and `tag_shield_back` the hit location `shield`, as every
  stock model that has these bones does. Checked against all 288 stock models with a part classification in the
  TU24 dumps (MP and single-player bodies alike).

Every model gets the per-surface **surfaceInfo** (one half float per surface, which the game reads for every surface
when it loads the model, without checking that it is there; a model without it faults on the console), estimated from
the surface's world and texture area as the stock values scatter around, and **memUsage**.

Skinned models (type `animated` or `viewhands`, or any vertex with more than one bone) also get, as the stock ones:

- **even weight classes.** The game skins the blended vertices of a surface one weight count at a time, two vertices
  per step, and writes each pair with 16-byte aligned stores into 24-byte output vertices. After a class with an odd
  vertex count the next class starts 8 bytes off, its stores land 8 bytes early and all its vertices are drawn from
  shifted data (the model shows as long flat shards). Every stock blended surface therefore has an even vertex count
  for each weight count, an odd one filled up with a vertex of zeros that no triangle uses. A glTF file does not keep
  those vertices, so the Linker adds them again. A stock body linked from its dump has the stock vertex counts, blend
  data, positions and triangles byte for byte;
- **bone bounds** (`boneInfo`) relative to each bone, from the vertices whose first bone it is (stock first-person arms
  match within 0.011 units; stock player bodies store other, symmetric boxes that their mesh does not give).

Known differences from the stock models that remain:

- rigid models (weapons, props): the **bone bounds** are in model space;
- the bone pose goes through glTF as float32 local transforms, so a model linked from its dump has its local
  quaternions within 1 of 32767 per component and its translations and base pose within 0.002 units of the stock ones;
- tangents are computed by the Linker, so packed tangents (and a few binormal signs) differ from the stock ones;
- stock models whose bones are all at no hit location although the table names some of them (heads, which take their
  hit locations from the body they are attached to, and some props) get the table's hit locations;
- stock surfaces can hold a few vertices no triangle uses; a glTF file does not keep them, so such a model's bounds
  can be smaller than the stock ones.

A LOD's `surfaces` names the XModelSurfs it uses. When the zone already holds an XModelSurfs of that name (built for an
earlier model from the same geometry), the model uses it instead of writing a copy.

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
- `materials` changes the base model's materials, either by name (an object: base material to new material; the
  materials it does not name stay the base ones) or as the whole list (an array with one material per surface of all
  LODs, in the base model's order). Each key of the object must be a material the base model uses, and the array
  must have one entry per surface; the Linker refuses the model otherwise.
- Everything else comes from the base model: LODs, distances, bones, bounds, collision and physics. The JSON takes no
  other keys.

The model costs its XModel record, its material list and its bone bounds; the surfaces and the bone arrays are the
base model's. (A copy of the base model's glTF files with renamed materials links too: the zone stores equal vertex
and index buffers once, but each copy has its own surface records, bone weights, rigid lists, collision trees and
bone arrays, about 5.6 KB per camo for a BO2 MP7 view model.) Unlinked, it dumps like the stock camo models: its LODs
name the base model's surfaces, its glTF files are the base geometry with the new materials, and its console file
links again to the same fastfile. Camo models built this way were not tested on a console; the tested camo models
are copies of the base model's glTF files.

## Fonts

Fonts compile from a TrueType file with the IW5 font JSON (`file`, `fontSize`, `yOffset`, `generatedMaterialName`,
`generatedGlowMaterialName`), baking glyphs 0x20 to 0xFF into their own 256-texel-wide 8_8_8_8 atlas. The stock fonts
also carry the controller button icons as glyphs below 0x20, in the shared atlas `fonts/gamefonts_xenon`. To keep them,
name the stock font with the optional field `keepGlyphsFrom` (for example `"keepGlyphsFrom": "fonts/smallFont"`): its
glyphs below 0x20 are copied, metrics and texels, from its atlas (decoded from DXT5) into rows below the baked glyphs,
and the glyph table keeps the stock order (0x20 to 0x7F at their index, the others in ascending order). The stock font
is taken from a loaded fastfile (`-l`); a font of another name can instead come from a dump on the search path (its
compiled font JSON, its material's JSON and the colorMap image as `images/<name>.dds`). A font that replaces the stock
font of the same name therefore needs the fastfile holding it loaded. At the stock font's pixel height the icons are
copied texel for texel; at another `fontSize` their metrics and texels are scaled by the ratio of the pixel heights
(bilinear). The icons keep the stock vertical placement: `yOffset` moves only the baked glyphs. Compilation fails when
the stock font cannot be found or its atlas cannot be decoded.

A TrueType font of the stock pixel height can still draw much wider than the stock font it replaces, so text wraps or
overflows where the menus expect the stock widths. The optional field `fitWidthTo` names a stock font (found as for
`keepGlyphsFrom`; only its glyph metrics are used) whose widths the compiled font follows: the font keeps `fontSize` as
its pixel height, on which the menu layout depends, while its glyphs are rendered at the height where their average
advance over A-Z, a-z and 0-9 equals the stock font's average glyph `dx` for the same characters. Only the characters
both fonts have count (a capitals-only TrueType font is fitted on A-Z and 0-9). The Linker prints the chosen render
height and its scale to `fontSize`. Compilation fails when the stock font cannot be found or the two fonts have none of
these characters in common. The optional field `glyphScale` (a number above 0, default 1) multiplies the height the
glyphs are rendered at, after `fitWidthTo` when both are given; the pixel height (line height) stays `fontSize`.
Glyphs rendered smaller than `fontSize` keep the baseline, so text sits low in the line with an empty band above it;
`"centerScaled": true` moves the TrueType glyphs up by half the height lost to the scaling (rounded), centring them in
the line. It adds to `yOffset` (which can move them further, in pixels, negative is up) and leaves the glyphs below 0x20
kept from a stock font where they are. `keptGlyphsOffsetY` (pixels, positive is down) moves those kept glyphs instead,
for example to line the button icons up with the centre of scaled text.

Stock fonts do not centre their text: each puts its baseline a fixed distance above the line origin (4 px for smallFont,
5 for normalFont, 8 for hudBigFont), and menu rows, HUD dividers and icons are laid out around that. `centerScaled`
cannot reproduce it. Prefer `"alignTo": "<stock font>"`: after baking, the TrueType glyphs move so that the median bottom
of the flat capitals (H E F T I Z X L K N M) equals the stock font's. It replaces `centerScaled` (giving both is an
error), and the glyphs kept with `keepGlyphsFrom` then keep their stock relation to the text, so `keptGlyphsOffsetY` is
normally not needed. `"matchAdvanceOf": "0123456789:"` gives the listed characters the stock font's advance (from
`alignTo`, else `keepGlyphsFrom`) with their ink centred in it, so numbers laid out by width (ammo counts, timers, scores)
keep the stock layout even when the typeface is narrower or wider. `"fallbackFile": "fonts/<other>.ttf"` bakes the
letters the main file lacks (a display face without digits, say) from a second TrueType file at the same render height
and offset; the Linker lists the letters it took from it.

### Checks against the stock font

Every compiled font is compared with the stock font it replaces: the one named by `alignTo` or `keepGlyphsFrom`, else
the font of the same name in a loaded fastfile (`fitWidthTo` is only a width target and is not compared against). The Linker prints one metrics line per font (ours, then
stock), and a warning with a stable code for each rule broken, so a build log can be searched for them:

| Code | Rule (relative to the stock font) |
|---|---|
| `[font.emptyGlyph]` | A letter of 0x21-0x7E with ink in the stock font has none in the compiled font. Always an error. |
| `[font.missingGlyph]` | The TrueType file (and its fallback) has no glyph for a letter of 0x21-0x7E. |
| `[font.capBottom]` | The capitals end more than 1 px from where stock ends them (text sits high or low). |
| `[font.capTop]` | The capitals start more than max(1, 5% of `fontSize`) px from stock. |
| `[font.lineBottom]`, `[font.lineTop]` | Glyphs reach more than 1 px below or above the stock glyphs (rows sized for stock clip them). |
| `[font.advance]` | A digit's advance differs by more than 1 px (right-aligned and fixed-layout numbers move). |
| `[font.width]` | The capitals or the lower case together are more than 10% narrower or wider. |
| `[font.space]` | The space advance differs by more than 1 px. |

`"metricsCheck"` is `"warn"` (the default), `"error"` (refuse the font on any rule) or `"off"`. The glyph fields are
narrow (offsets -128 to 127, sizes and advances 0 to 255); a `fontSize` whose glyphs would not fit fails the bake instead
of wrapping.

Choose the typeface first: the width rules and the vertical rules cannot both be met by scaling a face whose proportions
differ much from the stock face. A face whose capitals advance (sum over A-Z) per pixel of cap height is within about 15%
of the stock font's fits; much narrower faces need `matchAdvanceOf` at least for the digits.

The optional field `glyphImages` replaces the texels of glyphs with PNG files on the search path, for example custom
button icons: `"glyphImages": {"1": "images/icons/a.png", "18": "images/icons/lt.png"}` (keys are codepoints). It is
applied after `keepGlyphsFrom`; each glyph keeps its metrics (box size, advance, offsets) and the image is fitted into its
box with the aspect ratio kept, centred, area-averaged when downscaled, with its alpha. A glyph the font does not have,
or a PNG that is missing or cannot be decoded, fails the compilation. The button glyphs of the stock fonts (fonts with
fewer icons have a subset; the other codepoints below 0x20 are empty boxes):

| Codepoint | Button | Codepoint | Button |
|---|---|---|---|
| 1 | A | 16 | Left stick (L3) |
| 2 | B | 17 | Right stick (R3) |
| 3 | X | 18 | LT |
| 4 | Y | 19 | RT |
| 5 | LB | 20 | D-pad up |
| 6 | RB | 21 | D-pad down |
| 14 | Start | 22 | D-pad left |
| 15 | Back | 23 | D-pad right |

## Images

Streamed images keep their pixels in the game's `imagefile<n>.pak` files. Pass the folders holding them (the game folder
and any DLC package folders) with `--search-path` to dump these images. A few stock images have a level whose stored
pixels are all zero (for example the largest level of `dustmote#0` in `mp_dome`, as stored in `imagefile1.pak`); their
dumps show it as stored.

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
XenonImageConverter --png images/*.dds
```

Laid out again from their dumped DDS files, the stock images stored in zones match their original records and bytes.
Some stock images reserve the full surface size the Xbox 360 SDK computes instead of ending at the last 4 KiB page their
levels occupy; the game reads the stored size either way, so images written by OAT use the smaller size.

## Sounds

Sound alias lists load from `soundaliases/<name>.csv` as `Unlinker` dumps it (one row per alias and language
variant). Loaded sounds load from `sound/<name>.xma`, a RIFF XMA2 file. The game plays loaded sounds only as XMA, so
a file or record in another format is refused.

Encode new sounds with the Xbox 360 SDK's `xma2encode` in 2 KB blocks:

```
xma2encode in.wav /TargetFile out.xma /Quality 60 /BlockSize 2
```

With the default 64 KB blocks, a short sound is one block its data does not fill, a longer one several blocks, and the
seek table names the end of each block; the console froze on a looped weapon sound encoded that way, while 2 KB blocks
(each packet decodes on its own) play. Every stock loaded sound has another layout: one block that its data fills, in
which frames run on from packet to packet, and a seek table that gives 1, the packet count and then the sample each
packet starts at. Files written by the Unlinker carry the stock record (`iw5r` chunk) and are taken as they are. A file
without the record (an encoder file, or a dump whose record chunk was left out) is checked, and only what no stock
loaded sound has is refused:

| Code | Check | |
|---|---|---|
| `[sound.blockSize]` | the bytes per block is neither 2048 nor one block that the data fills (bytes per block the data rounded up to 2048, block count 1) | error |
| `[sound.packetChain]` | a block after the first starts mid-frame (with 2 KB blocks: any packet after the first) | error |
| `[sound.dataSize]` | the data is not whole 2048-byte packets, or does not fill the format's block count | error |
| `[sound.seek]` | the seek table is neither the encoder's (2 KB blocks: one ascending entry per block, ending at the samples encoded) nor the stock one (one block: 1, the packet count, then one ascending entry per packet from 0) | error |
| `[sound.streams]` | more than one stream or two channels (no stock loaded sound has this) | warning |
| `[sound.sampleRate]` | outside the stock range, 7988 to 48617 Hz | warning |
| `[sound.size]` | data above 1054 KB, the largest stock loaded sound | warning |
| `[sound.loopPoints]` | the file has loop points; they are not used (looped sounds play from the first frame to the last) | warning |

A file without the record and without data links as an empty record, as a few stock loaded sounds are.

## MapPackager

`MapPackager` builds the files of a custom map package for CodXe IW5's usermaps folder from a map folder (drop it on the
exe): the map zone (`<zone>.ff`), its loading screen (`loadscreen_<zone>` or `loadscreen` as `.dds` or `.png`), optional
preview images (`preview_<zone>`, defaulting to the loading screen, and `preview_<zone>_lobby` and `preview_<zone>_vote`,
defaulting to the preview) and an optional `map.json`
(`{"name": "...", "description": "...", "modes": "dm war"}`; `--name`, `--description` and `--modes` override it and,
like `--output`, apply to a single folder). The zone must be named `mp_<name>` with at most 31 characters from `a-z`,
`0-9` and `_`, the names CodXe IW5 lists; longer or other names are refused. It writes, to `<folder>/package` or
`--output`:

- `<zone>.ff`, copied unchanged;
- `<zone>_load.ff`: the localized name and description (`MPUI_<NAME>`, `MPUI_DESC_MAP_<NAME>`), `loadscreen_<zone>`
  and the materials `$levelbriefing` and `preview_<zone>`;
- `<zone>_preview.ff`: `preview_<zone>` (map list, game setup), `preview_<zone>_lobby` (lobby background; the stock
  lobby menus draw `<map image>_lobby`) and `preview_<zone>_vote` (map vote), each with its own image, and the same
  localized name and description as the loading screen zone;
- `map.arena` with the map, its localize keys, the requested modes the map's entities support and the preview material.
  Without a request it lists the supported modes in menu order, as many as fit the 47 characters CodXe IW5 reads; a
  requested list longer than that is refused;
- `<zone>.modes`: the same modes, which CodXe IW5 uses to confirm the modes of `map.arena`.

A mode is supported when the map has the entities its TU24 mode script (`maps/mp/gametypes/<mode>.gsc`) cannot start
without: the spawn points it looks up by `classname` (every set given to `placeSpawnPoints`, or to `addSpawnPoints`
without its optional flag, since the level is aborted when one is empty) and the objective entities it looks up by
`targetname` (for example `bombzone` and `sd_bomb_pickup_trig` for `sd`, two or more `flag_primary`/`flag_secondary`
for `dom`, two or more `hq_hardpoint` for `koth`, `grnd_dropZone` for `grnd`). The stock entity text stores these keys
as the game's script string numbers (708 and 713); both forms are read. The modes are the 16 with a mode script:
`dm war sd dom koth sab ctf dd conf grnd tdef infect gun oic jugg tjugg`.

The name and the description are given as text (`--name`, `--description` or `map.json`) and stored as localize
entries; `map.arena` names their keys, as the arena files of the stock maps do. The game shows a key translated only
while a loaded zone carries its entry. CodXe IW5 loads `<zone>_preview.ff` when the game reaches the menu and
`<zone>_load.ff` only when the map starts, so both zones carry the two entries: the preview zone's translate the name
and the description in the CUSTOM MAPS list and the lobby, the loading screen zone's are there for the loading screen
and the match (and for a package installed without its preview zone, whose list entry then shows the keys). Keys are
used rather than text in `map.arena` because every place that shows a map name translates a key, while CodXe IW5 shows
text only in its own list, cut to 47 characters and without the characters `@ ^ " \ %`. A name can still be written
into `map.arena` by hand as text; CodXe IW5 shows any value that is not a key as written.

The interface materials use the `2d` technique set with the values every stock interface material carries (the game
reads them from the material and derives none of them; `MapPackager.cpp` lists what each one means). The zones refer to
the `2d` technique set instead of shipping one and contain no arena file. Their sources are kept in
`sources/`; each zone is linked from them and once more from that zone, so every image is stored inside the material
that uses it, as in stock zones. `MapPackager --modes-of <file>.ents` prints the modes a dumped entity file supports.
