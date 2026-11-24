#include "vehicletrack_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Utils/Endianness.h"

#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

// TU24 routines mirrored here: Load_VehicleTrackPtr 0x821D7B18, Load_VehicleTrack 0x821D7850,
// segment array 0x821D7580, inline segment 0x821D7470, sector array 0x821BE688, branch array 0x821D7340.

namespace
{
    constexpr size_t VEHICLE_TRACK_WIRE_SIZE = 12u;
    constexpr size_t SEGMENT_WIRE_SIZE = 44u;
    constexpr size_t SECTOR_WIRE_SIZE = 60u;
    constexpr size_t OBSTACLE_WIRE_SIZE = 12u;

    std::uint32_t U32(const std::uint8_t* wire)
    {
        std::uint32_t value;
        std::memcpy(&value, wire, sizeof(value));
        return endianness::FromBigEndian(value);
    }

    float F32(const std::uint8_t* wire)
    {
        const auto bits = U32(wire);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    template<typename T> T* WirePointer(const std::uint8_t* wire)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(U32(wire)));
    }

    bool IsFollowing(const void* pointer)
    {
        return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pointer)) == 0xFFFFFFFFu;
    }

    size_t Bytes(const std::uint32_t count, const size_t stride)
    {
        if (count > std::numeric_limits<size_t>::max() / stride)
            throw InvalidAssetLengthException(ASSET_TYPE_VEHICLE_TRACK, "VehicleTrack array length", static_cast<std::int32_t>(count));
        return static_cast<size_t>(count) * stride;
    }
} // namespace

Loader_VehicleTrack::Loader_VehicleTrack(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_VEHICLE_TRACK, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::VehicleTrack>* Loader_VehicleTrack::Load(IW5::VehicleTrack** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto type = GetZonePointerType(*asset);
        if (type == ZonePointerType::FOLLOWING || type == ZonePointerType::INSERT)
        {
            const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            LoadInline(asset);
            if (type == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_VEHICLE_TRACK, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_VehicleTrack::LoadInline(IW5::VehicleTrack** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<IW5::VehicleTrack>(4u);
    const auto root = m_stream.LoadWithFill(VEHICLE_TRACK_WIRE_SIZE);
    const auto* wire = static_cast<const std::uint8_t*>(root.BlockBuffer(0u));
    loaded->name = WirePointer<const char>(wire);
    loaded->segments = WirePointer<IW5::VehicleTrackSegment>(wire + 4u);
    loaded->segmentCount = U32(wire + 8u);
    m_stream.AddPointerLookup(loaded, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->segments, root.BlockBuffer(4u));
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_VEHICLE_TRACK, "VehicleTrack name pointer", 0);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);

    if (loaded->segments)
    {
        if (!IsFollowing(loaded->segments))
        {
            loaded->segments = static_cast<IW5::VehicleTrackSegment*>(m_stream.ConvertOffsetToPointerLookup(loaded->segments).Expect());
        }
        else
        {
            m_stream.Alloc<void>(4u);
            const auto count = loaded->segmentCount;
            const auto fill = m_stream.LoadWithFill(Bytes(count, SEGMENT_WIRE_SIZE));
            loaded->segments = m_memory.Alloc<IW5::VehicleTrackSegment>(count ? count : 1u);
            // Branches elsewhere point at these records by offset: register each record before
            // anything else is registered at its address.
            for (std::uint32_t i = 0u; i < count; ++i)
            {
                ReadSegment(loaded->segments[i], static_cast<const std::uint8_t*>(fill.BlockBuffer(i * SEGMENT_WIRE_SIZE)));
                m_stream.AddPointerLookup(&loaded->segments[i], fill.BlockBuffer(i * SEGMENT_WIRE_SIZE));
            }
            for (std::uint32_t i = 0u; i < count; ++i)
                LoadSegmentBody(loaded->segments[i]);
        }
    }
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<IW5::VehicleTrack>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<IW5::VehicleTrack>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}

void Loader_VehicleTrack::ReadSegment(IW5::VehicleTrackSegment& segment, const std::uint8_t* wire)
{
    segment.targetName = WirePointer<const char>(wire);
    segment.sectors = WirePointer<IW5::VehicleTrackSector>(wire + 4u);
    segment.sectorCount = U32(wire + 8u);
    segment.nextBranches = WirePointer<IW5::VehicleTrackSegment*>(wire + 12u);
    segment.nextBranchesCount = U32(wire + 16u);
    segment.prevBranches = WirePointer<IW5::VehicleTrackSegment*>(wire + 20u);
    segment.prevBranchesCount = U32(wire + 24u);
    segment.endEdgeDir[0] = F32(wire + 28u);
    segment.endEdgeDir[1] = F32(wire + 32u);
    segment.endEdgeDist = F32(wire + 36u);
    segment.totalLength = F32(wire + 40u);
}

void Loader_VehicleTrack::LoadSegmentBody(IW5::VehicleTrackSegment& segment)
{
    varXString = &segment.targetName;
    LoadXString(false);
    LoadSectors(segment);
    LoadBranches(segment.nextBranches, segment.nextBranchesCount);
    LoadBranches(segment.prevBranches, segment.prevBranchesCount);
}

void Loader_VehicleTrack::LoadSectors(IW5::VehicleTrackSegment& segment)
{
    // TU24 tests only for null: any other word starts a fresh sector array (no alias).
    if (!segment.sectors)
        return;
    m_stream.Alloc<void>(4u);
    const auto count = segment.sectorCount;
    const auto fill = m_stream.LoadWithFill(Bytes(count, SECTOR_WIRE_SIZE));
    segment.sectors = m_memory.Alloc<IW5::VehicleTrackSector>(count ? count : 1u);
    for (std::uint32_t i = 0u; i < count; ++i)
    {
        const auto* wire = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * SECTOR_WIRE_SIZE));
        auto& sector = segment.sectors[i];
        float* floats[] = {&sector.startEdgeDir[0],
                           &sector.startEdgeDir[1],
                           &sector.startEdgeDist,
                           &sector.leftEdgeDir[0],
                           &sector.leftEdgeDir[1],
                           &sector.leftEdgeDist,
                           &sector.rightEdgeDir[0],
                           &sector.rightEdgeDir[1],
                           &sector.rightEdgeDist,
                           &sector.sectorLength,
                           &sector.sectorWidth,
                           &sector.totalPriorLength,
                           &sector.totalFollowingLength};
        for (size_t f = 0u; f < std::size(floats); ++f)
            *floats[f] = F32(wire + f * 4u);
        sector.obstacles = WirePointer<IW5::VehicleTrackObstacle>(wire + 52u);
        sector.obstacleCount = U32(wire + 56u);
        m_stream.AddPointerLookup(&sector, fill.BlockBuffer(i * SECTOR_WIRE_SIZE));
    }
    for (std::uint32_t i = 0u; i < count; ++i)
    {
        auto& sector = segment.sectors[i];
        if (!sector.obstacles)
            continue;
        m_stream.Alloc<void>(4u);
        const auto obstacles = m_stream.LoadWithFill(Bytes(sector.obstacleCount, OBSTACLE_WIRE_SIZE));
        sector.obstacles = m_memory.Alloc<IW5::VehicleTrackObstacle>(sector.obstacleCount ? sector.obstacleCount : 1u);
        for (std::uint32_t o = 0u; o < sector.obstacleCount; ++o)
        {
            const auto* wire = static_cast<const std::uint8_t*>(obstacles.BlockBuffer(o * OBSTACLE_WIRE_SIZE));
            sector.obstacles[o].origin[0] = F32(wire);
            sector.obstacles[o].origin[1] = F32(wire + 4u);
            sector.obstacles[o].radius = F32(wire + 8u);
        }
    }
}

