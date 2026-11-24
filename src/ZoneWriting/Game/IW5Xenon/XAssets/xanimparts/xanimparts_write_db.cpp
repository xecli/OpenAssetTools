#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

// ============================================================
// XAnimParts — 88-byte wire root with many data arrays
// ============================================================

// Arrays the loader converted to host order go back to the big-endian wire form.
template<typename T> void ContentWriter::WriteBE16Array(const T* values, const size_t count)
{
    static_assert(sizeof(T) == 2u);
    const auto fill = m_stream->WriteWithFill(count * 2u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    for (size_t i = 0; i < count; ++i)
        WriteBE16(d, i * 2u, static_cast<uint16_t>(values[i]));
}

template<typename T> void ContentWriter::WriteBE32Array(const T* values, const size_t count)
{
    static_assert(sizeof(T) == 4u);
    const auto fill = m_stream->WriteWithFill(count * 4u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    for (size_t i = 0; i < count; ++i)
        WriteBE32(d, i * 4u, static_cast<uint32_t>(values[i]));
}

// Shared tail of the dynamic delta forms: the frame-index span follows the frames pointer with no
// source alignment, one byte per index below 256 frames, otherwise big-endian shorts.
void ContentWriter::WriteXAnimDeltaIndices(const void* indices, const size_t count, const bool wide)
{
    if (wide)
        WriteBE16Array(static_cast<const uint16_t*>(indices), count);
    else
        m_stream->Write<uint8_t>(const_cast<uint8_t*>(static_cast<const uint8_t*>(indices)), count);
}

// TU24 delta part (0x821D5E20 for translation, 0x821AB788/0x821AB420 for rotations): a 12-byte root
// of three child pointers, then each present child at alignment four. A child is a 4-byte prefix
// (size, and for translation the small-frame flag) followed by either its constant frame or the
// dynamic form: bounds (translation only), a frames pointer, the index span and an aligned frame
// array. Mirrors Loader_XAnimParts::LoadDeltaPart.
void ContentWriter::WriteXAnimDeltaPart(const XAnimParts& asset, const ZoneOutputOffset slot)
{
    const auto& delta = *asset.deltaPart;
    const bool wide = asset.numframes >= 256u;
    m_stream->Align(4);
    m_stream->MarkFollowing(slot);
    const auto root = m_stream->WriteWithFill(12u);
    std::memset(root.Offset().Offset(), 0, 12u);

    if (const auto* trans = delta.trans)
    {
        m_stream->MarkFollowing(root.Offset().AtOffset(0));
        m_stream->Align(4);
        const auto prefix = m_stream->WriteWithFill(4u);
        auto* p = static_cast<uint8_t*>(prefix.Offset().Offset());
        std::memset(p, 0, 4u);
        WriteBE16(p, 0, trans->size);
        p[2] = trans->smallTrans;
        if (trans->size == 0u)
        {
            const auto frame0 = m_stream->WriteWithFill(12u);
            for (size_t i = 0; i < 3u; ++i)
                WriteBEFloat(frame0.Offset().Offset(), i * 4u, trans->u.frame0.v[i]);
        }
        else
        {
            const auto count = static_cast<size_t>(trans->size) + 1u;
            const auto& frames = trans->u.frames;
            const auto bounds = m_stream->WriteWithFill(28u);
            auto* b = static_cast<uint8_t*>(bounds.Offset().Offset());
            std::memset(b, 0, 28u);
            for (size_t i = 0; i < 3u; ++i)
            {
                WriteBEFloat(b, i * 4u, frames.mins.v[i]);
                WriteBEFloat(b, 12u + i * 4u, frames.size.v[i]);
            }
            const void* data = trans->smallTrans ? static_cast<const void*>(frames.frames._1) : static_cast<const void*>(frames.frames._2);
            if (data)
                m_stream->MarkFollowing(bounds.Offset().AtOffset(24));
            WriteXAnimDeltaIndices(wide ? static_cast<const void*>(frames.indices._2) : frames.indices._1, count, wide);
            if (data && trans->smallTrans)
                m_stream->Write<uint8_t>(reinterpret_cast<uint8_t*>(frames.frames._1), count * 3u);
            else if (data)
            {
                m_stream->Align(4);
                WriteBE16Array(reinterpret_cast<const uint16_t*>(frames.frames._2), count * 3u);
            }
        }
    }

    if (const auto* quat2 = delta.quat2)
    {
        m_stream->MarkFollowing(root.Offset().AtOffset(4));
        m_stream->Align(4);
        const auto prefix = m_stream->WriteWithFill(4u);
        auto* p = static_cast<uint8_t*>(prefix.Offset().Offset());
        std::memset(p, 0, 4u);
        WriteBE16(p, 0, quat2->size);
        if (quat2->size == 0u)
            WriteBE16Array(quat2->u.frame0.value, 2u);
        else
        {
            const auto count = static_cast<size_t>(quat2->size) + 1u;
            const auto pointer = m_stream->WriteWithFill(4u);
            std::memset(pointer.Offset().Offset(), 0, 4u);
            if (quat2->u.frames.frames)
                m_stream->MarkFollowing(pointer.Offset());
            WriteXAnimDeltaIndices(wide ? static_cast<const void*>(quat2->u.frames.indices._2) : quat2->u.frames.indices._1, count, wide);
            if (quat2->u.frames.frames)
            {
                m_stream->Align(4);
                WriteBE16Array(reinterpret_cast<const int16_t*>(quat2->u.frames.frames), count * 2u);
            }
        }
    }

    if (const auto* quat = delta.quat)
    {
        m_stream->MarkFollowing(root.Offset().AtOffset(8));
        m_stream->Align(4);
        const auto prefix = m_stream->WriteWithFill(4u);
        auto* p = static_cast<uint8_t*>(prefix.Offset().Offset());
        std::memset(p, 0, 4u);
        WriteBE16(p, 0, quat->size);
        if (quat->size == 0u)
            WriteBE16Array(quat->u.frame0.value, 4u);
        else
        {
            const auto count = static_cast<size_t>(quat->size) + 1u;
            const auto pointer = m_stream->WriteWithFill(4u);
            std::memset(pointer.Offset().Offset(), 0, 4u);
            if (quat->u.frames.frames)
                m_stream->MarkFollowing(pointer.Offset());
            WriteXAnimDeltaIndices(wide ? static_cast<const void*>(quat->u.frames.indices._2) : quat->u.frames.indices._1, count, wide);
            if (quat->u.frames.frames)
            {
                m_stream->Align(4);
                WriteBE16Array(reinterpret_cast<const int16_t*>(quat->u.frames.frames), count * 4u);
            }
        }
    }
}

void ContentWriter::WriteAsset_XAnimParts(XAnimParts* asset)
{
    const AssetZoneScope zoneScope(*this, asset);
    const auto fill = m_stream->WriteWithFill(XANIMPARTS_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, XANIMPARTS_WIRE_SIZE);
    WriteBE16(d, 4, asset->dataByteCount);
    WriteBE16(d, 6, asset->dataShortCount);
    WriteBE16(d, 8, asset->dataIntCount);
    WriteBE16(d, 10, asset->randomDataByteCount);
    WriteBE16(d, 12, asset->randomDataIntCount);
    WriteBE16(d, 14, asset->numframes);
    d[0x10] = asset->flags;
    std::memcpy(d + 0x11, asset->boneCount, sizeof(asset->boneCount));
    d[0x1D] = asset->notifyCount;
    d[0x1E] = asset->assetType;
    d[0x1F] = asset->isDefault;
    WriteBE32(d, 0x20, asset->randomDataShortCount);
    WriteBE32(d, 0x24, asset->indexCount);
    WriteBEFloat(d, 0x28, asset->framerate);
    WriteBEFloat(d, 0x2C, asset->frequency);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    const auto nameCount = asset->boneCount[XANIM_PART_TYPE_ALL];
    if (asset->names && nameCount > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x30));
        for (uint8_t i = 0; i < nameCount; ++i)
        {
            const auto sfill = m_stream->WriteWithFill(2u);
            auto* sd = static_cast<uint8_t*>(sfill.Offset().Offset());
            WriteBE16(sd, 0, ZoneScriptString(asset->names[i]));
        }
    }
    if (asset->notify && asset->notifyCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x50));
        for (uint8_t i = 0; i < asset->notifyCount; ++i)
        {
            const auto nfill = m_stream->WriteWithFill(8u);
            auto* nd = static_cast<uint8_t*>(nfill.Offset().Offset());
            WriteBE16(nd, 0, ZoneScriptString(asset->notify[i].name));
            WriteBEFloat(nd, 4, asset->notify[i].time);
        }
    }
    if (asset->deltaPart)
        WriteXAnimDeltaPart(*asset, fill.Offset().AtOffset(0x54));
    if (asset->dataByte && asset->dataByteCount > 0)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x34));
        m_stream->Write<unsigned char>(asset->dataByte, asset->dataByteCount);
    }
    if (asset->dataShort && asset->dataShortCount > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x38));
        WriteBE16Array(asset->dataShort, asset->dataShortCount);
    }
    if (asset->dataInt && asset->dataIntCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x3C));
        WriteBE32Array(asset->dataInt, asset->dataIntCount);
    }
    if (asset->randomDataShort && asset->randomDataShortCount > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x40));
        WriteBE16Array(asset->randomDataShort, asset->randomDataShortCount);
    }
    if (asset->randomDataByte && asset->randomDataByteCount > 0)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x44));
        m_stream->Write<unsigned char>(asset->randomDataByte, asset->randomDataByteCount);
    }
    if (asset->randomDataInt && asset->randomDataIntCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x48));
        WriteBE32Array(asset->randomDataInt, asset->randomDataIntCount);
    }
    if (asset->indices.data && asset->indexCount > 0)
    {
        if (asset->numframes < 256)
        {
            m_stream->Align(1);
            m_stream->MarkFollowing(fill.Offset().AtOffset(0x4C));
            m_stream->Write<unsigned char>(static_cast<unsigned char*>(asset->indices.data), asset->indexCount);
        }
        else
        {
            m_stream->Align(2);
            m_stream->MarkFollowing(fill.Offset().AtOffset(0x4C));
            WriteBE16Array(asset->indices._2, asset->indexCount);
        }
    }
    m_stream->PopBlock();
}
