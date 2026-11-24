#include "LoaderVehicleTrackIW5Xenon.h"

#include "WorldLoadIW5Xenon.h"

#include <vector>

using namespace IW5Xenon;

namespace
{
    void FloatArray(const nlohmann::json& object, const char* name, float* values, const size_t count)
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return;
        if (!j.is_array() || j.size() != count)
            throw WorldFileError(std::format("\"{}\" is not an array of {} numbers", name, count));
        for (size_t i = 0u; i < count; i++)
        {
            if (!WorldFloatFromJson(j[i], values[i]))
                throw WorldFileError(std::format("\"{}\" is not an array of {} numbers", name, count));
        }
    }

    class VehicleTrackLoader final : public AssetCreator<AssetVehicleTrack>
    {
    public:
        VehicleTrackLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    VEHICLETRACK_FOLDER,
                                    "vehicletrack",
                                    "VehicleTrack",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        auto* track = Create(file.Json(), assetName);
                                        return AssetCreationResult::Success(context.AddAsset<AssetVehicleTrack>(assetName, track));
                                    });
        }

    private:
        // The first segmentCount segments are the track's array; every other segment is a record of its own, as the fastfile
        // stores branch segments that are not elements of the array.
        IW5::VehicleTrack* Create(const nlohmann::json& j, const std::string& assetName) const
        {
            auto* track = m_memory.Alloc<IW5::VehicleTrack>();
            track->name = m_memory.Dup(assetName.c_str());
            const auto& jSegments = WorldArray(j, "segments");
            track->segmentCount = WorldNumber<std::uint32_t>(j, "segmentCount", jSegments.is_null() ? 0u : static_cast<std::uint32_t>(jSegments.size()));
            if (jSegments.is_null())
                return track;
            if (jSegments.size() < track->segmentCount)
                throw WorldFileError("\"segments\" holds fewer than \"segmentCount\" segments");

            std::vector<IW5::VehicleTrackSegment*> segments(jSegments.size());
            track->segments = m_memory.Alloc<IW5::VehicleTrackSegment>(track->segmentCount ? track->segmentCount : 1u);
            for (size_t i = 0u; i < segments.size(); i++)
                segments[i] = i < track->segmentCount ? &track->segments[i] : m_memory.Alloc<IW5::VehicleTrackSegment>();

            for (size_t i = 0u; i < segments.size(); i++)
            {
                const auto& jSegment = jSegments[i];
                if (!jSegment.is_object())
                    throw WorldFileError("a segment is not an object");
                auto& segment = *segments[i];
                segment.targetName = WorldString(m_memory, jSegment, "targetName");
                FloatArray(jSegment, "endEdgeDir", segment.endEdgeDir, 2u);
                segment.endEdgeDist = WorldFloat(jSegment, "endEdgeDist");
                segment.totalLength = WorldFloat(jSegment, "totalLength");
                CreateSectors(segment, jSegment);
                segment.nextBranches = Branches(jSegment, "nextBranches", "nextBranchesCount", segment.nextBranchesCount, segments);
                segment.prevBranches = Branches(jSegment, "prevBranches", "prevBranchesCount", segment.prevBranchesCount, segments);
            }
            return track;
        }

        void CreateSectors(IW5::VehicleTrackSegment& segment, const nlohmann::json& jSegment) const
        {
            const auto& jSectors = WorldArray(jSegment, "sectors");
            segment.sectorCount = WorldNumber<std::uint32_t>(jSegment, "sectorCount", jSectors.is_null() ? 0u : static_cast<std::uint32_t>(jSectors.size()));
            if (jSectors.is_null())
                return;
            if (jSectors.size() != segment.sectorCount)
                throw WorldFileError("\"sectors\" does not hold \"sectorCount\" sectors");
            segment.sectors = m_memory.Alloc<IW5::VehicleTrackSector>(segment.sectorCount ? segment.sectorCount : 1u);
            for (size_t i = 0u; i < segment.sectorCount; i++)
            {
                const auto& jSector = jSectors[i];
                if (!jSector.is_object())
                    throw WorldFileError("a sector is not an object");
                auto& sector = segment.sectors[i];
                FloatArray(jSector, "startEdgeDir", sector.startEdgeDir, 2u);
                sector.startEdgeDist = WorldFloat(jSector, "startEdgeDist");
                FloatArray(jSector, "leftEdgeDir", sector.leftEdgeDir, 2u);
                sector.leftEdgeDist = WorldFloat(jSector, "leftEdgeDist");
                FloatArray(jSector, "rightEdgeDir", sector.rightEdgeDir, 2u);
                sector.rightEdgeDist = WorldFloat(jSector, "rightEdgeDist");
                sector.sectorLength = WorldFloat(jSector, "sectorLength");
                sector.sectorWidth = WorldFloat(jSector, "sectorWidth");
                sector.totalPriorLength = WorldFloat(jSector, "totalPriorLength");
                sector.totalFollowingLength = WorldFloat(jSector, "totalFollowingLength");
                const auto& jObstacles = WorldArray(jSector, "obstacles");
                sector.obstacleCount =
                    WorldNumber<std::uint32_t>(jSector, "obstacleCount", jObstacles.is_null() ? 0u : static_cast<std::uint32_t>(jObstacles.size()));
                if (jObstacles.is_null())
                    continue;
                if (jObstacles.size() != sector.obstacleCount)
                    throw WorldFileError("\"obstacles\" does not hold \"obstacleCount\" obstacles");
                sector.obstacles = m_memory.Alloc<IW5::VehicleTrackObstacle>(sector.obstacleCount ? sector.obstacleCount : 1u);
                for (size_t k = 0u; k < sector.obstacleCount; k++)
                {
                    FloatArray(jObstacles[k], "origin", sector.obstacles[k].origin, 2u);
                    sector.obstacles[k].radius = WorldFloat(jObstacles[k], "radius");
                }
            }
        }

        IW5::VehicleTrackSegment** Branches(const nlohmann::json& jSegment,
                                            const char* name,
                                            const char* countName,
                                            unsigned& count,
                                            const std::vector<IW5::VehicleTrackSegment*>& segments) const
        {
            const auto& jBranches = WorldArray(jSegment, name);
            count = WorldNumber<std::uint32_t>(jSegment, countName, jBranches.is_null() ? 0u : static_cast<std::uint32_t>(jBranches.size()));
            if (jBranches.is_null())
                return nullptr;
            if (jBranches.size() != count)
                throw WorldFileError(std::format("\"{}\" does not hold \"{}\" segments", name, countName));
            auto** branches = m_memory.Alloc<IW5::VehicleTrackSegment*>(count ? count : 1u);
            for (size_t i = 0u; i < count; i++)
            {
                if (jBranches[i].is_null())
                    continue;
                if (!jBranches[i].is_number_unsigned() || jBranches[i].get<std::uint64_t>() >= segments.size())
                    throw WorldFileError(std::format("an element of \"{}\" is not an index of \"segments\"", name));
                branches[i] = segments[jBranches[i].get<size_t>()];
            }
            return branches;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace vehicle_track
{
    std::unique_ptr<AssetCreator<AssetVehicleTrack>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<VehicleTrackLoader>(memory, searchPath);
    }
} // namespace vehicle_track
