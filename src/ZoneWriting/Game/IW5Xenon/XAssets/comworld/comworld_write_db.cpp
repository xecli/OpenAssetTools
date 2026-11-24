#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>
#include <vector>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t COMWORLD_WIRE_SIZE = 16u;
} // namespace

// ============================================================
// ComWorld — 16-byte wire root + primaryLights array
// ============================================================

void ContentWriter::WriteAsset_ComWorld(ComWorld* asset)
{
    const auto fill = m_stream->WriteWithFill(COMWORLD_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, asset->source, COMWORLD_WIRE_SIZE);
    ZeroPtrs(d, {0, 12});

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->primaryLights && asset->primaryLightCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(12));
        std::vector<ZoneOutputOffset> lightOffsets;
        lightOffsets.reserve(asset->primaryLightCount);
        for (size_t i = 0; i < asset->primaryLightCount; ++i)
        {
            const auto& light = asset->primaryLights[i];
            const auto lfill = m_stream->WriteWithFill(80u);
            auto* ld = static_cast<uint8_t*>(lfill.Offset().Offset());
            std::memcpy(ld, light.source, 80u);
            ZeroPtrs(ld, {76});
            lightOffsets.push_back(lfill.Offset());
        }
        for (size_t i = 0; i < asset->primaryLightCount; ++i)
        {
            varXString = &asset->primaryLights[i].definitionName;
            varXStringWritten = lightOffsets[i].AtOffset(76);
            WriteXString(false);
        }
    }
    m_stream->PopBlock();
}
