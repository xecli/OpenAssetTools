#include "ContentLoaderIW5Xenon.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/addonmapents/addonmapents_load_db.h"
#include "Game/IW5Xenon/XAssets/clipmap/clipmap_load_db.h"
#include "Game/IW5Xenon/XAssets/comworld/comworld_load_db.h"
#include "Game/IW5Xenon/XAssets/font/font_load_db.h"
#include "Game/IW5Xenon/XAssets/fx/fx_load_db.h"
#include "Game/IW5Xenon/XAssets/fxworld/fxworld_load_db.h"
#include "Game/IW5Xenon/XAssets/gfxworld/gfxworld_load_db.h"
#include "Game/IW5Xenon/XAssets/glassworld/glassworld_load_db_xenon.h"
#include "Game/IW5Xenon/XAssets/image/image_load_db.h"
#include "Game/IW5Xenon/XAssets/impactfx/impactfx_load_db.h"
#include "Game/IW5Xenon/XAssets/leaderboarddef/leaderboarddef_load_db.h"
#include "Game/IW5Xenon/XAssets/lightdef/lightdef_load_db.h"
#include "Game/IW5Xenon/XAssets/loadedsound/loadedsound_load_db.h"
#include "Game/IW5Xenon/XAssets/localizeentry/localizeentry_load_db.h"
#include "Game/IW5Xenon/XAssets/mapents/mapents_load_db.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/menudef/menudef_load_db.h"
#include "Game/IW5Xenon/XAssets/menulist/menulist_load_db.h"
#include "Game/IW5Xenon/XAssets/pathdata/pathdata_load_db.h"
#include "Game/IW5Xenon/XAssets/physcollmap/physcollmap_load_db.h"
#include "Game/IW5Xenon/XAssets/physpreset/physpreset_load_db.h"
#include "Game/IW5Xenon/XAssets/pixelshader/pixelshader_load_db.h"
#include "Game/IW5Xenon/XAssets/rawfile/rawfile_load_db.h"
#include "Game/IW5Xenon/XAssets/scriptfile/scriptfile_load_db.h"
#include "Game/IW5Xenon/XAssets/snddriverglobals/snddriverglobals_load_db.h"
#include "Game/IW5Xenon/XAssets/sound/sound_load_db.h"
#include "Game/IW5Xenon/XAssets/soundcurve/soundcurve_load_db.h"
#include "Game/IW5Xenon/XAssets/stringtable/stringtable_load_db.h"
#include "Game/IW5Xenon/XAssets/structureddatadef/structureddatadef_load_db.h"
#include "Game/IW5Xenon/XAssets/surfacefx/surfacefx_load_db.h"
#include "Game/IW5Xenon/XAssets/techniqueset/techniqueset_load_db.h"
#include "Game/IW5Xenon/XAssets/tracerdef/tracerdef_load_db.h"
#include "Game/IW5Xenon/XAssets/vehicle/vehicle_load_db.h"
#include "Game/IW5Xenon/XAssets/vehicletrack/vehicletrack_load_db.h"
#include "Game/IW5Xenon/XAssets/weapon/weapon_load_db.h"
#include "Game/IW5Xenon/XAssets/weaponattachment/weaponattachment_load_db.h"
#include "Game/IW5Xenon/XAssets/xanimparts/xanimparts_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodel/xmodel_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodelsurfs/xmodelsurfs_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/Exception/UnsupportedAssetTypeAtIndexException.h"

#include <cassert>
#include <unordered_map>

using namespace IW5Xenon;

ContentLoader::ContentLoader(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : ContentLoaderBase(zone, stream),
      m_context(context)
{
}

void ContentLoader::LoadBigEndianXStringArray(const size_t count)
{
    // Same as ContentLoaderBase::LoadXStringArray(true, count), except that the serialized pointers are big-endian
    assert(varXString != nullptr);

#ifdef ARCH_x86
    m_stream.Load<const char*>(varXString, count);
#else
    const auto fill = m_stream.LoadWithFill(4u * count);

    for (size_t index = 0; index < count; index++)
    {
        fill.FillPtr(varXString[index], 4u * index);
        m_stream.AddPointerLookup(&varXString[index], fill.BlockBuffer(4u * index));
    }
#endif

    for (size_t index = 0; index < count; index++)
        EndianSwap(varXString[index]);

    LoadXStringArray(false, count);
}

void ContentLoader::LoadScriptStrings(ScriptStringList& list)
{
    if (list.count < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_STRING, "script string count", list.count);

    if (!list.strings)
        return;

    if (GetZonePointerType(list.strings) != ZonePointerType::FOLLOWING)
        throw InvalidAssetLengthException(
            ASSET_TYPE_STRING, "script string pointer class", static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(list.strings)));

#ifdef ARCH_x86
    list.strings = m_stream.Alloc<const char*>(4u);
#else
    list.strings = m_stream.AllocOutOfBlock<const char*>(4u, static_cast<size_t>(list.count));
#endif
    varXString = list.strings;
    LoadBigEndianXStringArray(static_cast<size_t>(list.count));

    if (list.count > 0)
        m_zone.m_script_strings.InitializeForExistingZone(list.strings, static_cast<size_t>(list.count));
}

