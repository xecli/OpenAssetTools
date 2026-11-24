#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/FxTypesIW5Xenon.h"
#include "Game/IW5Xenon/ModelTypesIW5Xenon.h"
#include "Game/IW5Xenon/StoredValueIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // The records of a clip map as the fastfile stores them (the game's clipMap_t and the structures it holds). The
    // loaded forms further down keep each record as it was read, beside the host pointers and counts.
    struct ClipMapBoundsWire
    {
        StoredFloat midPoint[3];
        StoredFloat halfSize[3];
    };

    struct ClipMapPlaneWire
    {
        StoredFloat normal[3];
        StoredFloat dist;
        std::uint8_t type;
        std::uint8_t signbits;
        std::uint8_t pad12[2];
    };

    struct ClipMapMaterialWire
    {
        StoredPointer name;
        StoredI32 surfaceFlags;
        StoredI32 contents;
    };

    struct ClipMapBrushSideWire
    {
        StoredPointer plane;
        StoredU16 materialNum;
        std::uint8_t firstAdjacentSideOffset;
        std::uint8_t edgeCount;
    };

    struct ClipMapLeafBrushNodeLeafWire
    {
        StoredPointer brushes;
    };

    struct ClipMapLeafBrushNodeChildrenWire
    {
        StoredFloat dist;
        StoredFloat range;
        StoredU16 childOffset[2];
    };

    struct ClipMapLeafBrushNodeWire
    {
        std::uint8_t axis;
        std::uint8_t pad01;
        StoredI16 leafBrushCount;
        StoredI32 contents;

        // A leaf (leafBrushCount above zero) holds the brush list; any other node holds the split and its children.
        union
        {
            ClipMapLeafBrushNodeLeafWire leaf;
            ClipMapLeafBrushNodeChildrenWire children;
        } data;
    };

    struct ClipMapBrushWire
    {
        StoredU16 numSides;
        StoredU16 glassPieceIndex;
        StoredPointer sides;
        StoredPointer baseAdjacentSide;
        StoredI16 axialMaterialNum[2][3];
        std::uint8_t firstAdjacentSideOffsets[2][3];
        std::uint8_t edgeCount[2][3];
    };

    struct ClipInfoWire
    {
        StoredI32 planeCount;
        StoredPointer planes;
        StoredU32 numMaterials;
        StoredPointer materials;
        StoredU32 numBrushSides;
        StoredPointer brushsides;
        StoredU32 numBrushEdges;
        StoredPointer brushEdges;
        StoredU32 leafbrushNodesCount;
        StoredPointer leafbrushNodes;
        StoredU32 numLeafBrushes;
        StoredPointer leafbrushes;
        StoredU16 numBrushes;
        std::uint8_t pad32[2];
        StoredPointer brushes;
        StoredPointer brushBounds;
        StoredPointer brushContents;
    };

    struct ClipMapStaticModelWire
    {
        StoredPointer xmodel;
        StoredFloat origin[3];
        StoredFloat invScaledAxis[3][3];
        ClipMapBoundsWire absBounds;
    };

    struct ClipMapNodeWire
    {
        StoredPointer plane;
        StoredI16 children[2];
    };

    struct ClipMapLeafWire
    {
        StoredU16 firstCollAabbIndex;
        StoredU16 collAabbCount;
        StoredI32 brushContents;
        StoredI32 terrainContents;
        ClipMapBoundsWire bounds;
        StoredI32 leafBrushNode;
    };

    struct ClipMapCollisionBorderWire
    {
        StoredFloat distEq[3];
        StoredFloat zBase;
        StoredFloat zSlope;
        StoredFloat start;
        StoredFloat length;
    };

    struct ClipMapCollisionPartitionWire
    {
        std::uint8_t triCount;
        std::uint8_t borderCount;
        std::uint8_t firstVertSegment;
        std::uint8_t pad03;
        StoredI32 firstTri;
        StoredPointer borders;
    };

    struct ClipMapCollisionAabbTreeWire
    {
        StoredFloat midPoint[3];
        StoredU16 materialIndex;
        StoredU16 childCount;
        StoredFloat halfSize[3];
        // The first child when childCount is above zero, the partition otherwise.
        StoredI32 index;
    };

    struct ClipMapModelWire
    {
        ClipMapBoundsWire bounds;
        StoredFloat radius;
        StoredPointer info;
        ClipMapLeafWire leaf;
    };

    struct ClipMapStageWire
    {
        StoredPointer name;
        StoredFloat origin[3];
        StoredU16 triggerIndex;
        std::uint8_t sunPrimaryLightIndex;
        std::uint8_t pad13;
    };

    struct ClipMapTriggerModelWire
    {
        StoredI32 contents;
        StoredU16 hullCount;
        StoredU16 firstHull;
    };

    struct ClipMapTriggerHullWire
    {
        ClipMapBoundsWire bounds;
        StoredI32 contents;
        StoredU16 slabCount;
        StoredU16 firstSlab;
    };

    struct ClipMapTriggerSlabWire
    {
        StoredFloat dir[3];
        StoredFloat midPoint;
        StoredFloat halfSize;
    };

    struct ClipMapTriggersWire
    {
        StoredU32 count;
        StoredPointer models;
        StoredU32 hullCount;
        StoredPointer hulls;
        StoredU32 slabCount;
        StoredPointer slabs;
    };

    struct ClipMapSModelAabbNodeWire
    {
        ClipMapBoundsWire bounds;
        StoredU16 firstChild;
        StoredU16 childCount;
    };

    struct ClipMapPlacementWire
    {
        StoredFloat quat[4];
        StoredFloat origin[3];
    };

    struct ClipMapPhysMassWire
    {
        StoredFloat centerOfMass[3];
        StoredFloat momentsOfInertia[3];
        StoredFloat productsOfInertia[3];
    };

    struct ClipMapDynEntityDefWire
    {
        StoredI32 type;
        ClipMapPlacementWire pose;
        StoredPointer xModel;
        StoredU16 brushModel;
        StoredU16 physicsBrushModel;
        StoredPointer destroyFx;
        StoredPointer physPreset;
        StoredI32 health;
        StoredPointer hinge;
        ClipMapPhysMassWire mass;
        StoredI32 contents;
    };

    // The pose, client and collision records of dynamic entities are run-time state the game fills after loading.
    struct ClipMapDynEntityPoseWire
    {
        ClipMapPlacementWire pose;
        StoredFloat radius;
    };

    struct ClipMapDynEntityClientWire
    {
        StoredI32 physObjId;
        StoredU16 flags;
        StoredU16 lightingHandle;
        StoredI32 health;
        StoredPointer hinge;
    };

    struct ClipMapDynEntityCollWire
    {
        StoredU16 sector;
        StoredU16 nextEntInSector;
        StoredFloat linkMins[2];
        StoredFloat linkMaxs[2];
    };

    struct ClipMapWire
    {
        StoredPointer name;
        StoredI32 isInUse;
        ClipInfoWire info;
        StoredPointer pInfo;
        StoredU32 numStaticModels;
        StoredPointer staticModelList;
        StoredU32 numNodes;
        StoredPointer nodes;
        StoredU32 numLeafs;
        StoredPointer leafs;
        StoredU32 vertCount;
        StoredPointer verts;
        StoredI32 triCount;
        StoredPointer triIndices;
        StoredPointer triEdgeIsWalkable;
        StoredI32 borderCount;
        StoredPointer borders;
        StoredI32 partitionCount;
        StoredPointer partitions;
        StoredI32 aabbTreeCount;
        StoredPointer aabbTrees;
        StoredU32 numSubModels;
        StoredPointer cmodels;
        StoredPointer mapEnts;
        StoredPointer stages;
        std::uint8_t stageCount;
        std::uint8_t padA1[3];
        ClipMapTriggersWire stageTrigger;
        StoredU16 smodelNodeCount;
        std::uint8_t padBE[2];
        StoredPointer smodelNodes;
        StoredU16 dynEntCount[2];
        StoredPointer dynEntDefList[2];
        StoredPointer dynEntPoseList[2];
        StoredPointer dynEntClientList[2];
        StoredPointer dynEntCollList[2];
        StoredU32 checksum;
        std::uint8_t padEC[20];
    };

    constexpr std::size_t CLIPMAP_PLANE_WIRE_SIZE = 20u;
    constexpr std::size_t CLIPMAP_MATERIAL_WIRE_SIZE = 12u;
    constexpr std::size_t CLIPMAP_BRUSH_SIDE_WIRE_SIZE = 8u;
    constexpr std::size_t CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE = 20u;
    constexpr std::size_t CLIPMAP_BRUSH_WIRE_SIZE = 36u;
    constexpr std::size_t CLIPINFO_WIRE_SIZE = 64u;
    constexpr std::size_t CLIPMAP_STATIC_MODEL_WIRE_SIZE = 76u;
    constexpr std::size_t CLIPMAP_NODE_WIRE_SIZE = 8u;
    constexpr std::size_t CLIPMAP_LEAF_WIRE_SIZE = 40u;
    constexpr std::size_t CLIPMAP_COLLISION_BORDER_WIRE_SIZE = 28u;
    constexpr std::size_t CLIPMAP_COLLISION_PARTITION_WIRE_SIZE = 12u;
    constexpr std::size_t CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE = 32u;
    constexpr std::size_t CLIPMAP_MODEL_WIRE_SIZE = 72u;
    constexpr std::size_t CLIPMAP_STAGE_WIRE_SIZE = 20u;
    constexpr std::size_t CLIPMAP_TRIGGER_MODEL_WIRE_SIZE = 8u;
    constexpr std::size_t CLIPMAP_TRIGGER_HULL_WIRE_SIZE = 32u;
    constexpr std::size_t CLIPMAP_TRIGGER_SLAB_WIRE_SIZE = 20u;
    constexpr std::size_t CLIPMAP_TRIGGERS_WIRE_SIZE = 24u;
    constexpr std::size_t CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE = 28u;
    constexpr std::size_t CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE = 96u;
    constexpr std::size_t CLIPMAP_DYN_ENTITY_POSE_WIRE_SIZE = 32u;
    constexpr std::size_t CLIPMAP_DYN_ENTITY_CLIENT_WIRE_SIZE = 16u;
    constexpr std::size_t CLIPMAP_DYN_ENTITY_COLL_WIRE_SIZE = 20u;
    constexpr std::size_t CLIPMAP_ROOT_WIRE_SIZE = 256u;

    static_assert(sizeof(ClipMapPlaneWire) == CLIPMAP_PLANE_WIRE_SIZE);
    static_assert(sizeof(ClipMapMaterialWire) == CLIPMAP_MATERIAL_WIRE_SIZE);
    static_assert(sizeof(ClipMapBrushSideWire) == CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
    static_assert(sizeof(ClipMapLeafBrushNodeWire) == CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
    static_assert(sizeof(ClipMapBrushWire) == CLIPMAP_BRUSH_WIRE_SIZE);
    static_assert(sizeof(ClipInfoWire) == CLIPINFO_WIRE_SIZE);
    static_assert(sizeof(ClipMapStaticModelWire) == CLIPMAP_STATIC_MODEL_WIRE_SIZE);
    static_assert(sizeof(ClipMapNodeWire) == CLIPMAP_NODE_WIRE_SIZE);
    static_assert(sizeof(ClipMapLeafWire) == CLIPMAP_LEAF_WIRE_SIZE);
    static_assert(sizeof(ClipMapCollisionBorderWire) == CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
    static_assert(sizeof(ClipMapCollisionPartitionWire) == CLIPMAP_COLLISION_PARTITION_WIRE_SIZE);
    static_assert(sizeof(ClipMapCollisionAabbTreeWire) == CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE);
    static_assert(sizeof(ClipMapModelWire) == CLIPMAP_MODEL_WIRE_SIZE);
    static_assert(sizeof(ClipMapStageWire) == CLIPMAP_STAGE_WIRE_SIZE);
    static_assert(sizeof(ClipMapTriggerModelWire) == CLIPMAP_TRIGGER_MODEL_WIRE_SIZE);
    static_assert(sizeof(ClipMapTriggerHullWire) == CLIPMAP_TRIGGER_HULL_WIRE_SIZE);
    static_assert(sizeof(ClipMapTriggerSlabWire) == CLIPMAP_TRIGGER_SLAB_WIRE_SIZE);
    static_assert(sizeof(ClipMapTriggersWire) == CLIPMAP_TRIGGERS_WIRE_SIZE);
    static_assert(sizeof(ClipMapSModelAabbNodeWire) == CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE);
    static_assert(sizeof(ClipMapDynEntityDefWire) == CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE);
    static_assert(sizeof(ClipMapDynEntityPoseWire) == CLIPMAP_DYN_ENTITY_POSE_WIRE_SIZE);
    static_assert(sizeof(ClipMapDynEntityClientWire) == CLIPMAP_DYN_ENTITY_CLIENT_WIRE_SIZE);
    static_assert(sizeof(ClipMapDynEntityCollWire) == CLIPMAP_DYN_ENTITY_COLL_WIRE_SIZE);
    static_assert(sizeof(ClipMapWire) == CLIPMAP_ROOT_WIRE_SIZE);
    static_assert(sizeof(ClipMapBoundsWire) == 24u);
    static_assert(offsetof(ClipMapPlaneWire, dist) == 0x0Cu);
    static_assert(offsetof(ClipMapPlaneWire, type) == 0x10u);
    static_assert(offsetof(ClipMapPlaneWire, signbits) == 0x11u);
    static_assert(offsetof(ClipMapMaterialWire, surfaceFlags) == 0x04u);
    static_assert(offsetof(ClipMapMaterialWire, contents) == 0x08u);
    static_assert(offsetof(ClipMapBrushSideWire, materialNum) == 0x04u);
    static_assert(offsetof(ClipMapBrushSideWire, firstAdjacentSideOffset) == 0x06u);
    static_assert(offsetof(ClipMapBrushSideWire, edgeCount) == 0x07u);
    static_assert(sizeof(ClipMapLeafBrushNodeChildrenWire) == 12u);
    static_assert(offsetof(ClipMapLeafBrushNodeChildrenWire, range) == 0x04u);
    static_assert(offsetof(ClipMapLeafBrushNodeChildrenWire, childOffset) == 0x08u);
    static_assert(offsetof(ClipMapLeafBrushNodeWire, leafBrushCount) == 0x02u);
    static_assert(offsetof(ClipMapLeafBrushNodeWire, contents) == 0x04u);
    static_assert(offsetof(ClipMapLeafBrushNodeWire, data) == 0x08u);
    static_assert(offsetof(ClipMapBrushWire, glassPieceIndex) == 0x02u);
    static_assert(offsetof(ClipMapBrushWire, sides) == 0x04u);
    static_assert(offsetof(ClipMapBrushWire, baseAdjacentSide) == 0x08u);
    static_assert(offsetof(ClipMapBrushWire, axialMaterialNum) == 0x0Cu);
    static_assert(offsetof(ClipMapBrushWire, firstAdjacentSideOffsets) == 0x18u);
    static_assert(offsetof(ClipMapBrushWire, edgeCount) == 0x1Eu);
    static_assert(offsetof(ClipInfoWire, planes) == 0x04u);
    static_assert(offsetof(ClipInfoWire, numMaterials) == 0x08u);
    static_assert(offsetof(ClipInfoWire, materials) == 0x0Cu);
    static_assert(offsetof(ClipInfoWire, numBrushSides) == 0x10u);
    static_assert(offsetof(ClipInfoWire, brushsides) == 0x14u);
    static_assert(offsetof(ClipInfoWire, numBrushEdges) == 0x18u);
    static_assert(offsetof(ClipInfoWire, brushEdges) == 0x1Cu);
    static_assert(offsetof(ClipInfoWire, leafbrushNodesCount) == 0x20u);
    static_assert(offsetof(ClipInfoWire, leafbrushNodes) == 0x24u);
    static_assert(offsetof(ClipInfoWire, numLeafBrushes) == 0x28u);
    static_assert(offsetof(ClipInfoWire, leafbrushes) == 0x2Cu);
    static_assert(offsetof(ClipInfoWire, numBrushes) == 0x30u);
    static_assert(offsetof(ClipInfoWire, brushes) == 0x34u);
    static_assert(offsetof(ClipInfoWire, brushBounds) == 0x38u);
    static_assert(offsetof(ClipInfoWire, brushContents) == 0x3Cu);
    static_assert(offsetof(ClipMapStaticModelWire, origin) == 0x04u);
    static_assert(offsetof(ClipMapStaticModelWire, invScaledAxis) == 0x10u);
    static_assert(offsetof(ClipMapStaticModelWire, absBounds) == 0x34u);
    static_assert(offsetof(ClipMapNodeWire, children) == 0x04u);
    static_assert(offsetof(ClipMapLeafWire, collAabbCount) == 0x02u);
    static_assert(offsetof(ClipMapLeafWire, brushContents) == 0x04u);
    static_assert(offsetof(ClipMapLeafWire, terrainContents) == 0x08u);
    static_assert(offsetof(ClipMapLeafWire, bounds) == 0x0Cu);
    static_assert(offsetof(ClipMapLeafWire, leafBrushNode) == 0x24u);
    static_assert(offsetof(ClipMapCollisionBorderWire, zBase) == 0x0Cu);
    static_assert(offsetof(ClipMapCollisionBorderWire, zSlope) == 0x10u);
    static_assert(offsetof(ClipMapCollisionBorderWire, start) == 0x14u);
    static_assert(offsetof(ClipMapCollisionBorderWire, length) == 0x18u);
    static_assert(offsetof(ClipMapCollisionPartitionWire, borderCount) == 0x01u);
    static_assert(offsetof(ClipMapCollisionPartitionWire, firstVertSegment) == 0x02u);
    static_assert(offsetof(ClipMapCollisionPartitionWire, firstTri) == 0x04u);
    static_assert(offsetof(ClipMapCollisionPartitionWire, borders) == 0x08u);
    static_assert(offsetof(ClipMapCollisionAabbTreeWire, materialIndex) == 0x0Cu);
    static_assert(offsetof(ClipMapCollisionAabbTreeWire, childCount) == 0x0Eu);
    static_assert(offsetof(ClipMapCollisionAabbTreeWire, halfSize) == 0x10u);
    static_assert(offsetof(ClipMapCollisionAabbTreeWire, index) == 0x1Cu);
    static_assert(offsetof(ClipMapModelWire, radius) == 0x18u);
    static_assert(offsetof(ClipMapModelWire, info) == 0x1Cu);
    static_assert(offsetof(ClipMapModelWire, leaf) == 0x20u);
    static_assert(offsetof(ClipMapStageWire, origin) == 0x04u);
    static_assert(offsetof(ClipMapStageWire, triggerIndex) == 0x10u);
    static_assert(offsetof(ClipMapStageWire, sunPrimaryLightIndex) == 0x12u);
    static_assert(offsetof(ClipMapTriggerModelWire, hullCount) == 0x04u);
    static_assert(offsetof(ClipMapTriggerModelWire, firstHull) == 0x06u);
    static_assert(offsetof(ClipMapTriggerHullWire, contents) == 0x18u);
    static_assert(offsetof(ClipMapTriggerHullWire, slabCount) == 0x1Cu);
    static_assert(offsetof(ClipMapTriggerHullWire, firstSlab) == 0x1Eu);
    static_assert(offsetof(ClipMapTriggerSlabWire, midPoint) == 0x0Cu);
    static_assert(offsetof(ClipMapTriggerSlabWire, halfSize) == 0x10u);
    static_assert(offsetof(ClipMapTriggersWire, models) == 0x04u);
    static_assert(offsetof(ClipMapTriggersWire, hullCount) == 0x08u);
    static_assert(offsetof(ClipMapTriggersWire, hulls) == 0x0Cu);
    static_assert(offsetof(ClipMapTriggersWire, slabCount) == 0x10u);
    static_assert(offsetof(ClipMapTriggersWire, slabs) == 0x14u);
    static_assert(offsetof(ClipMapSModelAabbNodeWire, firstChild) == 0x18u);
    static_assert(offsetof(ClipMapSModelAabbNodeWire, childCount) == 0x1Au);
    static_assert(sizeof(ClipMapPlacementWire) == 28u);
    static_assert(sizeof(ClipMapPhysMassWire) == 36u);
    static_assert(offsetof(ClipMapDynEntityDefWire, pose) == 0x04u);
    static_assert(offsetof(ClipMapDynEntityDefWire, xModel) == 0x20u);
    static_assert(offsetof(ClipMapDynEntityDefWire, brushModel) == 0x24u);
    static_assert(offsetof(ClipMapDynEntityDefWire, physicsBrushModel) == 0x26u);
    static_assert(offsetof(ClipMapDynEntityDefWire, destroyFx) == 0x28u);
    static_assert(offsetof(ClipMapDynEntityDefWire, physPreset) == 0x2Cu);
    static_assert(offsetof(ClipMapDynEntityDefWire, health) == 0x30u);
    static_assert(offsetof(ClipMapDynEntityDefWire, hinge) == 0x34u);
    static_assert(offsetof(ClipMapDynEntityDefWire, mass) == 0x38u);
    static_assert(offsetof(ClipMapDynEntityDefWire, contents) == 0x5Cu);
    static_assert(offsetof(ClipMapDynEntityPoseWire, radius) == 0x1Cu);
    static_assert(offsetof(ClipMapDynEntityClientWire, flags) == 0x04u);
    static_assert(offsetof(ClipMapDynEntityClientWire, lightingHandle) == 0x06u);
    static_assert(offsetof(ClipMapDynEntityClientWire, health) == 0x08u);
    static_assert(offsetof(ClipMapDynEntityClientWire, hinge) == 0x0Cu);
    static_assert(offsetof(ClipMapDynEntityCollWire, nextEntInSector) == 0x02u);
    static_assert(offsetof(ClipMapDynEntityCollWire, linkMins) == 0x04u);
    static_assert(offsetof(ClipMapDynEntityCollWire, linkMaxs) == 0x0Cu);

    // The size is verified by the TU24 machine-code read.  Individual
    // offsets below are PC IW5 source references only; they are kept in an
    // independent packed layout so host ABI changes cannot make them appear
    // verified Xenon field positions.
    constexpr std::size_t CLIPMAP_NAME_OFFSET = 0x00u;
    constexpr std::size_t CLIPMAP_IS_IN_USE_OFFSET = 0x04u;
    constexpr std::size_t CLIPMAP_INFO_OFFSET = 0x08u;
    constexpr std::size_t CLIPMAP_PINFO_OFFSET = 0x48u;
    constexpr std::size_t CLIPMAP_NUM_STATIC_MODELS_OFFSET = 0x4Cu;
    constexpr std::size_t CLIPMAP_STATIC_MODEL_LIST_OFFSET = 0x50u;
    constexpr std::size_t CLIPMAP_NUM_NODES_OFFSET = 0x54u;
    constexpr std::size_t CLIPMAP_NODES_OFFSET = 0x58u;
    constexpr std::size_t CLIPMAP_NUM_LEAFS_OFFSET = 0x5Cu;
    constexpr std::size_t CLIPMAP_LEAFS_OFFSET = 0x60u;
    constexpr std::size_t CLIPMAP_VERT_COUNT_OFFSET = 0x64u;
    constexpr std::size_t CLIPMAP_VERTS_OFFSET = 0x68u;
    constexpr std::size_t CLIPMAP_TRI_COUNT_OFFSET = 0x6Cu;
    constexpr std::size_t CLIPMAP_TRI_INDICES_OFFSET = 0x70u;
    constexpr std::size_t CLIPMAP_TRI_EDGE_IS_WALKABLE_OFFSET = 0x74u;
    constexpr std::size_t CLIPMAP_BORDER_COUNT_OFFSET = 0x78u;
    constexpr std::size_t CLIPMAP_BORDERS_OFFSET = 0x7Cu;
    constexpr std::size_t CLIPMAP_PARTITION_COUNT_OFFSET = 0x80u;
    constexpr std::size_t CLIPMAP_PARTITIONS_OFFSET = 0x84u;
    constexpr std::size_t CLIPMAP_AABB_TREE_COUNT_OFFSET = 0x88u;
    constexpr std::size_t CLIPMAP_AABB_TREES_OFFSET = 0x8Cu;
    constexpr std::size_t CLIPMAP_NUM_SUB_MODELS_OFFSET = 0x90u;
    constexpr std::size_t CLIPMAP_CMODELS_OFFSET = 0x94u;
    constexpr std::size_t CLIPMAP_MAP_ENTS_OFFSET = 0x98u;
    constexpr std::size_t CLIPMAP_STAGES_OFFSET = 0x9Cu;
    constexpr std::size_t CLIPMAP_STAGE_COUNT_OFFSET = 0xA0u;
    constexpr std::size_t CLIPMAP_STAGE_TRIGGER_OFFSET = 0xA4u;
    constexpr std::size_t CLIPMAP_SMODEL_NODE_COUNT_OFFSET = 0xBCu;
    constexpr std::size_t CLIPMAP_SMODEL_NODES_OFFSET = 0xC0u;
    constexpr std::size_t CLIPMAP_DYN_ENT_COUNT_OFFSET = 0xC4u;
    constexpr std::size_t CLIPMAP_DYN_ENT_DEF_LIST_OFFSET = 0xC8u;
    constexpr std::size_t CLIPMAP_DYN_ENT_POSE_LIST_OFFSET = 0xD0u;
    constexpr std::size_t CLIPMAP_DYN_ENT_CLIENT_LIST_OFFSET = 0xD8u;
    constexpr std::size_t CLIPMAP_DYN_ENT_COLL_LIST_OFFSET = 0xE0u;
    constexpr std::size_t CLIPMAP_CHECKSUM_OFFSET = 0xE8u;
    constexpr std::size_t CLIPMAP_PADDING_OFFSET = 0xECu;

    static_assert(offsetof(ClipMapWire, name) == CLIPMAP_NAME_OFFSET);
    static_assert(offsetof(ClipMapWire, isInUse) == CLIPMAP_IS_IN_USE_OFFSET);
    static_assert(offsetof(ClipMapWire, info) == CLIPMAP_INFO_OFFSET);
    static_assert(offsetof(ClipMapWire, pInfo) == CLIPMAP_PINFO_OFFSET);
    static_assert(offsetof(ClipMapWire, numStaticModels) == CLIPMAP_NUM_STATIC_MODELS_OFFSET);
    static_assert(offsetof(ClipMapWire, staticModelList) == CLIPMAP_STATIC_MODEL_LIST_OFFSET);
    static_assert(offsetof(ClipMapWire, numNodes) == CLIPMAP_NUM_NODES_OFFSET);
    static_assert(offsetof(ClipMapWire, nodes) == CLIPMAP_NODES_OFFSET);
    static_assert(offsetof(ClipMapWire, numLeafs) == CLIPMAP_NUM_LEAFS_OFFSET);
    static_assert(offsetof(ClipMapWire, leafs) == CLIPMAP_LEAFS_OFFSET);
    static_assert(offsetof(ClipMapWire, vertCount) == CLIPMAP_VERT_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, verts) == CLIPMAP_VERTS_OFFSET);
    static_assert(offsetof(ClipMapWire, triCount) == CLIPMAP_TRI_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, triIndices) == CLIPMAP_TRI_INDICES_OFFSET);
    static_assert(offsetof(ClipMapWire, triEdgeIsWalkable) == CLIPMAP_TRI_EDGE_IS_WALKABLE_OFFSET);
    static_assert(offsetof(ClipMapWire, borderCount) == CLIPMAP_BORDER_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, borders) == CLIPMAP_BORDERS_OFFSET);
    static_assert(offsetof(ClipMapWire, partitionCount) == CLIPMAP_PARTITION_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, partitions) == CLIPMAP_PARTITIONS_OFFSET);
    static_assert(offsetof(ClipMapWire, aabbTreeCount) == CLIPMAP_AABB_TREE_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, aabbTrees) == CLIPMAP_AABB_TREES_OFFSET);
    static_assert(offsetof(ClipMapWire, numSubModels) == CLIPMAP_NUM_SUB_MODELS_OFFSET);
    static_assert(offsetof(ClipMapWire, cmodels) == CLIPMAP_CMODELS_OFFSET);
    static_assert(offsetof(ClipMapWire, mapEnts) == CLIPMAP_MAP_ENTS_OFFSET);
    static_assert(offsetof(ClipMapWire, stages) == CLIPMAP_STAGES_OFFSET);
    static_assert(offsetof(ClipMapWire, stageCount) == CLIPMAP_STAGE_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, stageTrigger) == CLIPMAP_STAGE_TRIGGER_OFFSET);
    static_assert(offsetof(ClipMapWire, smodelNodeCount) == CLIPMAP_SMODEL_NODE_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, smodelNodes) == CLIPMAP_SMODEL_NODES_OFFSET);
    static_assert(offsetof(ClipMapWire, dynEntCount) == CLIPMAP_DYN_ENT_COUNT_OFFSET);
    static_assert(offsetof(ClipMapWire, dynEntDefList) == CLIPMAP_DYN_ENT_DEF_LIST_OFFSET);
    static_assert(offsetof(ClipMapWire, dynEntPoseList) == CLIPMAP_DYN_ENT_POSE_LIST_OFFSET);
    static_assert(offsetof(ClipMapWire, dynEntClientList) == CLIPMAP_DYN_ENT_CLIENT_LIST_OFFSET);
    static_assert(offsetof(ClipMapWire, dynEntCollList) == CLIPMAP_DYN_ENT_COLL_LIST_OFFSET);
    static_assert(offsetof(ClipMapWire, checksum) == CLIPMAP_CHECKSUM_OFFSET);
    static_assert(offsetof(ClipMapWire, padEC) == CLIPMAP_PADDING_OFFSET);

    struct ClipMapPcReferenceLayout
    {
        std::uint32_t name, isInUse;
        std::uint8_t info[64];
        std::uint32_t pInfo;
        std::uint32_t numStaticModels, staticModelList;
        std::uint32_t numNodes, nodes;
        std::uint32_t numLeafs, leafs;
        std::uint32_t vertCount, verts;
        std::int32_t triCount;
        std::uint32_t triIndices, triEdgeIsWalkable;
        std::int32_t borderCount, borders;
        std::int32_t partitionCount, partitions;
        std::int32_t aabbTreeCount, aabbTrees;
        std::uint32_t numSubModels, cmodels, mapEnts, stages;
        std::uint8_t stageCount, stagePadding[3];
        std::uint8_t stageTrigger[24];
        std::uint16_t smodelNodeCount, smodelNodePadding;
        std::uint32_t smodelNodes;
        std::uint16_t dynEntCount[2];
        std::uint32_t dynEntDefList[2], dynEntPoseList[2], dynEntClientList[2], dynEntCollList[2];
        std::uint32_t checksum;
        std::uint8_t padding[20];
    };

    static_assert(sizeof(ClipMapPcReferenceLayout) == CLIPMAP_ROOT_WIRE_SIZE);
