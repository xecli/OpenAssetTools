#include "structureddatadef_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"

#include <cassert>
#include <cstring>

using namespace IW5Xenon;
using namespace IW5;

Loader_StructuredDataDefSet::Loader_StructuredDataDefSet(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_STRUCTURED_DATA_DEF, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<StructuredDataDefSet>* Loader_StructuredDataDefSet::Load(StructuredDataDefSet** asset)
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
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_STRUCTURED_DATA_DEF, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_StructuredDataDefSet::LoadInline(StructuredDataDefSet** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<StructuredDataDefSet>(4u);
    LoadStructuredDataDefSet(*loaded);

    auto* copy = m_memory.Alloc<StructuredDataDefSet>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<StructuredDataDefSet>*>(LinkAsset(copy->name ? copy->name : "", copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}

void Loader_StructuredDataDefSet::LoadStructuredDataDefSet(StructuredDataDefSet& set)
{
    const auto fill = m_stream.LoadWithFill(12u);
    fill.FillPtr(set.name, 0u);
    fill.Fill(set.defCount, 4u);
    fill.FillPtr(set.defs, 8u);
    EndianSwap(set.name);
    EndianSwap(set.defCount);
    EndianSwap(set.defs);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);

    varXString = &set.name;
    LoadXString(false);

    if (set.defs)
    {
        const auto count = static_cast<size_t>(set.defCount);
        set.defs = m_stream.AllocOutOfBlock<StructuredDataDef>(4u, count);

        const auto defsFill = m_stream.LoadWithFill(52u * count);
        for (size_t i = 0; i < count; ++i)
        {
            const auto off = i * 52u;
            auto& def = set.defs[i];
            defsFill.Fill(def.version, off + 0u);
            defsFill.Fill(def.formatChecksum, off + 4u);
            defsFill.Fill(def.enumCount, off + 8u);
            defsFill.FillPtr(def.enums, off + 12u);
            defsFill.Fill(def.structCount, off + 16u);
            defsFill.FillPtr(def.structs, off + 20u);
            defsFill.Fill(def.indexedArrayCount, off + 24u);
            defsFill.FillPtr(def.indexedArrays, off + 28u);
            defsFill.Fill(def.enumedArrayCount, off + 32u);
            defsFill.FillPtr(def.enumedArrays, off + 36u);
            defsFill.Fill(def.rootType, off + 40u);
            defsFill.Fill(def.size, off + 48u);
            EndianSwap(def.version);
            EndianSwap(def.formatChecksum);
            EndianSwap(def.enumCount);
            EndianSwap(def.enums);
            EndianSwap(def.structCount);
            EndianSwap(def.structs);
            EndianSwap(def.indexedArrayCount);
            EndianSwap(def.indexedArrays);
            EndianSwap(def.enumedArrayCount);
            EndianSwap(def.enumedArrays);
            EndianSwap(def.rootType.type);
            EndianSwap(def.rootType.u.stringDataLength);
            EndianSwap(def.size);
        }

        for (size_t i = 0; i < count; ++i)
            LoadStructuredDataDef(set.defs[i]);
    }

    m_stream.PopBlock();
}

void Loader_StructuredDataDefSet::LoadStructuredDataDef(StructuredDataDef& def)
{
    if (def.enums)
    {
        const auto count = static_cast<size_t>(def.enumCount);
        def.enums = m_stream.AllocOutOfBlock<StructuredDataEnum>(4u, count);

        const auto fill = m_stream.LoadWithFill(12u * count);
        for (size_t i = 0; i < count; ++i)
        {
            const auto off = i * 12u;
            fill.Fill(def.enums[i].entryCount, off + 0u);
            fill.Fill(def.enums[i].reservedEntryCount, off + 4u);
            fill.FillPtr(def.enums[i].entries, off + 8u);
            EndianSwap(def.enums[i].entryCount);
            EndianSwap(def.enums[i].reservedEntryCount);
            EndianSwap(def.enums[i].entries);
        }

        for (size_t i = 0; i < count; ++i)
            LoadStructuredDataEnum(def.enums[i]);
    }

    if (def.structs)
    {
        const auto count = static_cast<size_t>(def.structCount);
        def.structs = m_stream.AllocOutOfBlock<StructuredDataStruct>(4u, count);

        const auto fill = m_stream.LoadWithFill(16u * count);
        for (size_t i = 0; i < count; ++i)
        {
            const auto off = i * 16u;
            fill.Fill(def.structs[i].propertyCount, off + 0u);
            fill.FillPtr(def.structs[i].properties, off + 4u);
            fill.Fill(def.structs[i].size, off + 8u);
            fill.Fill(def.structs[i].bitOffset, off + 12u);
            EndianSwap(def.structs[i].propertyCount);
            EndianSwap(def.structs[i].properties);
            EndianSwap(def.structs[i].size);
            EndianSwap(def.structs[i].bitOffset);
        }

        for (size_t i = 0; i < count; ++i)
            LoadStructuredDataStruct(def.structs[i]);
    }

    if (def.indexedArrays)
    {
        const auto count = static_cast<size_t>(def.indexedArrayCount);
        def.indexedArrays = m_stream.AllocOutOfBlock<StructuredDataIndexedArray>(4u, count);
        const auto fill = m_stream.LoadWithFill(16u * count);
        for (size_t i = 0; i < count; ++i)
        {
            const auto off = i * 16u;
            fill.Fill(def.indexedArrays[i].arraySize, off + 0u);
            fill.Fill(def.indexedArrays[i].elementType, off + 4u);
            fill.Fill(def.indexedArrays[i].elementSize, off + 12u);
            EndianSwap(def.indexedArrays[i].arraySize);
            EndianSwap(def.indexedArrays[i].elementType.type);
            EndianSwap(def.indexedArrays[i].elementType.u.stringDataLength);
            EndianSwap(def.indexedArrays[i].elementSize);
        }
    }

    if (def.enumedArrays)
    {
        const auto count = static_cast<size_t>(def.enumedArrayCount);
        def.enumedArrays = m_stream.AllocOutOfBlock<StructuredDataEnumedArray>(4u, count);
        const auto fill = m_stream.LoadWithFill(16u * count);
        for (size_t i = 0; i < count; ++i)
        {
            const auto off = i * 16u;
            fill.Fill(def.enumedArrays[i].enumIndex, off + 0u);
            fill.Fill(def.enumedArrays[i].elementType, off + 4u);
            fill.Fill(def.enumedArrays[i].elementSize, off + 12u);
            EndianSwap(def.enumedArrays[i].enumIndex);
            EndianSwap(def.enumedArrays[i].elementType.type);
            EndianSwap(def.enumedArrays[i].elementType.u.stringDataLength);
            EndianSwap(def.enumedArrays[i].elementSize);
        }
    }
}

void Loader_StructuredDataDefSet::LoadStructuredDataEnum(StructuredDataEnum& e)
{
    if (e.entries)
    {
        const auto count = static_cast<size_t>(e.entryCount);
        e.entries = m_stream.AllocOutOfBlock<StructuredDataEnumEntry>(4u, count);

        const auto fill = m_stream.LoadWithFill(8u * count);
        for (size_t i = 0; i < count; ++i)
        {
            const auto off = i * 8u;
            fill.FillPtr(e.entries[i].string, off + 0u);
            fill.Fill(e.entries[i].index, off + 4u);
            EndianSwap(e.entries[i].string);
            EndianSwap(e.entries[i].index);
        }

        for (size_t i = 0; i < count; ++i)
        {
            varXString = &e.entries[i].string;
            LoadXString(false);
        }
    }
}

void Loader_StructuredDataDefSet::LoadStructuredDataStruct(StructuredDataStruct& s)
{
    if (s.properties)
    {
        const auto count = static_cast<size_t>(s.propertyCount);
        s.properties = m_stream.AllocOutOfBlock<StructuredDataStructProperty>(4u, count);

        const auto fill = m_stream.LoadWithFill(20u * count);
        for (size_t i = 0; i < count; ++i)
        {
            const auto off = i * 20u;
            fill.FillPtr(s.properties[i].name, off + 0u);
            fill.Fill(s.properties[i].type, off + 4u);
            fill.Fill(s.properties[i].offset, off + 12u);
            fill.Fill(s.properties[i].validation, off + 16u);
            EndianSwap(s.properties[i].name);
            EndianSwap(s.properties[i].type.type);
            EndianSwap(s.properties[i].type.u.stringDataLength);
            EndianSwap(s.properties[i].offset);
            EndianSwap(s.properties[i].validation);
        }

        for (size_t i = 0; i < count; ++i)
        {
            varXString = &s.properties[i].name;
            LoadXString(false);
        }
    }
}
