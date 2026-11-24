#pragma once
#include "Game/IW5Xenon/StoredValueIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // The records of a PhysCollmap as the fastfile stores them (the game's PhysCollmap, PhysGeomInfo, BrushWrapper,
    // cbrushside_t and cplane_s).
    struct PhysicsBoundsRecord
    {
        StoredFloat midPoint[3];
        StoredFloat halfSize[3];
    };

    struct PhysicsPlaneRecord
    {
        StoredFloat normal[3];
        StoredFloat dist;
        std::uint8_t type;
        std::uint8_t signbits;
        std::uint8_t pad12[2];
    };

    struct PhysicsBrushSideRecord
    {
        StoredPointer plane;
        StoredU16 materialNum;
        std::uint8_t firstAdjacentSideOffset;
        std::uint8_t edgeCount;
    };

    struct PhysicsBrushRecord
    {
        PhysicsBoundsRecord bounds;
        StoredU16 numSides;
        StoredU16 glassPieceIndex;
        StoredPointer sides;
        StoredPointer baseAdjacentSide;
        StoredI16 axialMaterialNum[2][3];
        std::uint8_t firstAdjacentSideOffsets[2][3];
        std::uint8_t edgeCount[2][3];
        StoredU32 totalEdgeCount;
        StoredPointer planes;
    };

    struct PhysGeomInfoRecord
    {
        StoredPointer brushWrapper;
        StoredI32 type;
        StoredFloat orientation[3][3];
        PhysicsBoundsRecord bounds;
    };

    struct PhysMassRecord
    {
        StoredFloat centerOfMass[3];
        StoredFloat momentsOfInertia[3];
        StoredFloat productsOfInertia[3];
    };

    struct PhysCollmapRecord
    {
        StoredPointer name;
        StoredU32 count;
        StoredPointer geoms;
        PhysMassRecord mass;
        PhysicsBoundsRecord bounds;
    };

    // The loaded forms: the stored record, kept as it was read, beside the host pointers and counts.
    struct PhysicsPlane
    {
        PhysicsPlaneRecord source;
    };

    struct PhysicsBrushSide
    {
        PhysicsPlane* plane;
        PhysicsBrushSideRecord source;
    };

    struct PhysicsBrush
    {
        PhysicsBrushRecord source;
        std::uint16_t sideCount;
        std::uint32_t adjacencyByteCount;
        PhysicsBrushSide* sides;
        std::uint8_t* adjacency;
        PhysicsPlane* planes;
    };

    struct PhysGeomInfo
    {
        PhysicsBrush* brush;
        PhysGeomInfoRecord source;
    };

    struct PhysCollmap
    {
        const char* name;
        std::uint32_t count;
        PhysGeomInfo* geoms;
        PhysCollmapRecord source;
    };

    static_assert(sizeof(PhysicsBoundsRecord) == 24u);
    static_assert(sizeof(PhysicsPlaneRecord) == 20u);
    static_assert(offsetof(PhysicsPlaneRecord, dist) == 0x0Cu);
    static_assert(offsetof(PhysicsPlaneRecord, type) == 0x10u);
    static_assert(offsetof(PhysicsPlaneRecord, signbits) == 0x11u);
    static_assert(sizeof(PhysicsPlane) == 20u);
    static_assert(sizeof(PhysicsBrushSideRecord) == 8u);
    static_assert(offsetof(PhysicsBrushSideRecord, materialNum) == 0x04u);
    static_assert(offsetof(PhysicsBrushSideRecord, firstAdjacentSideOffset) == 0x06u);
    static_assert(offsetof(PhysicsBrushSideRecord, edgeCount) == 0x07u);
    static_assert(sizeof(PhysicsBrushRecord) == 68u);
    static_assert(offsetof(PhysicsBrushRecord, numSides) == 0x18u);
    static_assert(offsetof(PhysicsBrushRecord, glassPieceIndex) == 0x1Au);
    static_assert(offsetof(PhysicsBrushRecord, sides) == 0x1Cu);
    static_assert(offsetof(PhysicsBrushRecord, baseAdjacentSide) == 0x20u);
    static_assert(offsetof(PhysicsBrushRecord, axialMaterialNum) == 0x24u);
    static_assert(offsetof(PhysicsBrushRecord, firstAdjacentSideOffsets) == 0x30u);
    static_assert(offsetof(PhysicsBrushRecord, edgeCount) == 0x36u);
    static_assert(offsetof(PhysicsBrushRecord, totalEdgeCount) == 0x3Cu);
    static_assert(offsetof(PhysicsBrushRecord, planes) == 0x40u);
    static_assert(sizeof(PhysGeomInfoRecord) == 68u);
    static_assert(offsetof(PhysGeomInfoRecord, type) == 0x04u);
    static_assert(offsetof(PhysGeomInfoRecord, orientation) == 0x08u);
    static_assert(offsetof(PhysGeomInfoRecord, bounds) == 0x2Cu);
    static_assert(sizeof(PhysMassRecord) == 36u);
    static_assert(sizeof(PhysCollmapRecord) == 72u);
    static_assert(offsetof(PhysCollmapRecord, count) == 0x04u);
    static_assert(offsetof(PhysCollmapRecord, geoms) == 0x08u);
    static_assert(offsetof(PhysCollmapRecord, mass) == 0x0Cu);
    static_assert(offsetof(PhysCollmapRecord, bounds) == 0x30u);
} // namespace IW5Xenon