void Loader_VehicleTrack::LoadBranches(IW5::VehicleTrackSegment**& branches, const std::uint32_t count)
{
    // TU24 tests only for null; the array is always fresh. Each element is null, an inline
    // segment (FOLLOWING) or the offset of an already loaded segment record.
    if (!branches)
        return;
    m_stream.Alloc<void>(4u);
    const auto fill = m_stream.LoadWithFill(Bytes(count, 4u));
    branches = m_memory.Alloc<IW5::VehicleTrackSegment*>(count ? count : 1u);
    for (std::uint32_t i = 0u; i < count; ++i)
    {
        branches[i] = WirePointer<IW5::VehicleTrackSegment>(static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 4u)));
        m_stream.AddPointerLookup(&branches[i], fill.BlockBuffer(i * 4u));
    }
    for (std::uint32_t i = 0u; i < count; ++i)
    {
        if (!branches[i])
            continue;
        if (!IsFollowing(branches[i]))
        {
            branches[i] = static_cast<IW5::VehicleTrackSegment*>(m_stream.ConvertOffsetToPointerLookup(branches[i]).Expect());
            continue;
        }
        m_stream.Alloc<void>(4u);
        const auto record = m_stream.LoadWithFill(SEGMENT_WIRE_SIZE);
        auto* segment = m_memory.Alloc<IW5::VehicleTrackSegment>();
        ReadSegment(*segment, static_cast<const std::uint8_t*>(record.BlockBuffer(0u)));
        m_stream.AddPointerLookup(segment, record.BlockBuffer(0u));
        branches[i] = segment;
        LoadSegmentBody(*segment);
    }
}
