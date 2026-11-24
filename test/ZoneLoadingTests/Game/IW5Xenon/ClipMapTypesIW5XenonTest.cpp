#include "Game/IW5Xenon/ClipMapTypesIW5Xenon.h"

#include <catch2/catch_test_macros.hpp>

using namespace IW5Xenon;

TEST_CASE("IW5 Xenon ClipMap wire records retain verified serialized sizes", "[iw5][xbox][types]")
{
    STATIC_REQUIRE(sizeof(ClipMapWire) == CLIPMAP_ROOT_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipInfoWire) == CLIPINFO_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapPlaneWire) == CLIPMAP_PLANE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapMaterialWire) == CLIPMAP_MATERIAL_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapBrushSideWire) == CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapLeafBrushNodeWire) == CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapBrushWire) == CLIPMAP_BRUSH_WIRE_SIZE);
    STATIC_REQUIRE(CLIPMAP_BRUSH_ARRAY_ALIGNMENT == 128u);
    STATIC_REQUIRE(CLIPMAP_BOUNDS_ARRAY_ALIGNMENT == 128u);
    STATIC_REQUIRE(sizeof(ClipMapStaticModelWire) == CLIPMAP_STATIC_MODEL_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapNodeWire) == CLIPMAP_NODE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapLeafWire) == CLIPMAP_LEAF_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapCollisionBorderWire) == CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapCollisionPartitionWire) == CLIPMAP_COLLISION_PARTITION_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapCollisionAabbTreeWire) == CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapModelWire) == CLIPMAP_MODEL_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapStageWire) == CLIPMAP_STAGE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapTriggerModelWire) == CLIPMAP_TRIGGER_MODEL_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapTriggerHullWire) == CLIPMAP_TRIGGER_HULL_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapTriggerSlabWire) == CLIPMAP_TRIGGER_SLAB_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapTriggersWire) == CLIPMAP_TRIGGERS_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapSModelAabbNodeWire) == CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapDynEntityDefWire) == CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapDynEntityPoseWire) == CLIPMAP_DYN_ENTITY_POSE_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapDynEntityClientWire) == CLIPMAP_DYN_ENTITY_CLIENT_WIRE_SIZE);
    STATIC_REQUIRE(sizeof(ClipMapDynEntityCollWire) == CLIPMAP_DYN_ENTITY_COLL_WIRE_SIZE);
}

TEST_CASE("IW5 Xenon ClipMap root exposes the recovered PC field offsets", "[iw5][xbox][types]")
{
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, name) == CLIPMAP_NAME_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, isInUse) == CLIPMAP_IS_IN_USE_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, info) == CLIPMAP_INFO_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, pInfo) == CLIPMAP_PINFO_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, numStaticModels) == CLIPMAP_NUM_STATIC_MODELS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, staticModelList) == CLIPMAP_STATIC_MODEL_LIST_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, numNodes) == CLIPMAP_NUM_NODES_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, nodes) == CLIPMAP_NODES_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, numLeafs) == CLIPMAP_NUM_LEAFS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, leafs) == CLIPMAP_LEAFS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, vertCount) == CLIPMAP_VERT_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, verts) == CLIPMAP_VERTS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, triCount) == CLIPMAP_TRI_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, triIndices) == CLIPMAP_TRI_INDICES_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, triEdgeIsWalkable) == CLIPMAP_TRI_EDGE_IS_WALKABLE_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, borderCount) == CLIPMAP_BORDER_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, borders) == CLIPMAP_BORDERS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, partitionCount) == CLIPMAP_PARTITION_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, partitions) == CLIPMAP_PARTITIONS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, aabbTreeCount) == CLIPMAP_AABB_TREE_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, aabbTrees) == CLIPMAP_AABB_TREES_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, numSubModels) == CLIPMAP_NUM_SUB_MODELS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, cmodels) == CLIPMAP_CMODELS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, mapEnts) == CLIPMAP_MAP_ENTS_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, stages) == CLIPMAP_STAGES_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, stageCount) == CLIPMAP_STAGE_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, stageTrigger) == CLIPMAP_STAGE_TRIGGER_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, smodelNodeCount) == CLIPMAP_SMODEL_NODE_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, smodelNodes) == CLIPMAP_SMODEL_NODES_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, dynEntCount) == CLIPMAP_DYN_ENT_COUNT_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, dynEntDefList) == CLIPMAP_DYN_ENT_DEF_LIST_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, dynEntPoseList) == CLIPMAP_DYN_ENT_POSE_LIST_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, dynEntClientList) == CLIPMAP_DYN_ENT_CLIENT_LIST_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, dynEntCollList) == CLIPMAP_DYN_ENT_COLL_LIST_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, checksum) == CLIPMAP_CHECKSUM_OFFSET);
    STATIC_REQUIRE(offsetof(ClipMapPcReferenceLayout, padding) == CLIPMAP_PADDING_OFFSET);
}
