#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/World/WorldFileIW5Xenon.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace IW5Xenon
{
    // Trigger records of map entities as the fastfile stores them (big-endian): models of 8 bytes (contents, hullCount,
    // firstHull), hulls of 32 (bounds midPoint and halfSize, contents, slabCount, firstSlab), slabs of 20 (dir, midPoint,
    // halfSize) and client trigger tree nodes of 28 (bounds, firstChild, childCount).
    inline constexpr size_t MAP_TRIGGER_MODEL_SIZE = 8u;
    inline constexpr size_t MAP_TRIGGER_HULL_SIZE = 32u;
    inline constexpr size_t MAP_TRIGGER_SLAB_SIZE = 20u;
    inline constexpr size_t MAP_CLIENT_TRIGGER_NODE_SIZE = 28u;

    inline void MapFloatToBe(std::uint8_t* p, const float value)
    {
        WorldWriteBe32(p, std::bit_cast<std::uint32_t>(value));
    }

    inline float MapFloatFromBe(const std::uint8_t* p)
    {
        return std::bit_cast<float>(WorldReadBe32(p));
    }

    inline void MapBoundsToBe(std::uint8_t* p, const IW5::Bounds& bounds)
    {
        for (size_t i = 0u; i < 3u; i++)
        {
            MapFloatToBe(p + i * 4u, bounds.midPoint.v[i]);
            MapFloatToBe(p + 12u + i * 4u, bounds.halfSize.v[i]);
        }
    }

    inline void MapBoundsFromBe(IW5::Bounds& bounds, const std::uint8_t* p)
    {
        for (size_t i = 0u; i < 3u; i++)
        {
            bounds.midPoint.v[i] = MapFloatFromBe(p + i * 4u);
            bounds.halfSize.v[i] = MapFloatFromBe(p + 12u + i * 4u);
        }
    }

    inline void MapTriggerModelToBe(std::uint8_t* p, const IW5::TriggerModel& model)
    {
        WorldWriteBe32(p, static_cast<std::uint32_t>(model.contents));
        WorldWriteBe16(p + 4u, model.hullCount);
        WorldWriteBe16(p + 6u, model.firstHull);
    }

    inline void MapTriggerModelFromBe(IW5::TriggerModel& model, const std::uint8_t* p)
    {
        model.contents = static_cast<int>(WorldReadBe32(p));
        model.hullCount = WorldReadBe16(p + 4u);
        model.firstHull = WorldReadBe16(p + 6u);
    }

    inline void MapTriggerHullToBe(std::uint8_t* p, const IW5::TriggerHull& hull)
    {
        MapBoundsToBe(p, hull.bounds);
        WorldWriteBe32(p + 24u, static_cast<std::uint32_t>(hull.contents));
        WorldWriteBe16(p + 28u, hull.slabCount);
        WorldWriteBe16(p + 30u, hull.firstSlab);
    }

    inline void MapTriggerHullFromBe(IW5::TriggerHull& hull, const std::uint8_t* p)
    {
        MapBoundsFromBe(hull.bounds, p);
        hull.contents = static_cast<int>(WorldReadBe32(p + 24u));
        hull.slabCount = WorldReadBe16(p + 28u);
        hull.firstSlab = WorldReadBe16(p + 30u);
    }

    inline void MapTriggerSlabToBe(std::uint8_t* p, const IW5::TriggerSlab& slab)
    {
        for (size_t i = 0u; i < 3u; i++)
            MapFloatToBe(p + i * 4u, slab.dir[i]);
        MapFloatToBe(p + 12u, slab.midPoint);
        MapFloatToBe(p + 16u, slab.halfSize);
    }

    inline void MapTriggerSlabFromBe(IW5::TriggerSlab& slab, const std::uint8_t* p)
    {
        for (size_t i = 0u; i < 3u; i++)
            slab.dir[i] = MapFloatFromBe(p + i * 4u);
        slab.midPoint = MapFloatFromBe(p + 12u);
        slab.halfSize = MapFloatFromBe(p + 16u);
    }

    inline void MapClientNodeToBe(std::uint8_t* p, const IW5::ClientTriggerAabbNode& node)
    {
        MapBoundsToBe(p, node.bounds);
        WorldWriteBe16(p + 24u, node.firstChild);
        WorldWriteBe16(p + 26u, node.childCount);
    }

    inline void MapClientNodeFromBe(IW5::ClientTriggerAabbNode& node, const std::uint8_t* p)
    {
        MapBoundsFromBe(node.bounds, p);
        node.firstChild = WorldReadBe16(p + 24u);
        node.childCount = WorldReadBe16(p + 26u);
    }
} // namespace IW5Xenon
