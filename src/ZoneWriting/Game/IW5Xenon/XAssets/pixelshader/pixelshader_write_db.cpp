#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAssetPtr_PixelShader(PixelShader* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<PixelShader*>(ResolveZoneAsset(ptr, ASSET_TYPE_PIXELSHADER, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_PixelShader(ptr);
    }
    m_stream->PopBlock();
}

void ContentWriter::WriteInlinePixelShader(PixelShader* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_PixelShader(ptr);
    }
}

// ============================================================
// PixelShader — name + cached/physical shader programs
// ============================================================

void ContentWriter::WriteAsset_PixelShader(PixelShader* asset)
{
    const auto fill = m_stream->WriteWithFill(16u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, 16u);
    WriteBE16(d, 12, asset->program.cachedBytes);
    WriteBE16(d, 14, asset->program.physicalBytes);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->program.physicalProgram && asset->program.physicalBytes > 0)
    {
        m_stream->PushBlock(XFILE_BLOCK_PHYSICAL);
        m_stream->Align(32);
        m_stream->MarkFollowing(fill.Offset().AtOffset(8));
        m_stream->Write<uint8_t>(asset->program.physicalProgram, asset->program.physicalBytes);
        m_stream->PopBlock();
    }
    if (asset->program.cachedProgram && asset->program.cachedBytes > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        m_stream->Write<uint8_t>(asset->program.cachedProgram, asset->program.cachedBytes);
    }
    m_stream->PopBlock();
}