void ContentLoader::LoadAsset(XAsset& asset, const size_t index)
{
    switch (asset.type)
    {
    case ASSET_TYPE_CLIPMAP:
    {
        Loader_ClipMap loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.clipMap);
        break;
    }
    case ASSET_TYPE_MAP_ENTS:
    {
        Loader_MapEnts loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.mapEnts);
        break;
    }
    case ASSET_TYPE_PATHDATA:
    {
        Loader_PathData loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.pathData);
        break;
    }
    case ASSET_TYPE_GFXWORLD:
    {
        Loader_GfxWorld loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.gfxWorld);
        break;
    }
    case ASSET_TYPE_FXWORLD:
    {
        Loader_FxWorld loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.fxWorld);
        break;
    }
    case ASSET_TYPE_COMWORLD:
    {
        Loader_ComWorld loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.comWorld);
        break;
    }
    case ASSET_TYPE_GLASSWORLD:
    {
        Loader_GlassWorld loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.glassWorld);
        break;
    }
    case ASSET_TYPE_FX:
    {
        Loader_FxEffectDef loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.fx);
        break;
    }
    case ASSET_TYPE_XMODEL:
    {
        Loader_XModel loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.model);
        break;
    }
    case ASSET_TYPE_XMODEL_SURFS:
    {
        Loader_XModelSurfs loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.modelSurfs);
        break;
    }
    case ASSET_TYPE_PHYSCOLLMAP:
    {
        Loader_PhysCollmap loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.physCollmap);
        break;
    }
    case ASSET_TYPE_PHYSPRESET:
    {
        Loader_PhysPreset loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.physPreset);
        break;
    }
    case ASSET_TYPE_XANIMPARTS:
    {
        Loader_XAnimParts loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.parts);
        break;
    }
    case ASSET_TYPE_LOCALIZE_ENTRY:
    {
        Loader_LocalizeEntry loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.localize);
        break;
    }
    case ASSET_TYPE_PIXELSHADER:
    {
        Loader_PixelShader loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.pixelShader);
        break;
    }
    case ASSET_TYPE_TECHNIQUE_SET:
    {
        Loader_TechniqueSet loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.techniqueSet);
        break;
    }
    case ASSET_TYPE_IMAGE:
    {
        Loader_Image loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.image);
        break;
    }
    case ASSET_TYPE_MATERIAL:
    {
        Loader_Material loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.material);
        break;
    }
    case ASSET_TYPE_LIGHT_DEF:
    {
        Loader_LightDef loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.lightDef);
        break;
    }
    case ASSET_TYPE_FONT:
    {
        Loader_Font loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.font);
        break;
    }
    case ASSET_TYPE_TRACER:
    {
        Loader_TracerDef loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.tracerDef);
        break;
    }
    case ASSET_TYPE_SOUND_CURVE:
    {
        Loader_SoundCurve loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.soundCurve);
        break;
    }
    case ASSET_TYPE_SOUND:
    {
        Loader_Sound loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.sound);
        break;
    }
    case ASSET_TYPE_LOADED_SOUND:
    {
        Loader_LoadedSound loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.loadedSound);
        break;
    }
    case ASSET_TYPE_RAWFILE:
    {
        Loader_RawFile loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.rawfile);
        break;
    }
    case ASSET_TYPE_SCRIPTFILE:
    {
        Loader_ScriptFile loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.scriptfile);
        break;
    }
    case ASSET_TYPE_STRINGTABLE:
    {
        Loader_StringTable loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.stringTable);
        break;
    }
    case ASSET_TYPE_LEADERBOARD:
    {
        Loader_LeaderboardDef loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.leaderboardDef);
        break;
    }
    case ASSET_TYPE_IMPACT_FX:
    {
        Loader_FxImpactTable loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.impactFx);
        break;
    }
    case ASSET_TYPE_ADDON_MAP_ENTS:
    {
        Loader_AddonMapEnts loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.addonMapEnts);
        break;
    }
    case ASSET_TYPE_VEHICLE_TRACK:
    {
        Loader_VehicleTrack loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.vehicleTrack);
        break;
    }
    case ASSET_TYPE_SURFACE_FX:
    {
        Loader_SurfaceFxTable loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.surfaceFx);
        break;
    }
    case ASSET_TYPE_WEAPON:
    {
        Loader_Weapon loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.weapon);
        break;
    }
    case ASSET_TYPE_ATTACHMENT:
    {
        Loader_WeaponAttachment loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.attachment);
        break;
    }
    case ASSET_TYPE_SNDDRIVER_GLOBALS:
    {
        Loader_SndDriverGlobals loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.sndDriverGlobals);
        break;
    }
    case ASSET_TYPE_MENULIST:
    {
        Loader_MenuList loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.menuList);
        break;
    }
    case ASSET_TYPE_MENU:
    {
        Loader_menuDef_t loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.menu);
        break;
    }
    case ASSET_TYPE_VEHICLE:
    {
        Loader_Vehicle loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.vehicle);
        break;
    }
    case ASSET_TYPE_STRUCTURED_DATA_DEF:
    {
        Loader_StructuredDataDefSet loader(m_zone, m_stream, m_context);
        loader.Load(&asset.header.structuredDataDefSet);
        break;
    }
    default:
        throw UnsupportedAssetTypeAtIndexException(index, asset.type);
    }
}

