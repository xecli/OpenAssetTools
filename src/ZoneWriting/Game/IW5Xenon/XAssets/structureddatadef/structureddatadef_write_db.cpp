#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteStructuredDataEnum(IW5::StructuredDataEnum& e)
{
    if (e.entries)
    {
        const auto count = static_cast<size_t>(e.entryCount);
        m_stream->Align(4);
        const size_t totalBytes = count * 8u;
        const auto fill = m_stream->WriteWithFill(totalBytes);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t off = i * 8u;
            std::memset(d + off, 0, 8u);
            WriteBE16(d, off + 4, e.entries[i].index); // unsigned short, then two bytes of padding
        }
        for (size_t i = 0; i < count; ++i)
        {
            varXString = &e.entries[i].string;
            varXStringWritten = fill.Offset().AtOffset(i * 8u);
            WriteXString(false);
        }
    }
}

void ContentWriter::WriteStructuredDataStruct(IW5::StructuredDataStruct& s)
{
    if (s.properties)
    {
        const auto count = static_cast<size_t>(s.propertyCount);
        m_stream->Align(4);
        const size_t totalBytes = count * 20u;
        const auto fill = m_stream->WriteWithFill(totalBytes);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t off = i * 20u;
            std::memset(d + off, 0, 20u);
            WriteBE32(d, off + 4, static_cast<uint32_t>(s.properties[i].type.type));
            WriteBE32S(d, off + 8, s.properties[i].type.u.stringDataLength);
            WriteBE32S(d, off + 12, s.properties[i].offset);
            WriteBE32S(d, off + 16, s.properties[i].validation);
        }
        for (size_t i = 0; i < count; ++i)
        {
            varXString = &s.properties[i].name;
            varXStringWritten = fill.Offset().AtOffset(i * 20u);
            WriteXString(false);
        }
    }
}

void ContentWriter::WriteStructuredDataDef(IW5::StructuredDataDef& def)
{
    if (def.enums)
    {
        const auto count = static_cast<size_t>(def.enumCount);
        m_stream->Align(4);
        const size_t totalBytes = count * 12u;
        const auto enumsFill = m_stream->WriteWithFill(totalBytes);
        auto* d = static_cast<uint8_t*>(enumsFill.Offset().Offset());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t off = i * 12u;
            WriteBE32S(d, off + 0, def.enums[i].entryCount);
            WriteBE32S(d, off + 4, def.enums[i].reservedEntryCount);
            std::memset(d + off + 8, 0, 4u);
        }
        for (size_t i = 0; i < count; ++i)
        {
            m_stream->MarkFollowing(enumsFill.Offset().AtOffset(i * 12u + 8u));
            WriteStructuredDataEnum(def.enums[i]);
        }
    }

    if (def.structs)
    {
        const auto count = static_cast<size_t>(def.structCount);
        m_stream->Align(4);
        const size_t totalBytes = count * 16u;
        const auto structsFill = m_stream->WriteWithFill(totalBytes);
        auto* d = static_cast<uint8_t*>(structsFill.Offset().Offset());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t off = i * 16u;
            WriteBE32S(d, off + 0, def.structs[i].propertyCount);
            std::memset(d + off + 4, 0, 4u);
            WriteBE32S(d, off + 8, def.structs[i].size);
            WriteBE32S(d, off + 12, def.structs[i].bitOffset);
        }
        for (size_t i = 0; i < count; ++i)
        {
            m_stream->MarkFollowing(structsFill.Offset().AtOffset(i * 16u + 4u));
            WriteStructuredDataStruct(def.structs[i]);
        }
    }

    if (def.indexedArrays)
    {
        const auto count = static_cast<size_t>(def.indexedArrayCount);
        m_stream->Align(4);
        const auto fill = m_stream->WriteWithFill(count * 16u);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t off = i * 16u;
            WriteBE32S(d, off + 0, def.indexedArrays[i].arraySize);
            WriteBE32(d, off + 4, static_cast<uint32_t>(def.indexedArrays[i].elementType.type));
            WriteBE32S(d, off + 8, def.indexedArrays[i].elementType.u.stringDataLength);
            WriteBE32S(d, off + 12, def.indexedArrays[i].elementSize);
        }
    }

    if (def.enumedArrays)
    {
        const auto count = static_cast<size_t>(def.enumedArrayCount);
        m_stream->Align(4);
        const auto fill = m_stream->WriteWithFill(count * 16u);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t off = i * 16u;
            WriteBE32S(d, off + 0, def.enumedArrays[i].enumIndex);
            WriteBE32(d, off + 4, static_cast<uint32_t>(def.enumedArrays[i].elementType.type));
            WriteBE32S(d, off + 8, def.enumedArrays[i].elementType.u.stringDataLength);
            WriteBE32S(d, off + 12, def.enumedArrays[i].elementSize);
        }
    }
}

void ContentWriter::WriteAsset_StructuredDataDefSet(IW5::StructuredDataDefSet* asset)
{
    constexpr size_t SET_WIRE = 12u;
    const auto fill = m_stream->WriteWithFill(SET_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, SET_WIRE);
    WriteBE32(d, 4, static_cast<uint32_t>(asset->defCount));

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->defs && asset->defCount > 0)
    {
        const auto count = static_cast<size_t>(asset->defCount);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(8));
        const size_t defBytes = count * 52u;
        const auto defsFill = m_stream->WriteWithFill(defBytes);
        auto* dd = static_cast<uint8_t*>(defsFill.Offset().Offset());
        for (size_t i = 0; i < count; ++i)
        {
            const size_t off = i * 52u;
            auto& def = asset->defs[i];
            WriteBE32S(dd, off + 0, def.version);
            WriteBE32(dd, off + 4, def.formatChecksum);
            WriteBE32S(dd, off + 8, def.enumCount);
            std::memset(dd + off + 12, 0, 4u);
            WriteBE32S(dd, off + 16, def.structCount);
            std::memset(dd + off + 20, 0, 4u);
            WriteBE32S(dd, off + 24, def.indexedArrayCount);
            std::memset(dd + off + 28, 0, 4u);
            WriteBE32S(dd, off + 32, def.enumedArrayCount);
            std::memset(dd + off + 36, 0, 4u);
            WriteBE32(dd, off + 40, static_cast<uint32_t>(def.rootType.type));
            WriteBE32S(dd, off + 44, def.rootType.u.stringDataLength);
            WriteBE32S(dd, off + 48, def.size);
        }
        for (size_t i = 0; i < count; ++i)
        {
            auto& def = asset->defs[i];
            if (def.enums)
                m_stream->MarkFollowing(defsFill.Offset().AtOffset(i * 52u + 12u));
            if (def.structs)
                m_stream->MarkFollowing(defsFill.Offset().AtOffset(i * 52u + 20u));
            if (def.indexedArrays)
                m_stream->MarkFollowing(defsFill.Offset().AtOffset(i * 52u + 28u));
            if (def.enumedArrays)
                m_stream->MarkFollowing(defsFill.Offset().AtOffset(i * 52u + 36u));
            WriteStructuredDataDef(def);
        }
    }
    m_stream->PopBlock();
}
