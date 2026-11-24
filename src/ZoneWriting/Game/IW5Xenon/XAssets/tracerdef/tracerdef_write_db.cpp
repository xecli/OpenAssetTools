#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t TRACERDEF_WIRE_SIZE = 112u;
} // namespace

void ContentWriter::WriteAssetPtr_TracerDef(TracerDef* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<TracerDef*>(ResolveZoneAsset(ptr, ASSET_TYPE_TRACER, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_TracerDef(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// TracerDef — 112-byte source + name + Material + scalars
// ============================================================

void ContentWriter::WriteAsset_TracerDef(TracerDef* asset)
{
    // Wire (112 bytes): name, material, drawInterval, speed, beamLength,
    // beamWidth, screwRadius, screwDist, colors[5][4].
    const auto fill = m_stream->WriteWithFill(TRACERDEF_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, TRACERDEF_WIRE_SIZE);
    WriteBE32(d, 8, asset->drawInterval);
    WriteBEFloat(d, 0x0C, asset->speed);
    WriteBEFloat(d, 0x10, asset->beamLength);
    WriteBEFloat(d, 0x14, asset->beamWidth);
    WriteBEFloat(d, 0x18, asset->screwRadius);
    WriteBEFloat(d, 0x1C, asset->screwDist);
    for (size_t c = 0; c < 5; ++c)
        for (size_t v = 0; v < 4; ++v)
            WriteBEFloat(d, 0x20 + (c * 4 + v) * 4, asset->colors[c][v]);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);
    WriteAssetPtr_Material(asset->material, fill.Offset().AtOffset(4));
    m_stream->PopBlock();
}
