 Read from fastfiles.                                                         |# Supported Asset Types

All asset types are supported to be loaded from other fastfiles in memory. The following section specify which assets
are supported to be dumped to disk (using `Unlinker`) and loaded from disk (using `Linker`):

- ❌ = Currently unsupported
- ✅ = Supported
- ⁉️ = Partial support

## IW3 (Call of Duty 4: Modern Warfare)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                              |
| XAnimParts           | ✅              | ✅              |                                                                              |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet | ✅              | ✅              | For shaders: only dumps/loads shader bytecode.                               |
| GfxImage             | ✅              | ✅              |                                                                              |
| snd_alias_list_t     | ❌              | ❌              |                                                                              |
| SndCurve             | ✅              | ✅              |                                                                              |
| LoadedSound          | ✅              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ❌              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ✅              | ✅              |                                                                              |
| Font_s               | ✅              | ✅              |                                                                              |
| MenuList             | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.      |
| menuDef_t            | ✅              | ✅              | See menulist.                                                                |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponDef            | ✅              | ✅              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |

## IW4 (Call of Duty: Modern Warfare 2)

| Asset Type                | Dumping Support | Loading Support | Notes                                                                        |
|---------------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset                | ✅              | ✅              |                                                                              |
| PhysCollmap               | ❌              | ❌              |                                                                              |
| XAnimParts                | ✅              | ✅              |                                                                              |
| XModel                    | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material                  | ✅              | ✅              |                                                                              |
| MaterialPixelShader       | ✅              | ✅              | Only dumps/loads shader bytecode.                                            |
| MaterialVertexShader      | ✅              | ✅              | Only dumps/loads shader bytecode.                                            |
| MaterialVertexDeclaration | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet      | ✅              | ✅              |                                                                              |
| GfxImage                  | ✅              | ❌              |                                                                              |
| snd_alias_list_t          | ❌              | ❌              |                                                                              |
| SndCurve                  | ✅              | ✅              |                                                                              |
| LoadedSound               | ✅              | ❌              |                                                                              |
| clipMap_t                 | ❌              | ❌              |                                                                              |
| ComWorld                  | ❌              | ❌              |                                                                              |
| GameWorldSp               | ❌              | ❌              |                                                                              |
| GameWorldMp               | ❌              | ❌              |                                                                              |
| MapEnts                   | ⁉️               | ❌              | Entity string can be exported. Binary data currently not.                    |
| FxWorld                   | ❌              | ❌              |                                                                              |
| GfxWorld                  | ❌              | ❌              |                                                                              |
| GfxLightDef               | ✅              | ✅              |                                                                              |
| Font_s                    | ✅              | ✅              |                                                                              |
| MenuList                  | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.      |
| menuDef_t                 | ✅              | ✅              | See menulist.                                                                |
| LocalizeEntry             | ✅              | ✅              |                                                                              |
| WeaponCompleteDef         | ✅              | ✅              |                                                                              |
| FxEffectDef               | ❌              | ❌              |                                                                              |
| FxImpactTable             | ❌              | ❌              |                                                                              |
| RawFile                   | ✅              | ✅              |                                                                              |
| StringTable               | ✅              | ✅              |                                                                              |
| LeaderboardDef            | ✅              | ✅              |                                                                              |
| StructuredDataDefSet      | ✅              | ✅              | The format is custom due to lacking information about original format.       |
| TracerDef                 | ✅              | ✅              |                                                                              |
| VehicleDef                | ✅              | ✅              |                                                                              |
| AddonMapEnts              | ⁉️               | ❌              | MapEnts String can be exported. Binary data currently not.                   |

## IW5 (Call of Duty: Modern Warfare 3)

