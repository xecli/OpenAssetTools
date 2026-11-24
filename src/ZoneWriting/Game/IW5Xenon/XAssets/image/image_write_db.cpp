#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Writing/WritingException.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t IMAGE_WIRE_SIZE = 0x70u;
} // namespace

void ContentWriter::WriteAssetPtr_Image(Image* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<Image*>(ResolveZoneAsset(ptr, ASSET_TYPE_IMAGE, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_Image(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// Image — 0x70-byte wire root with pixels and name
// ============================================================

void ContentWriter::WriteAsset_Image(Image* asset)
{
    // TU24 gives every linked image with GfxImage::cached (+0x47) set, except names starting
    // with ',', the next four streamed-image records in link order (0x821F2748). The header
    // table is written from these images in this (write = reload) order.
    const auto takesRecords = asset->opaque40To47[7] != 0u && !(asset->name && asset->name[0] == ',');
    if (takesRecords != (asset->streamFileNames != nullptr))
        throw WritingException(std::string(takesRecords ? "IW5 Xenon cached image has no streamed-image records: "
                                                        : "IW5 Xenon image has streamed-image records but is not cached: ")
                               + (asset->name ? asset->name : "?"));
    if (takesRecords)
        m_streamed_images.push_back(asset);
    const auto fill = m_stream->WriteWithFill(IMAGE_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, IMAGE_WIRE_SIZE);
    std::memcpy(d, asset->opaque00To38, 0x39);
    d[0x39] = asset->selectorBytePlus39;
    std::memcpy(d + 0x3A, asset->opaque3ATo3B, 2);
    WriteBE32(d, 0x3C, asset->byteCountPlus3C);
    std::memcpy(d + 0x40, asset->opaque40To47, 8);
    std::memcpy(d + 0x4C, asset->opaque4CTo6B, 0x20);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset().AtOffset(0x6C);
    WriteXString(false);
    if (asset->pixels && asset->byteCountPlus3C > 0)
    {
        const auto block = asset->selectorBytePlus39 == 11u ? XFILE_BLOCK_RUNTIME : XFILE_BLOCK_PHYSICAL;
        m_stream->PushBlock(block);
        m_stream->Align(4096);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x48));
        // RUNTIME pixels (selector 11, e.g. water setup images) carry no file bytes; the
        // loader only reserves them, so only the block position advances.
        if (block == XFILE_BLOCK_RUNTIME)
            m_stream->IncBlockPos(asset->byteCountPlus3C);
        else
            m_stream->Write<uint8_t>(asset->pixels, asset->byteCountPlus3C);
        m_stream->PopBlock();
    }
    m_stream->PopBlock();
}
