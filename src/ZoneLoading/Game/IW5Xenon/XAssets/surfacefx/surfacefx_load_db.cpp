#include "surfacefx_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/fx/fx_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr size_t SURFACE_FX_TABLE_WIRE_SIZE = 8u;
    constexpr size_t SURFACE_FX_TABLE_COUNT = 6u;
    constexpr size_t SURFACE_FX_ENTRY_POINTER_COUNT = static_cast<size_t>(IW5::SURF_TYPE_COUNT);
    constexpr size_t SURFACE_FX_ENTRY_WIRE_SIZE = SURFACE_FX_ENTRY_POINTER_COUNT * 4u;
} // namespace

Loader_SurfaceFxTable::Loader_SurfaceFxTable(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_SURFACE_FX, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<SurfaceFxTable>* Loader_SurfaceFxTable::Load(SurfaceFxTable** asset)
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
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_SURFACE_FX, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_SurfaceFxTable::LoadInline(SurfaceFxTable** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<SurfaceFxTable>(4u);
    const auto root = m_stream.LoadWithFill(SURFACE_FX_TABLE_WIRE_SIZE);
    root.FillPtr(loaded->name, 0u);
    root.FillPtr(loaded->table, 4u);
    EndianSwap(loaded->name);
    EndianSwap(loaded->table);
    m_stream.AddPointerLookup(&loaded->name, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->table, root.BlockBuffer(4u));

    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_SURFACE_FX, "SurfaceFxTable name pointer", 0);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);

    std::vector<XAssetInfoGeneric*> dependencies;
    if (loaded->table)
    {
        if (GetZonePointerType(loaded->table) != ZonePointerType::FOLLOWING)
            throw InvalidAssetLengthException(
                ASSET_TYPE_SURFACE_FX, "SurfaceFxTable table pointer class", static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(loaded->table)));

        m_stream.Alloc<void>(4u);
        loaded->table = m_memory.Alloc<SurfaceFxEntry>(SURFACE_FX_TABLE_COUNT);
        const auto entries = m_stream.LoadWithFill(SURFACE_FX_TABLE_COUNT * SURFACE_FX_ENTRY_WIRE_SIZE);
        for (size_t entryIndex = 0u; entryIndex < SURFACE_FX_TABLE_COUNT; ++entryIndex)
        {
            for (size_t pointerIndex = 0u; pointerIndex < SURFACE_FX_ENTRY_POINTER_COUNT; ++pointerIndex)
            {
                const auto wire = entries.AtOffset(entryIndex * SURFACE_FX_ENTRY_WIRE_SIZE + pointerIndex * 4u);
                auto& slot = loaded->table[entryIndex].surfaceEffect[pointerIndex];
                wire.FillPtr(slot, 0u);
                EndianSwap(slot);
                m_stream.AddPointerLookup(&slot, wire.BlockBuffer(0u));
            }
        }

        // Child effects follow the whole table in entry/pointer order.
        for (size_t entryIndex = 0u; entryIndex < SURFACE_FX_TABLE_COUNT; ++entryIndex)
        {
            for (size_t pointerIndex = 0u; pointerIndex < SURFACE_FX_ENTRY_POINTER_COUNT; ++pointerIndex)
            {
                auto& slot = loaded->table[entryIndex].surfaceEffect[pointerIndex];
                if (!slot)
                    continue;

                Loader_FxEffectDef effectLoader(m_zone, m_stream, m_context);
                auto* effectInfo = effectLoader.Load(&slot);
                if (effectInfo && std::find(dependencies.begin(), dependencies.end(), effectInfo) == dependencies.end())
                    dependencies.push_back(effectInfo);
            }
        }
    }
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<SurfaceFxTable>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<SurfaceFxTable>*>(LinkAsset(copy->name, copy, std::move(dependencies), {}, {}));
    *asset = m_asset_info->Asset();
}
