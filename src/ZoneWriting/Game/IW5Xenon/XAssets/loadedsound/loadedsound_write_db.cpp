#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Utils/Endianness.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t LOADEDSOUND_WIRE_SIZE = 160u;
} // namespace

void ContentWriter::WriteAssetPtr_LoadedSound(LoadedSound* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<LoadedSound*>(ResolveZoneAsset(ptr, ASSET_TYPE_LOADED_SOUND, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_LoadedSound(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// LoadedSound — complex wire layout with payload, marker, words
// ============================================================

void ContentWriter::WriteAsset_LoadedSound(LoadedSound* asset)
{
    const auto fill = m_stream->WriteWithFill(LOADEDSOUND_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, LOADEDSOUND_WIRE_SIZE);
    std::memcpy(d + 0x0C, asset->opaque0C, 76);
    std::memcpy(d + 0x5C, asset->opaque5C, 60);
    WriteBE32(d, 8, asset->payloadSize);
    WriteBE32(d, 0x98, asset->wordCount98);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->payload && asset->payloadSize > 0)
    {
        m_stream->PushBlock(XFILE_BLOCK_LARGE);
        m_stream->Align(2048);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        m_stream->Write<uint8_t>(asset->payload, asset->payloadSize);
        m_stream->PopBlock();
    }
    if (asset->marker)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x58));
        m_stream->Write<uint8_t>(asset->marker, 1);
    }
    if (asset->words9C && asset->wordCount98 > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x9C));
        for (size_t i = 0; i < asset->wordCount98; ++i)
        {
            uint32_t be = endianness::ToBigEndian(asset->words9C[i]);
            m_stream->Write(&be);
        }
    }
    m_stream->PopBlock();
}
