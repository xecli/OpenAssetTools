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
// VehicleTrack. Mirrors Loader_VehicleTrack (TU24 0x821D7B18 / 0x821D7850 / 0x821D7580 /
// 0x821D7470 / 0x821BE688 / 0x821D7340): root, batch of 44-byte segments, then per segment its
// name, 60-byte sectors with their obstacles, and the next/prev branch arrays. Branch elements
// are the offset of a segment record already written, or an inline segment.
// ============================================================

void ContentWriter::WriteVehicleTrackSegmentRecord(const IW5::VehicleTrackSegment& segment, uint8_t* wire)
{
    std::memset(wire, 0, 44u);
    WriteBE32(wire, 8, segment.sectorCount);
    WriteBE32(wire, 16, segment.nextBranchesCount);
    WriteBE32(wire, 24, segment.prevBranchesCount);
    WriteBEFloat(wire, 28, segment.endEdgeDir[0]);
    WriteBEFloat(wire, 32, segment.endEdgeDir[1]);
    WriteBEFloat(wire, 36, segment.endEdgeDist);
    WriteBEFloat(wire, 40, segment.totalLength);
}

void ContentWriter::WriteVehicleTrackBranches(IW5::VehicleTrackSegment** branches, const unsigned count, ZoneOutputOffset slot)
{
    if (!branches)
        return;
    m_stream->Align(4);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(static_cast<size_t>(count) * 4u);
    std::memset(fill.Offset().Offset(), 0, static_cast<size_t>(count) * 4u);
    for (unsigned i = 0; i < count; ++i)
    {
        auto* segment = branches[i];
        if (!segment || !m_stream->ReusableShouldWrite(segment, fill.Offset().AtOffset(i * 4u)))
            continue;
        m_stream->Align(4);
        m_stream->ReusableAddOffset(segment, 44u, 1u);
        m_stream->MarkFollowing(fill.Offset().AtOffset(i * 4u));
        const auto record = m_stream->WriteWithFill(44u);
        WriteVehicleTrackSegmentRecord(*segment, static_cast<uint8_t*>(record.Offset().Offset()));
        WriteVehicleTrackSegmentBody(*segment, record.Offset());
    }
}

void ContentWriter::WriteVehicleTrackSegmentBody(IW5::VehicleTrackSegment& segment, ZoneOutputOffset record)
{
    if (segment.targetName)
    {
        varXString = &segment.targetName;
        varXStringWritten = record;
        WriteXString(false);
    }
    if (segment.sectors)
    {
        const auto count = static_cast<size_t>(segment.sectorCount);
        m_stream->Align(4);
        m_stream->MarkFollowing(record.AtOffset(4));
        const auto fill = m_stream->WriteWithFill(count * 60u);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        std::memset(d, 0, count * 60u);
        for (size_t i = 0; i < count; ++i)
        {
            const auto& sector = segment.sectors[i];
            const float floats[] = {sector.startEdgeDir[0],
                                    sector.startEdgeDir[1],
                                    sector.startEdgeDist,
                                    sector.leftEdgeDir[0],
                                    sector.leftEdgeDir[1],
                                    sector.leftEdgeDist,
                                    sector.rightEdgeDir[0],
                                    sector.rightEdgeDir[1],
                                    sector.rightEdgeDist,
                                    sector.sectorLength,
                                    sector.sectorWidth,
                                    sector.totalPriorLength,
                                    sector.totalFollowingLength};
            for (size_t f = 0; f < std::size(floats); ++f)
                WriteBEFloat(d + i * 60u, f * 4u, floats[f]);
            WriteBE32(d + i * 60u, 56, sector.obstacleCount);
        }
        for (size_t i = 0; i < count; ++i)
        {
            const auto& sector = segment.sectors[i];
            if (!sector.obstacles)
                continue;
            m_stream->Align(4);
            m_stream->MarkFollowing(fill.Offset().AtOffset(i * 60u + 52u));
            const auto obstacles = m_stream->WriteWithFill(static_cast<size_t>(sector.obstacleCount) * 12u);
            auto* o = static_cast<uint8_t*>(obstacles.Offset().Offset());
            for (unsigned k = 0; k < sector.obstacleCount; ++k)
            {
                WriteBEFloat(o + k * 12u, 0, sector.obstacles[k].origin[0]);
                WriteBEFloat(o + k * 12u, 4, sector.obstacles[k].origin[1]);
                WriteBEFloat(o + k * 12u, 8, sector.obstacles[k].radius);
            }
        }
    }
    WriteVehicleTrackBranches(segment.nextBranches, segment.nextBranchesCount, record.AtOffset(12));
    WriteVehicleTrackBranches(segment.prevBranches, segment.prevBranchesCount, record.AtOffset(20));
}

void ContentWriter::WriteAsset_VehicleTrack(IW5::VehicleTrack* asset)
{
    const auto fill = m_stream->WriteWithFill(12u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, 12u);
    WriteBE32(d, 8, asset->segmentCount);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);
    if (asset->segments && m_stream->ReusableShouldWrite(asset->segments, fill.Offset().AtOffset(4)))
    {
        const auto count = static_cast<size_t>(asset->segmentCount);
        m_stream->Align(4);
        m_stream->ReusableAddOffset(asset->segments, 44u, count);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        const auto segments = m_stream->WriteWithFill(count * 44u);
        for (size_t i = 0; i < count; ++i)
            WriteVehicleTrackSegmentRecord(asset->segments[i], static_cast<uint8_t*>(segments.Offset().AtOffset(i * 44u).Offset()));
        for (size_t i = 0; i < count; ++i)
            WriteVehicleTrackSegmentBody(asset->segments[i], segments.Offset().AtOffset(i * 44u));
    }
    m_stream->PopBlock();
}