void ContentLoader::LoadAssetTable(XAsset* assets, const size_t count)
{
    const auto fill = m_stream.LoadWithFill(sizeof(XAssetWire) * count);
    for (size_t index = 0; index < count; ++index)
    {
        const auto entry = fill.AtOffset(sizeof(XAssetWire) * index);
        entry.Fill(assets[index].type, 0u);
        entry.FillPtr(assets[index].header.data, 4u);
        EndianSwap(assets[index].type);
        EndianSwap(assets[index].header.data);
        m_stream.AddPointerLookup(&assets[index].header.data, entry.BlockBuffer(4u));
    }

    for (size_t index = 0; index < count; ++index)
        LoadAsset(assets[index], index);

    // Every asset a listed asset holds is added to the pools as well; record which ones the list holds, in its order.
    std::unordered_map<const void*, XAssetInfoGeneric*> assetOfData;
    for (auto* asset : m_zone.m_pools)
        assetOfData.emplace(asset->m_ptr, asset);

    m_zone.m_listed_assets.clear();
    m_zone.m_listed_assets.reserve(count);
    for (size_t index = 0; index < count; ++index)
    {
        const auto found = assetOfData.find(assets[index].header.data);
        if (found != assetOfData.end())
            m_zone.m_listed_assets.emplace_back(found->second);
    }
}

void ContentLoader::Load()
{
    XAssetList list{};
    const auto fill = m_stream.LoadWithFill(sizeof(XAssetListWire));
    fill.Fill(list.stringList.count, 0u);
    fill.FillPtr(list.stringList.strings, 4u);
    fill.Fill(list.assetCount, 8u);
    fill.FillPtr(list.assets, 12u);

    EndianSwap(list.stringList.count);
    EndianSwap(list.stringList.strings);
    EndianSwap(list.assetCount);
    EndianSwap(list.assets);

    if (list.assetCount < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_ASSETLIST, "asset count", list.assetCount);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    LoadScriptStrings(list.stringList);

    if (list.assets)
    {
        if (GetZonePointerType(list.assets) != ZonePointerType::FOLLOWING)
            throw InvalidAssetLengthException(
                ASSET_TYPE_ASSETLIST, "asset table pointer class", static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(list.assets)));

        list.assets = m_stream.AllocOutOfBlock<XAsset>(4u, static_cast<size_t>(list.assetCount));
        LoadAssetTable(list.assets, static_cast<size_t>(list.assetCount));
    }

    m_stream.PopBlock();

    // Every streamed-image record must belong to exactly one cached image: the header's
    // count is four per such image, and the game indexes the table by link order.
    if (m_context.m_file_language_context && m_context.m_image_stream_next * 4u != m_context.m_image_stream_count)
        throw InvalidAssetLengthException(ASSET_TYPE_IMAGE, "streamed image record count", static_cast<std::int32_t>(m_context.m_image_stream_count));
}
