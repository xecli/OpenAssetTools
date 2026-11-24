#pragma once

#include "Game/IAsset.h"
#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/AudioTypesIW5Xenon.h"
#include "Game/IW5Xenon/ClipMapTypesIW5Xenon.h"
#include "Game/IW5Xenon/FontTypesIW5Xenon.h"
#include "Game/IW5Xenon/FxTypesIW5Xenon.h"
#include "Game/IW5Xenon/FxWorldTypesIW5Xenon.h"
#include "Game/IW5Xenon/GfxWorldTypesIW5Xenon.h"
#include "Game/IW5Xenon/GlassWorldTypesIW5Xenon.h"
#include "Game/IW5Xenon/ImageTypesIW5Xenon.h"
#include "Game/IW5Xenon/LightDefTypesIW5Xenon.h"
#include "Game/IW5Xenon/MaterialTypesIW5Xenon.h"
#include "Game/IW5Xenon/ModelTypesIW5Xenon.h"
#include "Game/IW5Xenon/PhysicsTypesIW5Xenon.h"
#include "Game/IW5Xenon/ShaderTypesIW5Xenon.h"
#include "Game/IW5Xenon/StringTableTypesIW5Xenon.h"
#include "Game/IW5Xenon/SurfaceTypesIW5Xenon.h"
#include "Game/IW5Xenon/TechniqueTypesIW5Xenon.h"
#include "Game/IW5Xenon/VehicleTypesIW5Xenon.h"
#include "Game/IW5Xenon/WeaponTypesIW5Xenon.h"
#include "Game/IW5Xenon/WorldTypesIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    enum XAssetType : std::int32_t
    {
        ASSET_TYPE_PHYSPRESET = 0x0,
        ASSET_TYPE_PHYSCOLLMAP = 0x1,
        ASSET_TYPE_XANIMPARTS = 0x2,
        ASSET_TYPE_XMODEL_SURFS = 0x3,
        ASSET_TYPE_XMODEL = 0x4,
        ASSET_TYPE_MATERIAL = 0x5,
        ASSET_TYPE_PIXELSHADER = 0x6,
        ASSET_TYPE_TECHNIQUE_SET = 0x7,
        ASSET_TYPE_IMAGE = 0x8,
        ASSET_TYPE_SOUND = 0x9,
        ASSET_TYPE_SOUND_CURVE = 0xA,
        ASSET_TYPE_LOADED_SOUND = 0xB,
        ASSET_TYPE_CLIPMAP = 0xC,
        ASSET_TYPE_COMWORLD = 0xD,
        ASSET_TYPE_GLASSWORLD = 0xE,
        ASSET_TYPE_PATHDATA = 0xF,
        ASSET_TYPE_VEHICLE_TRACK = 0x10,
        ASSET_TYPE_MAP_ENTS = 0x11,
        ASSET_TYPE_FXWORLD = 0x12,
        ASSET_TYPE_GFXWORLD = 0x13,
        ASSET_TYPE_LIGHT_DEF = 0x14,
        ASSET_TYPE_UI_MAP = 0x15,
        ASSET_TYPE_FONT = 0x16,
        ASSET_TYPE_MENULIST = 0x17,
        ASSET_TYPE_MENU = 0x18,
        ASSET_TYPE_LOCALIZE_ENTRY = 0x19,
        ASSET_TYPE_ATTACHMENT = 0x1A,
        ASSET_TYPE_WEAPON = 0x1B,
        ASSET_TYPE_SNDDRIVER_GLOBALS = 0x1C,
        ASSET_TYPE_FX = 0x1D,
        ASSET_TYPE_IMPACT_FX = 0x1E,
        ASSET_TYPE_SURFACE_FX = 0x1F,
        ASSET_TYPE_AITYPE = 0x20,
        ASSET_TYPE_MPTYPE = 0x21,
        ASSET_TYPE_CHARACTER = 0x22,
        ASSET_TYPE_XMODELALIAS = 0x23,
        ASSET_TYPE_RAWFILE = 0x24,
        ASSET_TYPE_SCRIPTFILE = 0x25,
        ASSET_TYPE_STRINGTABLE = 0x26,
        ASSET_TYPE_LEADERBOARD = 0x27,
        ASSET_TYPE_STRUCTURED_DATA_DEF = 0x28,
        ASSET_TYPE_TRACER = 0x29,
        ASSET_TYPE_VEHICLE = 0x2A,
        ASSET_TYPE_ADDON_MAP_ENTS = 0x2B,
        ASSET_TYPE_COUNT = 0x2C,

        ASSET_TYPE_STRING = ASSET_TYPE_COUNT,
        ASSET_TYPE_ASSETLIST = 0x2D,
    };

    enum SubAssetType
    {
        SUB_ASSET_TYPE_TECHNIQUE,

        SUB_ASSET_TYPE_COUNT
    };

    enum XFileBlock : std::int32_t
    {
        XFILE_BLOCK_TEMP = 0,
        XFILE_BLOCK_PHYSICAL = 1,
        XFILE_BLOCK_RUNTIME = 2,
        XFILE_BLOCK_VIRTUAL = 3,
        XFILE_BLOCK_LARGE = 4,
        XFILE_BLOCK_CALLBACK = 5,
        XFILE_BLOCK_SCRIPT = 6,

        MAX_XFILE_COUNT = 7,
    };

    // TU24 stores packed offsets as a four-bit block index followed by a
    // 28-bit block offset. All non-following records use this encoding;
    // INSERT pointers continue to route through the dedicated block 3 path.
    static constexpr unsigned XENON_OFFSET_BLOCK_BIT_COUNT = 4u;

    struct ScriptStringList
    {
        std::int32_t count;
        const char** strings;
    };

    // Bone counts per part type, the last entry being the count of all parts.
    constexpr auto XANIM_PART_TYPE_COUNT = 12u;
    constexpr auto XANIM_PART_TYPE_ALL = XANIM_PART_TYPE_COUNT - 1u;

    // Fixed 32-bit Xenon serialization layout. Keep this separate from the
    // native host type so x64 tools preserve every wire offset.
    struct XAnimPartsWire
    {
        std::uint32_t name;
        std::uint16_t dataByteCount;
        std::uint16_t dataShortCount;
        std::uint16_t dataIntCount;
        std::uint16_t randomDataByteCount;
        std::uint16_t randomDataIntCount;
        std::uint16_t numframes;
        std::uint8_t flags;
        std::uint8_t boneCount[XANIM_PART_TYPE_COUNT];
        std::uint8_t notifyCount;
        std::uint8_t assetType;
        std::uint8_t isDefault;
        std::uint32_t randomDataShortCount;
        std::uint32_t indexCount;
        std::uint32_t framerate;
        std::uint32_t frequency;
        std::uint32_t names;
        std::uint32_t dataByte;
        std::uint32_t dataShort;
        std::uint32_t dataInt;
        std::uint32_t randomDataShort;
        std::uint32_t randomDataByte;
        std::uint32_t randomDataInt;
        std::uint32_t indices;
        std::uint32_t notify;
        std::uint32_t deltaPart;
    };

    // The game's XAnimParts. The console build has eleven part types and keeps the bone count of all parts in the last
    // entry of boneCount, which is also the number of bone names.
    struct XAnimParts
    {
        const char* name;
        std::uint16_t dataByteCount;
        std::uint16_t dataShortCount;
        std::uint16_t dataIntCount;
        std::uint16_t randomDataByteCount;
        std::uint16_t randomDataIntCount;
        std::uint16_t numframes;
        std::uint8_t flags;
        std::uint8_t boneCount[XANIM_PART_TYPE_COUNT];
        std::uint8_t notifyCount;
        std::uint8_t assetType;
        std::uint8_t isDefault;
        std::uint32_t randomDataShortCount;
        std::uint32_t indexCount;
        float framerate;
        float frequency;
        IW5::ScriptString* names;
        unsigned char* dataByte;
        short* dataShort;
        int* dataInt;
        short* randomDataShort;
        unsigned char* randomDataByte;
        int* randomDataInt;
        IW5::XAnimIndices indices;
        IW5::XAnimNotifyInfo* notify;
        IW5::XAnimDeltaPart* deltaPart;
    };

    // The game's XAUDIOREVERBSETTINGS.
    struct XAUDIOREVERBSETTINGS
    {
        std::uint32_t ReflectionsDelay;
        std::uint8_t ReverbDelay;
        std::uint8_t RearDelay;
        std::uint8_t PositionLeft;
        std::uint8_t PositionRight;
        std::uint8_t PositionMatrixLeft;
        std::uint8_t PositionMatrixRight;
        std::uint8_t EarlyDiffusion;
        std::uint8_t LateDiffusion;
        std::uint8_t LowEQGain;
        std::uint8_t LowEQCutoff;
        std::uint8_t HighEQGain;
        std::uint8_t HighEQCutoff;
        float RoomFilterFreq;
        float RoomFilterMain;
        float RoomFilterHF;
        float ReflectionsGain;
        float ReverbGain;
        float DecayTime;
        float Density;
        float RoomSize;
    };

    struct XaReverbSettings
    {
        std::int32_t presetOverridden;
        XAUDIOREVERBSETTINGS reverbSettings;
    };

    // The game loads a fixed table of reverb settings, one per reverb preset.
    constexpr auto SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT = 26u;

    struct SndDriverGlobals
    {
        XaReverbSettings* reverbSettings;
        const char* name;
    };

    union XAssetHeader
    {
        IW5::PhysPreset* physPreset;
        PhysCollmap* physCollmap;
        XModelSurfs* modelSurfs;
        XModel* model;
        FxEffectDef* fx;
        ComWorld* comWorld;
        FxWorld* fxWorld;
        GfxWorld* gfxWorld;
        GlassWorld* glassWorld;
        ClipMap* clipMap;
        IW5::PathData* pathData;
        IW5::MapEnts* mapEnts;
        XAnimParts* parts;
        PixelShader* pixelShader;
        TechniqueSet* techniqueSet;
        Image* image;
        Material* material;
        LightDef* lightDef;
        Font* font;
        TracerDef* tracerDef;
        SoundCurve* soundCurve;
        LoadedSound* loadedSound;
        Sound* sound;
        IW5::LocalizeEntry* localize;
        IW5::MenuList* menuList;
        IW5::menuDef_t* menu;
        IW5::RawFile* rawfile;
        IW5::ScriptFile* scriptfile;
        IW5::StringTable* stringTable;
        IW5::LeaderboardDef* leaderboardDef;
        SndDriverGlobals* sndDriverGlobals;
        IW5::StructuredDataDefSet* structuredDataDefSet;
        FxImpactTable* impactFx;
        SurfaceFxTable* surfaceFx;
        IW5::VehicleTrack* vehicleTrack;
        AddonMapEnts* addonMapEnts;
        WeaponCompleteDef* weapon;
        WeaponAttachment* attachment;
        Vehicle* vehicle;
        void* data;
    };

    struct XAsset
    {
        XAssetType type;
        XAssetHeader header;
    };

    struct XAssetList
    {
        ScriptStringList stringList;
        std::int32_t assetCount;
        XAsset* assets;
    };

    struct ScriptStringListWire
    {
        std::int32_t count;
        std::uint32_t strings;
    };

    struct XAssetWire
    {
        std::int32_t type;
        std::uint32_t header;
    };

    struct XAssetListWire
    {
        ScriptStringListWire stringList;
        std::int32_t assetCount;
        std::uint32_t assets;
    };

    static_assert(sizeof(ScriptStringListWire) == 8);
    static_assert(sizeof(XAssetWire) == 8);
    static_assert(sizeof(XAssetListWire) == 16);
    static_assert(sizeof(IW5::RawFile) == (sizeof(void*) == 4 ? 16 : 24));
    static_assert(sizeof(IW5::ScriptFile) == (sizeof(void*) == 4 ? 24 : 40));
    static_assert(sizeof(IW5::StringTable) == (sizeof(void*) == 4 ? 16 : 24));
    static_assert(sizeof(IW5::StringTableCell) == (sizeof(void*) == 4 ? 8 : 16));
    static_assert(sizeof(IW5::LocalizeEntry) == (sizeof(void*) == 4 ? 8 : 16));
    static_assert(sizeof(XAnimParts) == (sizeof(void*) == 4 ? 88 : 136));
    static_assert(sizeof(XAnimPartsWire) == 88u);
    static_assert(offsetof(XAnimPartsWire, name) == 0x00u);
    static_assert(offsetof(XAnimPartsWire, dataByteCount) == 0x04u);
    static_assert(offsetof(XAnimPartsWire, dataShortCount) == 0x06u);
    static_assert(offsetof(XAnimPartsWire, dataIntCount) == 0x08u);
    static_assert(offsetof(XAnimPartsWire, randomDataByteCount) == 0x0Au);
    static_assert(offsetof(XAnimPartsWire, randomDataIntCount) == 0x0Cu);
    static_assert(offsetof(XAnimPartsWire, numframes) == 0x0Eu);
    static_assert(offsetof(XAnimPartsWire, flags) == 0x10u);
    static_assert(offsetof(XAnimPartsWire, boneCount) == 0x11u);
    static_assert(offsetof(XAnimPartsWire, boneCount) + XANIM_PART_TYPE_ALL == 0x1Cu);
    static_assert(offsetof(XAnimPartsWire, notifyCount) == 0x1Du);
    static_assert(offsetof(XAnimPartsWire, assetType) == 0x1Eu);
    static_assert(offsetof(XAnimPartsWire, isDefault) == 0x1Fu);
    static_assert(offsetof(XAnimPartsWire, randomDataShortCount) == 0x20u);
    static_assert(offsetof(XAnimPartsWire, indexCount) == 0x24u);
    static_assert(offsetof(XAnimPartsWire, names) == 0x30u);
    static_assert(offsetof(XAnimPartsWire, dataByte) == 0x34u);
    static_assert(offsetof(XAnimPartsWire, dataShort) == 0x38u);
    static_assert(offsetof(XAnimPartsWire, dataInt) == 0x3Cu);
    static_assert(offsetof(XAnimPartsWire, randomDataShort) == 0x40u);
    static_assert(offsetof(XAnimPartsWire, randomDataByte) == 0x44u);
    static_assert(offsetof(XAnimPartsWire, randomDataInt) == 0x48u);
    static_assert(offsetof(XAnimPartsWire, indices) == 0x4Cu);
    static_assert(offsetof(XAnimPartsWire, notify) == 0x50u);
    static_assert(offsetof(XAnimPartsWire, deltaPart) == 0x54u);
    static_assert(sizeof(XAUDIOREVERBSETTINGS) == 48u);
    static_assert(offsetof(XAUDIOREVERBSETTINGS, ReverbDelay) == 0x04u);
    static_assert(offsetof(XAUDIOREVERBSETTINGS, HighEQCutoff) == 0x0Fu);
    static_assert(offsetof(XAUDIOREVERBSETTINGS, RoomFilterFreq) == 0x10u);
    static_assert(offsetof(XAUDIOREVERBSETTINGS, RoomSize) == 0x2Cu);
    static_assert(sizeof(XaReverbSettings) == 52u);
    static_assert(offsetof(XaReverbSettings, reverbSettings) == 0x04u);
    static_assert(sizeof(XaReverbSettings) * SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT == 0x548u);
    // These are the retail Xenon (32-bit) wire sizes, not host ABI sizes.
    static constexpr size_t PHYSPRESET_WIRE_SIZE = 68u;
    static constexpr size_t XANIMPARTS_WIRE_SIZE = 88u;

    using AssetPhysPreset = Asset<ASSET_TYPE_PHYSPRESET, IW5::PhysPreset>;
    using AssetPhysCollMap = Asset<ASSET_TYPE_PHYSCOLLMAP, PhysCollmap>;
    using AssetXAnim = Asset<ASSET_TYPE_XANIMPARTS, XAnimParts>;
    using AssetXModelSurfs = Asset<ASSET_TYPE_XMODEL_SURFS, XModelSurfs>;
    using AssetXModel = Asset<ASSET_TYPE_XMODEL, XModel>;
    using AssetMaterial = Asset<ASSET_TYPE_MATERIAL, Material>;
    using AssetPixelShader = Asset<ASSET_TYPE_PIXELSHADER, PixelShader>;
    using AssetTechniqueSet = Asset<ASSET_TYPE_TECHNIQUE_SET, TechniqueSet>;
    using AssetImage = Asset<ASSET_TYPE_IMAGE, Image>;
    using AssetSound = Asset<ASSET_TYPE_SOUND, Sound>;
    using AssetSoundCurve = Asset<ASSET_TYPE_SOUND_CURVE, SoundCurve>;
    using AssetLoadedSound = Asset<ASSET_TYPE_LOADED_SOUND, LoadedSound>;
    using AssetClipMap = Asset<ASSET_TYPE_CLIPMAP, ClipMap>;
    using AssetComWorld = Asset<ASSET_TYPE_COMWORLD, ComWorld>;
    using AssetGlassWorld = Asset<ASSET_TYPE_GLASSWORLD, GlassWorld>;
    using AssetPathData = Asset<ASSET_TYPE_PATHDATA, IW5::PathData>;
    using AssetMapEnts = Asset<ASSET_TYPE_MAP_ENTS, IW5::MapEnts>;
    using AssetFxWorld = Asset<ASSET_TYPE_FXWORLD, FxWorld>;
    using AssetGfxWorld = Asset<ASSET_TYPE_GFXWORLD, GfxWorld>;
    using AssetLightDef = Asset<ASSET_TYPE_LIGHT_DEF, LightDef>;
    using AssetFont = Asset<ASSET_TYPE_FONT, Font>;
    using AssetLocalize = Asset<ASSET_TYPE_LOCALIZE_ENTRY, IW5::LocalizeEntry>;
    using AssetAttachment = Asset<ASSET_TYPE_ATTACHMENT, WeaponAttachment>;
    using AssetWeapon = Asset<ASSET_TYPE_WEAPON, WeaponCompleteDef>;
    using AssetFx = Asset<ASSET_TYPE_FX, FxEffectDef>;
    using AssetImpactFx = Asset<ASSET_TYPE_IMPACT_FX, FxImpactTable>;
    using AssetSurfaceFx = Asset<ASSET_TYPE_SURFACE_FX, SurfaceFxTable>;
    using AssetVehicleTrack = Asset<ASSET_TYPE_VEHICLE_TRACK, IW5::VehicleTrack>;
    using AssetAddonMapEnts = Asset<ASSET_TYPE_ADDON_MAP_ENTS, AddonMapEnts>;
    using AssetRawFile = Asset<ASSET_TYPE_RAWFILE, IW5::RawFile>;
    using AssetScript = Asset<ASSET_TYPE_SCRIPTFILE, IW5::ScriptFile>;
    using AssetStringTable = Asset<ASSET_TYPE_STRINGTABLE, IW5::StringTable>;
    using AssetLeaderboard = Asset<ASSET_TYPE_LEADERBOARD, IW5::LeaderboardDef>;
    using AssetMenuList = Asset<ASSET_TYPE_MENULIST, IW5::MenuList>;
    using AssetMenu = Asset<ASSET_TYPE_MENU, IW5::menuDef_t>;
    using AssetSndDriverGlobals = Asset<ASSET_TYPE_SNDDRIVER_GLOBALS, SndDriverGlobals>;
    using AssetStructuredDataDefSet = Asset<ASSET_TYPE_STRUCTURED_DATA_DEF, IW5::StructuredDataDefSet>;
    using AssetTracer = Asset<ASSET_TYPE_TRACER, TracerDef>;
    using AssetVehicle = Asset<ASSET_TYPE_VEHICLE, Vehicle>;

    using SubAssetTechnique = SubAsset<SUB_ASSET_TYPE_TECHNIQUE, MaterialTechnique>;
} // namespace IW5Xenon

DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetPhysCollMap, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetXAnim, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetXModelSurfs, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetXModel, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetMaterial, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetPixelShader, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetTechniqueSet, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetImage, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetSound, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetSoundCurve, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetLoadedSound, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetClipMap, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetComWorld, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetGlassWorld, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetFxWorld, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetGfxWorld, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetLightDef, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetFont, fontName);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetAttachment, szInternalName);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetWeapon, szInternalName);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetSndDriverGlobals, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetFx, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetImpactFx, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetSurfaceFx, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetVehicleTrack, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetAddonMapEnts, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetTracer, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetVehicle, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetPathData, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetMapEnts, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetLocalize, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetMenuList, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetMenu, window.name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetRawFile, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetScript, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetStringTable, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetLeaderboard, name);
DEFINE_ASSET_NAME_ACCESSOR(IW5Xenon::AssetStructuredDataDefSet, name);