| Asset Type                | Dumping Support | Loading Support | Notes                                                                                                         |
|---------------------------|-----------------|-----------------|---------------------------------------------------------------------------------------------------------------|
| PhysPreset                | ✅              | ✅              |                                                                                                               |
| PhysCollmap               | ❌              | ❌              |                                                                                                               |
| XAnimParts                | ✅              | ✅              |                                                                                                               |
| XModelSurfs               | ❌              | ❌              |                                                                                                               |
| XModel                    | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`.                                  |
| Material                  | ✅              | ✅              |                                                                                                               |
| MaterialPixelShader       | ❌              | ❌              |                                                                                                               |
| MaterialVertexShader      | ❌              | ❌              |                                                                                                               |
| MaterialVertexDeclaration | ❌              | ❌              |                                                                                                               |
| MaterialTechniqueSet      | ❌              | ❌              |                                                                                                               |
| GfxImage                  | ✅              | ✅              |                                                                                                               |
| snd_alias_list_t          | ❌              | ❌              |                                                                                                               |
| SndCurve                  | ✅              | ✅              |                                                                                                               |
| LoadedSound               | ✅              | ❌              |                                                                                                               |
| clipMap_t                 | ❌              | ❌              |                                                                                                               |
| ComWorld                  | ❌              | ❌              |                                                                                                               |
| GlassWorld                | ❌              | ❌              |                                                                                                               |
| PathData                  | ❌              | ❌              |                                                                                                               |
| VehicleTrack              | ❌              | ❌              |                                                                                                               |
| MapEnts                   | ⁉️               | ❌              | Entity string can be exported. Binary data currently not.                                                     |
| FxWorld                   | ❌              | ❌              |                                                                                                               |
| GfxWorld                  | ❌              | ❌              |                                                                                                               |
| GfxLightDef               | ✅              | ✅              |                                                                                                               |
| Font_s                    | ✅              | ✅              |                                                                                                               |
| MenuList                  | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.                                       |
| menuDef_t                 | ✅              | ✅              | See menulist.                                                                                                 |
| LocalizeEntry             | ✅              | ✅              |                                                                                                               |
| WeaponAttachment          | ✅              | ✅              |                                                                                                               |
| WeaponCompleteDef         | ✅              | ✅              |                                                                                                               |
| FxEffectDef               | ❌              | ❌              |                                                                                                               |
| FxImpactTable             | ❌              | ❌              |                                                                                                               |
| SurfaceFxTable            | ❌              | ❌              |                                                                                                               |
| RawFile                   | ✅              | ✅              |                                                                                                               |
| ScriptFile                | ⁉️               | ⁉️               | Can only be dumped/loaded as binary. Editing is possible with [GSC-Tool](https://github.com/xensik/gsc-tool). |
| StringTable               | ✅              | ✅              |                                                                                                               |
| LeaderboardDef            | ✅              | ✅              |                                                                                                               |
| StructuredDataDefSet      | ❌              | ❌              |                                                                                                               |
| TracerDef                 | ✅              | ✅              |                                                                                                               |
| VehicleDef                | ✅              | ✅              |                                                                                                               |
| AddonMapEnts              | ⁉️               | ❌              | MapEnts String can be exported. Binary data currently not.                                                    |

## IW5 Xenon (Call of Duty: Modern Warfare 3, Xbox 360)

The Xbox 360 build (TU24) is registered as its own game (`IW5XENON`). Its fastfiles are big-endian and compressed with
XMemCompress (LZX). All asset types can be read from fastfiles and written into new ones; `Unlinker` dumps the types
marked below and `Linker` loads the types marked as loadable from files. See [IW5Xenon.md](IW5Xenon.md) for the file
formats, linking and the tools.

| Asset Type           | Dumping Support | Loading Support | Notes                                                                                                                                  |
|----------------------|-----------------|-----------------|----------------------------------------------------------------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              | Dumped as an info string.                                                                                                              |
| PhysCollmap          | ✅              | ✅              | JSON (`physcollmap/<name>.json`): geometry, brushes and sides by member name; planes in one array the sides index.                     |
| XAnimParts           | ✅              | ✅              | Read from `xanim/<name>.xbox360.xanim` as stored; without it from the IW5 PC compiled animation, rotations packed again.               |
| XModelSurfs          | ✅              | ✅              | Written to `xmodelsurfs/<name>.xbox360.xmodelsurfs` as stored, buffers shared with earlier surfaces as aliases; also in the LOD files. |
| XModel               | ✅              | ✅              | Read from `xmodel/<name>.xbox360.xmodel` as stored; without it built from the model JSON and glTF LODs (`<name>_lod<n>` surfaces).     |
| Material             | ✅              | ✅              | IW5 material JSON (state bits and samplers decoded) plus the Xbox 360 fields, water textures with their wave data.                     |
| MaterialPixelShader  | ✅              | ✅              | Dumped and loaded as the stored program parts (`shader_bin/ps_<name>.cached.bin` and `.physical.bin`), precompiled microcode.         |
| MaterialTechniqueSet | ✅              | ✅              | `.techset` in the IW5 PC format and `.tech` text listing each pass as stored; compiled back like IW5 PC. Vertex shaders: `vs_` files. |
| GfxImage             | ✅              | ✅              | Untiled and byte-swapped to DDS with all mip levels; loads from `.xbox360.img` or `.dds`. Water images have no pixels to dump.         |
| snd_alias_list_t     | ✅              | ✅              | Dumped as CSV, one row per alias and language variant.                                                                                 |
| SndCurve             | ✅              | ✅              |                                                                                                                                        |
| LoadedSound          | ✅              | ✅              | Dumped as RIFF XMA2 (`.xma`) around the stored XMA data.                                                                              |
| clipMap_t            | ✅              | ✅              | JSON (`clipmap/<name>.json`) with records and arrays in `.bin`; ClipInfos and shared arrays as pool indices, map ents triggers.        |
| ComWorld             | ✅              | ✅              | JSON (`comworld/<name>.json`): primary lights by member name.                                                                          |
| GlassWorld           | ✅              | ✅              | JSON (`glassworld/<name>.json`): glass data, pieces and names by member name.                                                          |
| PathData             | ✅              | ✅              | JSON (`pathdata/<name>.json`, `pathVis` in `.bin`): nodes and links by member name, tree children by index.                            |
| VehicleTrack         | ✅              | ✅              | JSON (`vehicletrack/<name>.json`): segments, sectors and obstacles by member name; branches by index.                                 |
| MapEnts              | ✅              | ✅              | Stored inside the clipmap: entity text as `.ents`, triggers in the clipmap JSON; created with the clipmap.                             |
| FxWorld              | ✅              | ✅              | JSON (`fxworld/<name>.json`): glass system by member name, glass definitions, stored buffers in `.bin`.                                |
| GfxWorld             | ✅              | ✅              | JSON (`gfxworld/<name>.json`): root record, record arrays and buffers in `.bin`, assets by name; runtime sizes derived.                |
| GfxLightDef          | ✅              | ✅              |                                                                                                                                        |
| Font_s               | ✅              | ✅              | Dumped in the IW5 compiled font JSON form; compiled from TrueType files like IW5.                                                      |
| MenuList             | ✅              | ✅              | The output is decompiled. The result will not be the same as the input. Menu lists and their menus link from the dumped `.menu` text.  |
| menuDef_t            | ✅              | ✅              | See menulist. Menus load as part of a menu list.                                                                                       |
| LocalizeEntry        | ✅              | ✅              |                                                                                                                                        |
| WeaponAttachment     | ✅              | ✅              | IW5 attachment JSON; optional `nullFields` names null display name and model arrays.                                                   |
| WeaponCompleteDef    | ✅              | ✅              | Dumped as an IW5 info string, with its accuracy graphs.                                                                                |
| FxEffectDef          | ✅              | ✅              | JSON (`fx/<name>.json`): fields of the effect and its elements by name, assets by name; counts and totalSize from the parts.           |
| FxImpactTable        | ✅              | ✅              | JSON (`impactfx/<name>.json`): the effect of each impact type on each surface and flesh type, by name.                                 |
| SurfaceFxTable       | ✅              | ✅              | JSON (`surfacefx/<name>.json`): the six entries, effects by surface name; the unnamed table is `surfacefx/.json`.                      |
| SndDriverGlobals     | ✅              | ✅              | The table of 26 reverb settings, big-endian as stored (`snddriverglobals/<name>.bin`).                                                 |
| RawFile              | ✅              | ✅              | An empty rawfile is an empty file, except the one every zone has named after itself. A rawfile named `*` is stored as `_`.             |
| ScriptFile           | ✅              | ✅              | Dumped as binary (`.gscbin`).                                                                                                          |
| StringTable          | ✅              | ✅              |                                                                                                                                        |
| LeaderboardDef       | ✅              | ✅              |                                                                                                                                        |
| StructuredDataDefSet | ✅              | ✅              | Common text form; `<name>.json` holds what it has no field for (validations, struct bit offsets, array tables).                        |
| TracerDef            | ✅              | ✅              | Dumped as an IW5 info string.                                                                                                          |
| VehicleDef           | ✅              | ✅              | Dumped as an IW5 info string.                                                                                                          |
| AddonMapEnts         | ✅              | ✅              | Spec Ops only. Entity text; brush collision (if any) in `addonmapents/<name>.json`, without it the no-brush collision.                 |

## QOS (007: Quantum of Solace)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ❌              | ❌              |                                                                              |
| PhysConstraints      | ❌              | ❌              |                                                                              |
| DestructibleDef      | ❌              | ❌              |                                                                              |
| XAnimParts           | ❌              | ❌              |                                                                              |
| XModel               | ✅              | ❌              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ❌              | ❌              |                                                                              |
| MaterialTechniqueSet | ❌              | ❌              |                                                                              |
| GfxImage             | ✅              | ❌              |                                                                              |
| snd_alias_list_t     | ❌              | ❌              |                                                                              |
| SndCurve             | ❌              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ❌              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ❌              | ❌              |                                                                              |
| Font_s               | ✅              | ❌              |                                                                              |
| MenuList             | ❌              | ❌              |                                                                              |
| menuDef_t            | ❌              | ❌              |                                                                              |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponDef            | ❌              | ❌              |                                                                              |
| SndDriverGlobals     | ❌              | ❌              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |
| XmlTree              | ❌              | ❌              |                                                                              |
| SceneAnimation       | ❌              | ❌              |                                                                              |
| Cutscene             | ❌              | ❌              |                                                                              |
| CustomCamera         | ❌              | ❌              |                                                                              |

## T4 (Call of Duty: World at War)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                              |
| PhysConstraints      | ✅              | ❌              |                                                                              |
| DestructibleDef      | ❌              | ❌              |                                                                              |
| XAnimParts           | ✅              | ✅              |                                                                              |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet | ❌              | ❌              |                                                                              |
| GfxImage             | ✅              | ✅              |                                                                              |
| snd_alias_list_t     | ❌              | ❌              |                                                                              |
| SndDriverGlobals     | ❌              | ❌              |                                                                              |
| LoadedSound          | ✅              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ✅              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ❌              | ❌              |                                                                              |
| Font_s               | ✅              | ✅              |                                                                              |
| MenuList             | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.      |
| menuDef_t            | ✅              | ✅              | See menulist.                                                                |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponDef            | ✅              | ✅              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |
| PackIndex            | ❌              | ❌              |                                                                              |

## T5 (Call of Duty: Black Ops)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                              |
| PhysConstraints      | ✅              | ❌              |                                                                              |
| DestructibleDef      | ❌              | ❌              |                                                                              |
| XAnimParts           | ✅              | ✅              |                                                                              |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet | ✅              | ❌              | For shaders: only dumps/loads shader bytecode.                               |
| GfxImage             | ✅              | ❌              | A few special image encodings are not yet supported.                         |
| SndBank              | ❌              | ❌              |                                                                              |
| SndPatch             | ❌              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ❌              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ✅              | ✅              |                                                                              |
| Font_s               | ✅              | ✅              |                                                                              |
| MenuList             | ❌              | ❌              |                                                                              |
| menuDef_t            | ❌              | ❌              |                                                                              |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponVariantDef     | ✅              | ✅              |                                                                              |
| SndDriverGlobals     | ❌              | ❌              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |
| PackIndex            | ❌              | ❌              |                                                                              |
| XGlobals             | ❌              | ❌              |                                                                              |
| ddlRoot_t            | ❌              | ❌              |                                                                              |
| Glasses              | ❌              | ❌              |                                                                              |
| EmblemSet            | ❌              | ❌              |                                                                              |

## T6 (Call of Duty: Black Ops II)

| Asset Type             | Dumping Support | Loading Support | Notes                                                                                                                                                          |
|------------------------|-----------------|-----------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------|
| PhysPreset             | ✅              | ✅              |                                                                                                                                                                |
| PhysConstraints        | ✅              | ✅              |                                                                                                                                                                |
| DestructibleDef        | ❌              | ❌              |                                                                                                                                                                |
| XAnimParts             | ✅              | ✅              |                                                                                                                                                                |
| XModel                 | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`.                                                                                   |
| Material               | ✅              | ✅              | Dumping/Loading is currently possible for materials in their compiled form. There is currently no material pipeline.                                           |
| MaterialTechniqueSet   | ✅              | ✅              | For shaders: only dumps/loads shader bytecode.                                                                                                                 |
| GfxImage               | ✅              | ✅              | A few special image encodings are not yet supported.                                                                                                           |
| SndBank                | ✅              | ✅              | The current implementation is subject to change.                                                                                                               |
| SndPatch               | ❌              | ❌              |                                                                                                                                                                |
| clipMap_t              | ❌              | ❌              |                                                                                                                                                                |
| ComWorld               | ❌              | ❌              |                                                                                                                                                                |
| GameWorldSp            | ❌              | ❌              |                                                                                                                                                                |
| GameWorldMp            | ❌              | ❌              |                                                                                                                                                                |
| MapEnts                | ⁉️               | ❌              | Entity string can be exported. Binary data currently not.                                                                                                      |
| GfxWorld               | ❌              | ❌              |                                                                                                                                                                |
| GfxLightDef            | ✅              | ✅              |                                                                                                                                                                |
| Font_s                 | ✅              | ✅              |                                                                                                                                                                |
| FontIcon               | ✅              | ✅              |                                                                                                                                                                |
| MenuList               | ❌              | ❌              |                                                                                                                                                                |
| menuDef_t              | ❌              | ❌              |                                                                                                                                                                |
| LocalizeEntry          | ✅              | ✅              |                                                                                                                                                                |
| WeaponVariantDef       | ✅              | ✅              |                                                                                                                                                                |
| WeaponAttachment       | ✅              | ✅              |                                                                                                                                                                |
| WeaponAttachmentUnique | ✅              | ✅              |                                                                                                                                                                |
| WeaponCamo             | ✅              | ✅              |                                                                                                                                                                |
| SndDriverGlobals       | ✅              | ❌              |                                                                                                                                                                |
| FxEffectDef            | ❌              | ❌              |                                                                                                                                                                |
| FxImpactTable          | ❌              | ❌              |                                                                                                                                                                |
| RawFile                | ✅              | ✅              |                                                                                                                                                                |
| StringTable            | ✅              | ✅              |                                                                                                                                                                |
| LeaderboardDef         | ✅              | ✅              |                                                                                                                                                                |
| XGlobals               | ❌              | ❌              |                                                                                                                                                                |
| ddlRoot_t              | ❌              | ❌              |                                                                                                                                                                |
| Glasses                | ❌              | ❌              |                                                                                                                                                                |
| EmblemSet              | ❌              | ❌              |                                                                                                                                                                |
| ScriptParseTree        | ⁉️               | ⁉️               | Can only be dumped/loaded as binary. Editing is possible with [GSC-Tool](https://github.com/xensik/gsc-tool). Plutonium supports loading source files however. |
| KeyValuePairs          | ✅              | ✅              | Is dumped/loaded as part of the `.zone` file.                                                                                                                  |
| VehicleDef             | ✅              | ✅              |                                                                                                                                                                |
| MemoryBlock            | ❌              | ❌              |                                                                                                                                                                |
| AddonMapEnts           | ⁉️               | ❌              | MapEnts String can be exported. Binary data currently not.                                                                                                     |
| TracerDef              | ✅              | ✅              |                                                                                                                                                                |
| SkinnedVertsDef        | ❌              | ❌              |                                                                                                                                                                |
| Qdb                    | ⁉️               | ⁉️               | Dumping/Loading is implemented as rawfiles. Their use is currently unknown.                                                                                    |
| Slug                   | ⁉️               | ⁉️               | Dumping/Loading is implemented as rawfiles. Their use is currently unknown.                                                                                    |
| FootstepTableDef       | ❌              | ❌              |                                                                                                                                                                |
| FootstepFXTableDef     | ❌              | ❌              |                                                                                                                                                                |
| ZBarrierDef            | ✅              | ✅              |                                                                                                                                                                |
