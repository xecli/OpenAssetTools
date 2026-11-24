#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;

namespace
{
    constexpr size_t SPEAKERMAP_WIRE_SIZE = 40u;
    constexpr size_t SPEAKERCHANNEL_WIRE_SIZE = 8u;
} // namespace

void ContentWriter::WriteSpeakerMap(SpeakerMap* speakers, ZoneOutputOffset ptrWritten)
{
    if (!speakers)
        return;
    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    if (m_stream->ReusableShouldWrite(speakers, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(speakers);
        m_stream->MarkFollowing(ptrWritten);
        const auto sfill = m_stream->WriteWithFill(SPEAKERMAP_WIRE_SIZE);
        auto* sd = static_cast<uint8_t*>(sfill.Offset().Offset());
        std::memset(sd, 0, SPEAKERMAP_WIRE_SIZE);
        std::memcpy(sd, speakers->opaque00, 4);
        for (int c = 0; c < 4; ++c)
        {
            auto* cd = sd + 8 + c * SPEAKERCHANNEL_WIRE_SIZE;
            cd[0] = speakers->channels[c].count;
            std::memcpy(cd + 1, speakers->channels[c].opaque01, 3);
        }
        if (speakers->name)
        {
            varXString = &speakers->name;
            varXStringWritten = sfill.Offset().AtOffset(4);
            WriteXString(false);
        }
        for (int c = 0; c < 4; ++c)
        {
            if (speakers->channels[c].entries && speakers->channels[c].count > 0)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(sfill.Offset().AtOffset(8 + c * SPEAKERCHANNEL_WIRE_SIZE + 4));
                m_stream->Write<uint8_t>(speakers->channels[c].entries, speakers->channels[c].count * 8u);
            }
        }
    }
    m_stream->PopBlock();
}
