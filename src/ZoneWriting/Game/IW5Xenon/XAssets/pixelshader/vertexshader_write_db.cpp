#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAssetPtr_VertexShader(VertexShader* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        const auto fill = m_stream->WriteWithFill(16u);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        std::memset(d, 0, 16u);
        WriteBE16(d, 12, ptr->program.cachedBytes);
        WriteBE16(d, 14, ptr->program.physicalBytes);
        m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
        varXString = &ptr->name;
        varXStringWritten = fill.Offset();
        WriteXString(false);
        if (ptr->program.physicalProgram && ptr->program.physicalBytes > 0)
        {
            m_stream->PushBlock(XFILE_BLOCK_PHYSICAL);
            m_stream->Align(32);
            m_stream->MarkFollowing(fill.Offset().AtOffset(8));
            m_stream->Write<uint8_t>(ptr->program.physicalProgram, ptr->program.physicalBytes);
            m_stream->PopBlock();
        }
        if (ptr->program.cachedProgram && ptr->program.cachedBytes > 0)
        {
            m_stream->Align(4);
            m_stream->MarkFollowing(fill.Offset().AtOffset(4));
            m_stream->Write<uint8_t>(ptr->program.cachedProgram, ptr->program.cachedBytes);
        }
        m_stream->PopBlock();
    }
    m_stream->PopBlock();
}

void ContentWriter::WriteInlineVertexShader(VertexShader* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        const auto fill = m_stream->WriteWithFill(16u);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        std::memset(d, 0, 16u);
        WriteBE16(d, 12, ptr->program.cachedBytes);
        WriteBE16(d, 14, ptr->program.physicalBytes);
        varXString = &ptr->name;
        varXStringWritten = fill.Offset();
        WriteXString(false);
        if (ptr->program.physicalProgram && ptr->program.physicalBytes > 0)
        {
            m_stream->PushBlock(XFILE_BLOCK_PHYSICAL);
            m_stream->Align(32);
            m_stream->MarkFollowing(fill.Offset().AtOffset(8));
            m_stream->Write<uint8_t>(ptr->program.physicalProgram, ptr->program.physicalBytes);
            m_stream->PopBlock();
        }
        if (ptr->program.cachedProgram && ptr->program.cachedBytes > 0)
        {
            m_stream->Align(4);
            m_stream->MarkFollowing(fill.Offset().AtOffset(4));
            m_stream->Write<uint8_t>(ptr->program.cachedProgram, ptr->program.cachedBytes);
        }
    }
}
