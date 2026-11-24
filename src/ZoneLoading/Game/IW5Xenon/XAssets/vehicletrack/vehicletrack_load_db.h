#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <cstdint>

namespace IW5Xenon
{
    // TU24 VehicleTrack (single-player vehicle paths): a 12-byte root, then a batch of 44-byte
    // segments, each followed by its name, its 60-byte sectors (each with inline 12-byte
    // obstacles) and two branch arrays. Branch elements point at a segment record by offset or
    // carry an inline segment.
    class Loader_VehicleTrack final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_VehicleTrack(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::VehicleTrack>* Load(IW5::VehicleTrack** asset);

    private:
        void LoadInline(IW5::VehicleTrack** asset);
        void ReadSegment(IW5::VehicleTrackSegment& segment, const std::uint8_t* wire);
        void LoadSegmentBody(IW5::VehicleTrackSegment& segment);
        void LoadSectors(IW5::VehicleTrackSegment& segment);
        void LoadBranches(IW5::VehicleTrackSegment**& branches, std::uint32_t count);

        XAssetInfo<IW5::VehicleTrack>* m_asset_info;
    };
} // namespace IW5Xenon
