#pragma once

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/World/WorldFileIW5Xenon.h"
#include "Zone/Zone.h"

#include <cstdint>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace IW5Xenon
{
    class WorldDumpError final : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Writes the ClipInfo records of a clipMap_t or of addon map entities and the pointers between them
    // (Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h). Add every ClipInfo first, then take plane indices, then Write.
    class ClipCollisionDumper
    {
    public:
        explicit ClipCollisionDumper(WorldBlobWriter& blobs);

        // The collision points into the planes of this GfxWorld: they start the plane pool.
        void SetWorldPlanes(std::string gfxWorldName, const void* planes, size_t count);

        // Uses the planes of the zone's GfxWorld that holds any of the plane pointers of the ClipInfos or the other planes.
        void FindWorldPlanes(const Zone& zone, const std::vector<const ClipInfo*>& infos, std::vector<const void*> planes);

        // The index of the ClipInfo in "infos" (-1 for null); a ClipInfo added before keeps its index.
        std::int64_t AddInfo(const ClipInfo* info);

        // The plane pool index of a plane pointer (-1 for null). Throws WorldDumpError for a pointer inside a plane.
        std::int64_t PlaneIndex(const ClipMapPlane* plane);

        // Writes "worldPlanes", "infos", "ownPlanes", "ownSides" and "ownEdges".
        void Write(nlohmann::ordered_json& j);

    private:
        enum Kind : std::uint8_t
        {
            PLANES,
            MATERIALS,
            SIDES,
            EDGES,
            NODES,
            LEAF_BRUSHES,
            BRUSHES,
            BOUNDS,
            CONTENTS,
            KIND_COUNT
        };

        struct InfoState
        {
            const ClipInfo* info;
            std::int64_t alias[KIND_COUNT];
            std::vector<std::int64_t> childSources;
        };

        // Registers the array as the ClipInfo's own, or returns the pool index it points to.
        std::int64_t Decide(Kind kind, const void* data, size_t elementSize, size_t count);
        nlohmann::ordered_json InfoJson(const InfoState& state);
        nlohmann::ordered_json SideRecords(const ClipMapBrushSide* sides, size_t count, nlohmann::ordered_json& jPlanes);
        std::int64_t SideIndex(const ClipMapBrushSide* side);
        std::int64_t EdgeIndex(const std::uint8_t* edge);

        WorldBlobWriter& m_blobs;
        std::string m_world_planes_name;
        WorldPointerPool m_pools[KIND_COUNT];
        std::vector<InfoState> m_infos;
        std::unordered_map<const ClipInfo*, std::int64_t> m_info_indices;
        std::unordered_map<const ClipMapPlane*, std::int64_t> m_own_plane_indices;
        std::vector<const ClipMapPlane*> m_own_planes;
        std::vector<const ClipMapBrushSide*> m_own_sides;
        std::vector<std::uint8_t> m_own_edges;
        size_t m_plane_arrays_total = 0u;
        bool m_planes_closed = false;
    };

    // The trigger arrays of map entities with their counts ("count", "hullCount", "slabCount", "models", "hulls", "slabs").
    nlohmann::ordered_json DumpMapTriggers(const IW5::MapTriggers& triggers, WorldBlobWriter& blobs);
} // namespace IW5Xenon
