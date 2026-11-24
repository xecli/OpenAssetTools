#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAssetPtr_PhysPreset(IW5::PhysPreset* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<IW5::PhysPreset*>(ResolveZoneAsset(ptr, ASSET_TYPE_PHYSPRESET, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_PhysPreset(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// PhysPreset — shared IW5 type, manual big-endian serialization
// ============================================================

void ContentWriter::WriteAsset_PhysPreset(IW5::PhysPreset* asset)
{
    const auto fill = m_stream->WriteWithFill(PHYSPRESET_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, PHYSPRESET_WIRE_SIZE);
    WriteBE32S(d, 4, asset->type);
    WriteBEFloat(d, 8, asset->mass);
    WriteBEFloat(d, 12, asset->bounce);
    WriteBEFloat(d, 16, asset->friction);
    WriteBEFloat(d, 20, asset->bulletForceScale);
    WriteBEFloat(d, 24, asset->explosiveForceScale);
    WriteBEFloat(d, 32, asset->piecesSpreadFraction);
    WriteBEFloat(d, 36, asset->piecesUpwardVelocity);
    WriteBEFloat(d, 40, asset->minMomentum);
    WriteBEFloat(d, 44, asset->maxMomentum);
    WriteBEFloat(d, 48, asset->minPitch);
    WriteBEFloat(d, 52, asset->maxPitch);
    WriteBE32S(d, 56, static_cast<int32_t>(asset->volumeType));
    WriteBE32S(d, 60, static_cast<int32_t>(asset->pitchType));
    d[64] = asset->tempDefaultToCylinder ? 1 : 0;
    d[65] = asset->perSurfaceSndAlias ? 1 : 0;

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);
    varXString = &asset->sndAliasPrefix;
    varXStringWritten = fill.Offset().AtOffset(28);
    WriteXString(false);
    m_stream->PopBlock();
}
