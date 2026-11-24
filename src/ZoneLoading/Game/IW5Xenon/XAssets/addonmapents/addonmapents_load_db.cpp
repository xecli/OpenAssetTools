#include "addonmapents_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/clipmap/clipmap_load_db.h"
#include "Game/IW5Xenon/XAssets/mapents/mapents_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Utils/Endianness.h"

#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

// TU24 routines mirrored here: Load_AddonMapEntsPtr 0x821DA780, Load_AddonMapEnts 0x821DA238,
// MapTriggers 0x821C4880, ClipInfo 0x821D9378, cmodel array 0x821DA0F0.

namespace
{
    template<typename T> T* WirePointer(const StoredPointer& word)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(word.Get()));
    }

    size_t Bytes(const std::uint32_t count, const size_t stride)
    {
        if (count > std::numeric_limits<size_t>::max() / stride)
            throw InvalidAssetLengthException(ASSET_TYPE_ADDON_MAP_ENTS, "AddonMapEnts array length", static_cast<std::int32_t>(count));
        return static_cast<size_t>(count) * stride;
    }
} // namespace

Loader_AddonMapEnts::Loader_AddonMapEnts(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_ADDON_MAP_ENTS, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<AddonMapEnts>* Loader_AddonMapEnts::Load(AddonMapEnts** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto type = GetZonePointerType(*asset);
        if (type == ZonePointerType::FOLLOWING || type == ZonePointerType::INSERT)
        {
            const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            LoadInline(asset);
            if (type == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_ADDON_MAP_ENTS, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_AddonMapEnts::LoadInline(AddonMapEnts** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<AddonMapEnts>(4u);
    *loaded = {};
    const auto root = m_stream.LoadWithFill(ADDON_MAP_ENTS_WIRE_SIZE);
    const auto* wire = static_cast<const std::uint8_t*>(root.BlockBuffer(0u));
    std::memcpy(StoredBytes(loaded->source), wire, ADDON_MAP_ENTS_WIRE_SIZE);
    const auto& s = loaded->source;

    loaded->name = WirePointer<const char>(s.name);
    loaded->entityString = WirePointer<char>(s.entityString);
    const auto entityChars = s.numEntityChars.Get();
    if (entityChars > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
        throw InvalidAssetLengthException(ASSET_TYPE_ADDON_MAP_ENTS, "AddonMapEnts entity character count", -1);
    loaded->numEntityChars = static_cast<std::int32_t>(entityChars);
    loaded->numSubModels = s.numSubModels.Get();
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_ADDON_MAP_ENTS, "AddonMapEnts name pointer", 0);

    m_stream.AddPointerLookup(loaded, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->entityString, root.BlockBuffer(offsetof(AddonMapEntsRecord, entityString)));
    m_stream.AddPointerLookup(&loaded->info, root.BlockBuffer(offsetof(AddonMapEntsRecord, info)));
    m_stream.AddPointerLookup(&loaded->cmodels, root.BlockBuffer(offsetof(AddonMapEntsRecord, cmodels)));
    m_stream.AddPointerLookup(&loaded->models, root.BlockBuffer(offsetof(AddonMapEntsRecord, models)));

    Loader_MapEnts triggerLoader(m_zone, m_stream, m_context);
    triggerLoader.BindTriggerPointers(loaded->trigger, static_cast<const std::uint8_t*>(root.BlockBuffer(offsetof(AddonMapEntsRecord, trigger))));

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);

    // The game loads the entity string, cmodels and brush models whenever their pointer is
    // non-null; only the ClipInfo pointer distinguishes inline data from a reference.
    if (loaded->entityString)
    {
        loaded->entityString = m_stream.Alloc<char>(1u);
        m_stream.Load(loaded->entityString, static_cast<size_t>(loaded->numEntityChars));
        m_stream.AddPointerLookup(&loaded->entityString, loaded->entityString);
    }

    triggerLoader.LoadTriggers(loaded->trigger, StoredBytes(s.trigger));

    // One ClipMap loader instance covers info and cmodels so brush sides can resolve planes
    // loaded earlier in the same asset.
    Loader_ClipMap clipLoader(m_zone, m_stream, m_context);
    clipLoader.LoadClipInfoInBlock(loaded->info, s.info.Get());

    if (s.cmodels.Get())
    {
        loaded->cmodels = clipLoader.LoadModelsInBlock(loaded->numSubModels);
    }

    if (s.models.Get())
    {
        loaded->models = m_stream.Alloc<std::uint8_t>(4u);
        m_stream.Load(loaded->models, Bytes(loaded->numSubModels, GFX_BRUSH_MODEL_WIRE_SIZE));
        m_stream.AddPointerLookup(&loaded->models, loaded->models);
    }
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<AddonMapEnts>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<AddonMapEnts>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}
