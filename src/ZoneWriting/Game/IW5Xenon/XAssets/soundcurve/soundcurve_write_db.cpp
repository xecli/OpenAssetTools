#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstddef>
#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t SOUNDCURVE_WIRE_SIZE = 136u;
} // namespace

void ContentWriter::WriteAssetPtr_SoundCurve(SoundCurve* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<SoundCurve*>(ResolveZoneAsset(ptr, ASSET_TYPE_SOUND_CURVE, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_SoundCurve(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// SoundCurve — name, knot count and sixteen knots
// ============================================================

void ContentWriter::WriteAsset_SoundCurve(SoundCurve* asset)
{
    const auto fill = m_stream->WriteWithFill(SOUNDCURVE_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, SOUNDCURVE_WIRE_SIZE);
    WriteBE16(d, offsetof(SoundCurveWire, knotCount), asset->knotCount);
    std::memcpy(d + offsetof(SoundCurveWire, pad06), asset->pad06, sizeof(asset->pad06));
    for (auto i = 0u; i < SOUND_CURVE_MAX_KNOTS; ++i)
    {
        WriteBEFloatBits(d, offsetof(SoundCurveWire, knots) + i * 8u, asset->knots[i][0]);
        WriteBEFloatBits(d, offsetof(SoundCurveWire, knots) + i * 8u + 4u, asset->knots[i][1]);
    }

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);
    m_stream->PopBlock();
}