#define IW5XENON_CLIPMAP_REFERENCE_ASSERT(field, value) static_assert(offsetof(ClipMapPcReferenceLayout, field) == value)
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(name, CLIPMAP_NAME_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(isInUse, CLIPMAP_IS_IN_USE_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(info, CLIPMAP_INFO_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(pInfo, CLIPMAP_PINFO_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(numStaticModels, CLIPMAP_NUM_STATIC_MODELS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(staticModelList, CLIPMAP_STATIC_MODEL_LIST_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(numNodes, CLIPMAP_NUM_NODES_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(nodes, CLIPMAP_NODES_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(numLeafs, CLIPMAP_NUM_LEAFS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(leafs, CLIPMAP_LEAFS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(vertCount, CLIPMAP_VERT_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(verts, CLIPMAP_VERTS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(triCount, CLIPMAP_TRI_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(triIndices, CLIPMAP_TRI_INDICES_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(triEdgeIsWalkable, CLIPMAP_TRI_EDGE_IS_WALKABLE_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(borderCount, CLIPMAP_BORDER_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(borders, CLIPMAP_BORDERS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(partitionCount, CLIPMAP_PARTITION_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(partitions, CLIPMAP_PARTITIONS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(aabbTreeCount, CLIPMAP_AABB_TREE_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(aabbTrees, CLIPMAP_AABB_TREES_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(numSubModels, CLIPMAP_NUM_SUB_MODELS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(cmodels, CLIPMAP_CMODELS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(mapEnts, CLIPMAP_MAP_ENTS_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(stages, CLIPMAP_STAGES_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(stageCount, CLIPMAP_STAGE_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(stageTrigger, CLIPMAP_STAGE_TRIGGER_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(smodelNodeCount, CLIPMAP_SMODEL_NODE_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(smodelNodes, CLIPMAP_SMODEL_NODES_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(dynEntCount, CLIPMAP_DYN_ENT_COUNT_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(dynEntDefList, CLIPMAP_DYN_ENT_DEF_LIST_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(dynEntPoseList, CLIPMAP_DYN_ENT_POSE_LIST_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(dynEntClientList, CLIPMAP_DYN_ENT_CLIENT_LIST_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(dynEntCollList, CLIPMAP_DYN_ENT_COLL_LIST_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(checksum, CLIPMAP_CHECKSUM_OFFSET);
    IW5XENON_CLIPMAP_REFERENCE_ASSERT(padding, CLIPMAP_PADDING_OFFSET);
#undef IW5XENON_CLIPMAP_REFERENCE_ASSERT

    struct ClipMapPlane
    {
        ClipMapPlaneWire source;
    };

    struct ClipMapMaterial
    {
        ClipMapMaterialWire source;
        const char* name;
        std::int32_t surfaceFlags, contents;
    };

    struct ClipMapLeafBrushNode
    {
        ClipMapLeafBrushNodeWire source;
        std::int16_t leafBrushCount;
        std::uint16_t* leafBrushes;
    };

    struct ClipMapBrushSide
    {
        ClipMapBrushSideWire source;
        ClipMapPlane* plane;
        std::uint16_t materialNum;
        std::uint8_t firstAdjacentSideOffset, edgeCount;
    };

    struct ClipMapBrush
    {
        ClipMapBrushWire source;
        std::uint16_t numSides, glassPieceIndex;
        ClipMapBrushSide* sides;
        std::uint8_t* edge;
        std::int16_t axialMaterialNum[2][3];
        std::uint8_t firstAdjacentSideOffsets[2][3];
        std::uint8_t edgeCount[2][3];
    };

    struct ClipMapBounds
    {
        ClipMapBoundsWire source;
    };

    constexpr std::size_t CLIPMAP_BRUSH_ARRAY_ALIGNMENT = 128u;
    constexpr std::size_t CLIPMAP_BRUSH_STRIDE = 36u;
    constexpr std::size_t CLIPMAP_BOUNDS_ARRAY_ALIGNMENT = 128u;
    constexpr std::size_t CLIPMAP_BOUNDS_STRIDE = 24u;

    struct ClipInfo
    {
        ClipInfoWire source;
        std::int32_t planeCount;
        ClipMapPlane* planes;
        std::uint32_t numMaterials;
        ClipMapMaterial* materials;
        std::uint32_t numBrushSides;
        ClipMapBrushSide* brushsides;
        std::uint32_t numBrushEdges;
        std::uint8_t* brushEdges;
        std::uint32_t leafbrushNodesCount;
        ClipMapLeafBrushNode* leafbrushNodes;
        std::uint32_t numLeafBrushes;
        std::uint16_t* leafbrushes;
        std::uint16_t numBrushes;
        ClipMapBrush* brushes;
        ClipMapBounds* brushBounds;
        std::int32_t* brushContents;
    };

    struct ClipMapStaticModel
    {
        ClipMapStaticModelWire source;
        XModel* xmodel;
    };

    struct ClipMapNode
    {
        ClipMapNodeWire source;
        ClipMapPlane* plane;
        std::int16_t children[2];
    };

    struct ClipMapLeaf
    {
        ClipMapLeafWire source;
        std::uint16_t firstCollAabbIndex, collAabbCount;
        std::int32_t brushContents, terrainContents;
        IW5::Bounds bounds;
        std::int32_t leafBrushNode;
    };

    struct ClipMapCollisionBorder
    {
        ClipMapCollisionBorderWire source;
        float distEq[3], zBase, zSlope, start, length;
    };

    struct ClipMapCollisionPartition
    {
        ClipMapCollisionPartitionWire source;
        std::uint8_t triCount, borderCount, firstVertSegment;
        std::int32_t firstTri;
        ClipMapCollisionBorder* borders;
    };

    struct ClipMapCollisionAabbTree
    {
        ClipMapCollisionAabbTreeWire source;
        float midPoint[3], halfSize[3];
        std::uint16_t materialIndex, childCount;
        std::int32_t index;
    };

    struct ClipMapModel
    {
        ClipMapModelWire source;
        IW5::Bounds bounds;
        float radius;
        ClipInfo* info;
        ClipMapLeaf leaf;
    };

    struct ClipMapStage
    {
        ClipMapStageWire source;
        const char* name;
        float origin[3];
        std::uint16_t triggerIndex;
        std::uint8_t sunPrimaryLightIndex;
    };

    struct ClipMapTriggerModel
    {
        ClipMapTriggerModelWire source;
        std::int32_t contents;
        std::uint16_t hullCount, firstHull;
    };

    struct ClipMapTriggerHull
    {
        ClipMapTriggerHullWire source;
        IW5::Bounds bounds;
        std::int32_t contents;
        std::uint16_t slabCount, firstSlab;
    };

    struct ClipMapTriggerSlab
    {
        ClipMapTriggerSlabWire source;
        float dir[3], midPoint, halfSize;
    };

    struct ClipMapTriggers
    {
        ClipMapTriggersWire source;
        std::uint32_t count;
        ClipMapTriggerModel* models;
        std::uint32_t hullCount;
        ClipMapTriggerHull* hulls;
        std::uint32_t slabCount;
        ClipMapTriggerSlab* slabs;
    };

    struct ClipMapSModelAabbNode
    {
        ClipMapSModelAabbNodeWire source;
        IW5::Bounds bounds;
        std::uint16_t firstChild, childCount;
    };

    struct ClipMapDynEntityDef
    {
        ClipMapDynEntityDefWire source;
        IW5::DynEntityType type;
        IW5::GfxPlacement pose;
        XModel* xModel;
        std::uint16_t brushModel, physicsBrushModel;
        FxEffectDef* destroyFx;
        IW5::PhysPreset* physPreset;
        std::int32_t health;
        IW5::DynEntityHingeDef* hinge;
        IW5::PhysMass mass;
        std::int32_t contents;
    };

    struct ClipMapDynEntityPose
    {
        ClipMapDynEntityPoseWire source;
    };

    struct ClipMapDynEntityClient
    {
        ClipMapDynEntityClientWire source;
    };

    struct ClipMapDynEntityColl
    {
        ClipMapDynEntityCollWire source;
    };

    struct ClipMap
    {
        ClipMapWire source;
        const char* name;
        std::int32_t isInUse;
        ClipInfo info;
        ClipInfo* pInfo;
        std::uint32_t numStaticModels;
        ClipMapStaticModel* staticModelList;
        std::uint32_t numNodes;
        ClipMapNode* nodes;
        std::uint32_t numLeafs;
        ClipMapLeaf* leafs;
        std::uint32_t vertCount;
        float (*verts)[3];
        std::int32_t triCount;
        std::uint16_t* triIndices;
        std::uint8_t* triEdgeIsWalkable;
        std::int32_t borderCount;
        ClipMapCollisionBorder* borders;
        std::int32_t partitionCount;
        ClipMapCollisionPartition* partitions;
        std::int32_t aabbTreeCount;
        ClipMapCollisionAabbTree* aabbTrees;
        std::uint32_t numSubModels;
        ClipMapModel* cmodels;
        IW5::MapEnts* mapEnts;
        ClipMapStage* stages;
        std::uint8_t stageCount;
        ClipMapTriggers stageTrigger;
        std::uint16_t smodelNodeCount;
        ClipMapSModelAabbNode* smodelNodes;
        std::uint16_t dynEntCount[2];
        ClipMapDynEntityDef* dynEntDefList[2];
        ClipMapDynEntityPose* dynEntPoseList[2];
        ClipMapDynEntityClient* dynEntClientList[2];
        ClipMapDynEntityColl* dynEntCollList[2];
        std::uint32_t checksum;
    };

    using clipMap_t = ClipMap;

    // TU24 AddonMapEnts: a 52-byte root. Brush models are 56-byte records without pointers and
    // stay in wire form.
    struct AddonMapEntsRecord
    {
        StoredPointer name;
        StoredPointer entityString;
        StoredU32 numEntityChars;
        ClipMapTriggersWire trigger;
        StoredPointer info;
        StoredU32 numSubModels;
        StoredPointer cmodels;
        StoredPointer models;
    };

    static_assert(sizeof(AddonMapEntsRecord) == 52u);
    static_assert(offsetof(AddonMapEntsRecord, numEntityChars) == 0x08u);
    static_assert(offsetof(AddonMapEntsRecord, trigger) == 0x0Cu);
    static_assert(offsetof(AddonMapEntsRecord, info) == 0x24u);
    static_assert(offsetof(AddonMapEntsRecord, numSubModels) == 0x28u);
    static_assert(offsetof(AddonMapEntsRecord, cmodels) == 0x2Cu);
    static_assert(offsetof(AddonMapEntsRecord, models) == 0x30u);

    constexpr std::size_t ADDON_MAP_ENTS_WIRE_SIZE = sizeof(AddonMapEntsRecord);
    constexpr std::size_t GFX_BRUSH_MODEL_WIRE_SIZE = 56u;

    struct AddonMapEnts
    {
        AddonMapEntsRecord source;
        const char* name;
        char* entityString;
        std::int32_t numEntityChars;
        IW5::MapTriggers trigger;
        ClipInfo* info;
        std::uint32_t numSubModels;
        ClipMapModel* cmodels;
        std::uint8_t* models;
    };
} // namespace IW5Xenon
