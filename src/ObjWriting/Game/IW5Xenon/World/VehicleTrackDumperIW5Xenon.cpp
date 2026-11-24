#include "VehicleTrackDumperIW5Xenon.h"

#include "WorldDumpIW5Xenon.h"

#include <unordered_map>
#include <vector>

using namespace IW5Xenon;

namespace
{
    nlohmann::ordered_json Floats(const float* values, const size_t count)
    {
        auto j = nlohmann::ordered_json::array();
        for (size_t i = 0u; i < count; i++)
            j.push_back(WorldFloatToJson(values[i]));
        return j;
    }

    // The segments of a track: its segment array, then each branch segment that is not one of its elements, in the order
    // the fastfile stores them (Loader_VehicleTrack: the array's records, then each segment's body, whose branches write a
    // new segment with its body where they reach it).
    class SegmentPool
    {
    public:
        SegmentPool(const IW5::VehicleTrackSegment* segments, const size_t count)
        {
            for (size_t i = 0u; i < count; i++)
                Add(&segments[i]);
            for (size_t i = 0u; i < count; i++)
                Visit(segments[i]);
        }

        [[nodiscard]] const std::vector<const IW5::VehicleTrackSegment*>& Segments() const
        {
            return m_segments;
        }

        [[nodiscard]] size_t Index(const IW5::VehicleTrackSegment* segment) const
        {
            return m_index.at(segment);
        }

    private:
        bool Add(const IW5::VehicleTrackSegment* segment)
        {
            if (!m_index.emplace(segment, m_segments.size()).second)
                return false;
            m_segments.push_back(segment);
            return true;
        }

        void Branches(IW5::VehicleTrackSegment* const* branches, const unsigned count)
        {
            if (!branches)
                return;
            for (unsigned i = 0u; i < count; i++)
            {
                if (branches[i] && Add(branches[i]))
                    Visit(*branches[i]);
            }
        }

        void Visit(const IW5::VehicleTrackSegment& segment)
        {
            Branches(segment.nextBranches, segment.nextBranchesCount);
            Branches(segment.prevBranches, segment.prevBranchesCount);
        }

        std::vector<const IW5::VehicleTrackSegment*> m_segments;
        std::unordered_map<const IW5::VehicleTrackSegment*, size_t> m_index;
    };

    nlohmann::ordered_json Branches(const SegmentPool& pool, IW5::VehicleTrackSegment* const* branches, const unsigned count)
    {
        if (!branches)
            return nullptr;
        auto j = nlohmann::ordered_json::array();
        for (unsigned i = 0u; i < count; i++)
            j.push_back(branches[i] ? nlohmann::ordered_json(pool.Index(branches[i])) : nlohmann::ordered_json());
        return j;
    }
} // namespace

namespace vehicle_track
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetVehicleTrack::Type>& asset)
    {
        const auto& track = *asset.Asset();
        auto j = WorldJsonHeader("vehicletrack");
        j["segmentCount"] = track.segmentCount;
        if (track.segments)
        {
            const SegmentPool pool(track.segments, track.segmentCount);
            auto& jSegments = j["segments"] = nlohmann::ordered_json::array();
            for (const auto* segment : pool.Segments())
            {
                nlohmann::ordered_json jSegment;
                jSegment["targetName"] = WorldName(segment->targetName);
                jSegment["sectorCount"] = segment->sectorCount;
                if (segment->sectors)
                {
                    auto& jSectors = jSegment["sectors"] = nlohmann::ordered_json::array();
                    for (size_t i = 0u; i < segment->sectorCount; i++)
                    {
                        const auto& sector = segment->sectors[i];
                        nlohmann::ordered_json jSector;
                        jSector["startEdgeDir"] = Floats(sector.startEdgeDir, 2u);
                        jSector["startEdgeDist"] = WorldFloatToJson(sector.startEdgeDist);
                        jSector["leftEdgeDir"] = Floats(sector.leftEdgeDir, 2u);
                        jSector["leftEdgeDist"] = WorldFloatToJson(sector.leftEdgeDist);
                        jSector["rightEdgeDir"] = Floats(sector.rightEdgeDir, 2u);
                        jSector["rightEdgeDist"] = WorldFloatToJson(sector.rightEdgeDist);
                        jSector["sectorLength"] = WorldFloatToJson(sector.sectorLength);
                        jSector["sectorWidth"] = WorldFloatToJson(sector.sectorWidth);
                        jSector["totalPriorLength"] = WorldFloatToJson(sector.totalPriorLength);
                        jSector["totalFollowingLength"] = WorldFloatToJson(sector.totalFollowingLength);
                        jSector["obstacleCount"] = sector.obstacleCount;
                        if (sector.obstacles)
                        {
                            auto& jObstacles = jSector["obstacles"] = nlohmann::ordered_json::array();
                            for (size_t k = 0u; k < sector.obstacleCount; k++)
                                jObstacles.push_back({
                                    {"origin", Floats(sector.obstacles[k].origin, 2u)},
                                    {"radius", WorldFloatToJson(sector.obstacles[k].radius)}
                                });
                        }
                        else
                            jSector["obstacles"] = nullptr;
                        jSectors.push_back(std::move(jSector));
                    }
                }
                else
                    jSegment["sectors"] = nullptr;
                jSegment["nextBranchesCount"] = segment->nextBranchesCount;
                jSegment["nextBranches"] = Branches(pool, segment->nextBranches, segment->nextBranchesCount);
                jSegment["prevBranchesCount"] = segment->prevBranchesCount;
                jSegment["prevBranches"] = Branches(pool, segment->prevBranches, segment->prevBranchesCount);
                jSegment["endEdgeDir"] = Floats(segment->endEdgeDir, 2u);
                jSegment["endEdgeDist"] = WorldFloatToJson(segment->endEdgeDist);
                jSegment["totalLength"] = WorldFloatToJson(segment->totalLength);
                jSegments.push_back(std::move(jSegment));
            }
        }
        else
            j["segments"] = nullptr;

        WriteWorldFiles(context, VEHICLETRACK_FOLDER, asset.m_name, j, WorldBlobWriter());
    }
} // namespace vehicle_track
