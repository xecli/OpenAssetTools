#pragma once

#include "Asset/AssetCreationContext.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "WorldLoadIW5Xenon.h"

#include <cstdint>
#include <nlohmann/json.hpp>
#include <vector>

namespace IW5Xenon
{
    // Creates the ClipInfo records of a clipMap_t or of addon map entities and the pointers between them from the members
    // ClipCollisionDumper writes (Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h).
    class ClipCollisionLoader
    {
    public:
        ClipCollisionLoader(MemoryManager& memory, WorldFile& file, AssetCreationContext& context);

        // Creates every ClipInfo of "infos"; the first is created in firstInfo when it is given (the clipmap's own).
        void Load(const nlohmann::json& j, ClipInfo* firstInfo);

        // The ClipInfo of an index into "infos" (null for -1).
        [[nodiscard]] ClipInfo* Info(std::int64_t index) const;

        // The plane of a plane pool index (null for -1).
        [[nodiscard]] ClipMapPlane* Plane(std::int64_t index) const;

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

        struct Pending
        {
            ClipInfo* info;
            const nlohmann::json* json;
            std::int64_t alias[KIND_COUNT];
            const std::uint8_t* sidePlanes;
            const std::uint8_t* childSources;
            const std::uint8_t* brushSides;
            const std::uint8_t* brushEdges;
        };

        void CreateInfo(const nlohmann::json& jInfo, ClipInfo& info, Pending& pending);
        void ResolveInfo(Pending& pending);
        void* Resolve(Kind kind, std::int64_t index, const char* what) const;

        MemoryManager& m_memory;
        WorldFile& m_file;
        AssetCreationContext& m_context;
        WorldPoolResolver m_pools[KIND_COUNT];
        std::vector<ClipInfo*> m_infos;
        ClipMapBrushSide* m_own_sides = nullptr;
        size_t m_own_side_count = 0u;
        std::uint8_t* m_own_edges = nullptr;
        size_t m_own_edge_count = 0u;
    };

    // The trigger arrays of map entities with their counts (DumpMapTriggers); null JSON gives empty triggers.
    void LoadMapTriggers(const nlohmann::json& j, IW5::MapTriggers& triggers, WorldFile& file, MemoryManager& memory);
} // namespace IW5Xenon
