#include "stringtable_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

Loader_StringTable::Loader_StringTable(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_STRINGTABLE, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::StringTable>* Loader_StringTable::Load(IW5::StringTable** asset)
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
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_STRINGTABLE, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_StringTable::LoadInline(IW5::StringTable** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<IW5::StringTable>(4u);
    const auto root = m_stream.LoadWithFill(sizeof(StringTableWire));
    root.FillPtr(loaded->name, 0u);
    root.Fill(loaded->columnCount, 4u);
    root.Fill(loaded->rowCount, 8u);
    root.FillPtr(loaded->values, 12u);
    EndianSwapStringTable(*loaded);
    m_stream.AddPointerLookup(&loaded->name, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->values, root.BlockBuffer(12u));

    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_STRINGTABLE, "StringTable name pointer", 0);
    if (loaded->columnCount < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_STRINGTABLE, "StringTable column count", loaded->columnCount);
    if (loaded->rowCount < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_STRINGTABLE, "StringTable row count", loaded->rowCount);

    const auto columns = static_cast<size_t>(loaded->columnCount);
    const auto rows = static_cast<size_t>(loaded->rowCount);
    if (columns && rows > std::numeric_limits<size_t>::max() / columns)
        throw InvalidAssetLengthException(ASSET_TYPE_STRINGTABLE, "StringTable cell count overflow", loaded->rowCount);
    const auto cellCount = columns * rows;
    if (cellCount > std::numeric_limits<size_t>::max() / sizeof(StringTableCellWire))
        throw InvalidAssetLengthException(ASSET_TYPE_STRINGTABLE, "StringTable cell byte count overflow", loaded->rowCount);
    if (cellCount > std::numeric_limits<size_t>::max() / sizeof(IW5::StringTableCell))
        throw InvalidAssetLengthException(ASSET_TYPE_STRINGTABLE, "StringTable destination cell byte count overflow", loaded->rowCount);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);

    if (loaded->values)
    {
        if (GetZonePointerType(loaded->values) != ZonePointerType::FOLLOWING)
            throw InvalidAssetLengthException(
                ASSET_TYPE_STRINGTABLE, "StringTable values pointer class", static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(loaded->values)));

        // The retail helper aligns its destination array, but traversal shows
        // that this never inserts source bytes before the wire cells.
        m_stream.Alloc<void>(4u);
        loaded->values = m_memory.Alloc<IW5::StringTableCell>(cellCount ? cellCount : 1u);
        const auto cells = m_stream.LoadWithFill(cellCount * sizeof(StringTableCellWire));
        for (size_t index = 0u; index < cellCount; ++index)
        {
            const auto wire = cells.AtOffset(index * sizeof(StringTableCellWire));
            wire.FillPtr(loaded->values[index].string, 0u);
            wire.Fill(loaded->values[index].hash, 4u);
            EndianSwapStringTableCell(loaded->values[index]);
            m_stream.AddPointerLookup(&loaded->values[index].string, wire.BlockBuffer(0u));
        }
        for (size_t index = 0u; index < cellCount; ++index)
        {
            varXString = &loaded->values[index].string;
            LoadXString(false);
        }
    }
    else if (cellCount)
        throw InvalidAssetLengthException(ASSET_TYPE_STRINGTABLE, "StringTable null values pointer", static_cast<std::int32_t>(cellCount));
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<IW5::StringTable>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<IW5::StringTable>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}
