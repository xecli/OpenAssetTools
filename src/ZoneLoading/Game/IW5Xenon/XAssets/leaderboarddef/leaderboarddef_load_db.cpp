#include "leaderboarddef_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

namespace
{
    constexpr size_t LEADERBOARD_DEF_WIRE_SIZE = 32u;
    constexpr size_t LB_COLUMN_DEF_WIRE_SIZE = 40u;

    void EndianSwapLeaderboardDef(IW5::LeaderboardDef& value)
    {
        EndianSwap(value.name);
        EndianSwap(value.id);
        EndianSwap(value.columnCount);
        EndianSwap(value.xpColId);
        EndianSwap(value.prestigeColId);
        EndianSwap(value.columns);
        EndianSwap(value.updateType);
        EndianSwap(value.trackTypes);
    }

    void EndianSwapLbColumnDef(IW5::LbColumnDef& value)
    {
        EndianSwap(value.name);
        EndianSwap(value.id);
        EndianSwap(value.propertyId);
        EndianSwap(value.statName);
        EndianSwap(value.type);
        EndianSwap(value.precision);
        EndianSwap(value.agg);
        EndianSwap(value.uiCalColX);
        EndianSwap(value.uiCalColY);
    }
} // namespace

Loader_LeaderboardDef::Loader_LeaderboardDef(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_LEADERBOARD, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::LeaderboardDef>* Loader_LeaderboardDef::Load(IW5::LeaderboardDef** asset)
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
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_LEADERBOARD, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_LeaderboardDef::LoadInline(IW5::LeaderboardDef** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<IW5::LeaderboardDef>(4u);
    const auto root = m_stream.LoadWithFill(LEADERBOARD_DEF_WIRE_SIZE);
    root.FillPtr(loaded->name, 0u);
    root.Fill(loaded->id, 4u);
    root.Fill(loaded->columnCount, 8u);
    root.Fill(loaded->xpColId, 12u);
    root.Fill(loaded->prestigeColId, 16u);
    root.FillPtr(loaded->columns, 20u);
    root.Fill(loaded->updateType, 24u);
    root.Fill(loaded->trackTypes, 28u);
    EndianSwapLeaderboardDef(*loaded);
    m_stream.AddPointerLookup(&loaded->name, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->columns, root.BlockBuffer(20u));

    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_LEADERBOARD, "LeaderboardDef name pointer", 0);
    if (loaded->columnCount < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_LEADERBOARD, "LeaderboardDef column count", loaded->columnCount);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);

    if (loaded->columns)
    {
        if (GetZonePointerType(loaded->columns) != ZonePointerType::FOLLOWING)
            throw InvalidAssetLengthException(
                ASSET_TYPE_LEADERBOARD, "LeaderboardDef columns pointer class", static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(loaded->columns)));

        const auto count = static_cast<size_t>(loaded->columnCount);
        if (count > std::numeric_limits<size_t>::max() / LB_COLUMN_DEF_WIRE_SIZE)
            throw InvalidAssetLengthException(ASSET_TYPE_LEADERBOARD, "LeaderboardDef column byte count overflow", loaded->columnCount);

        m_stream.Alloc<void>(4u);
        loaded->columns = m_memory.Alloc<IW5::LbColumnDef>(count ? count : 1u);
        const auto columns = m_stream.LoadWithFill(count * LB_COLUMN_DEF_WIRE_SIZE);
        for (size_t index = 0u; index < count; ++index)
        {
            const auto wire = columns.AtOffset(index * LB_COLUMN_DEF_WIRE_SIZE);
            auto& column = loaded->columns[index];
            wire.FillPtr(column.name, 0u);
            wire.Fill(column.id, 4u);
            wire.Fill(column.propertyId, 8u);
            wire.Fill(column.hidden, 12u);
            wire.FillPtr(column.statName, 16u);
            wire.Fill(column.type, 20u);
            wire.Fill(column.precision, 24u);
            wire.Fill(column.agg, 28u);
            wire.Fill(column.uiCalColX, 32u);
            wire.Fill(column.uiCalColY, 36u);
            EndianSwapLbColumnDef(column);
            m_stream.AddPointerLookup(&column.name, wire.BlockBuffer(0u));
            m_stream.AddPointerLookup(&column.statName, wire.BlockBuffer(16u));
        }
        for (size_t index = 0u; index < count; ++index)
        {
            varXString = &loaded->columns[index].name;
            LoadXString(false);
            varXString = &loaded->columns[index].statName;
            LoadXString(false);
        }
    }
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<IW5::LeaderboardDef>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<IW5::LeaderboardDef>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}
