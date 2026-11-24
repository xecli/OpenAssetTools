#pragma once
#include "Game/IW5Xenon/ImageTypesIW5Xenon.h"
#include "Game/IW5Xenon/MaterialTypesIW5Xenon.h"
#include "Game/IW5Xenon/ModelTypesIW5Xenon.h"
#include "Game/IW5Xenon/StoredValueIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // The records of a GfxWorld as the fastfile stores them (the game's GfxWorld and the structures it holds). Runtime
    // members (D3D resources, textures and buffers the game fills after loading) are stored but not read by the tools.
    struct GfxWorldBoundsRecord
    {
        StoredFloat midPoint[3];
        StoredFloat halfSize[3];
    };

    struct GfxSkyRecord
    {
        StoredU32 skySurfCount;
        StoredPointer skyStartSurfs;
        StoredPointer skyImage;
        std::uint8_t skySamplerState;
        std::uint8_t pad0D[3];
    };

    struct GfxAabbTreeRecord
    {
        GfxWorldBoundsRecord bounds;
        StoredU16 childCount;
        StoredU16 surfaceCount;
        StoredU16 startSurfIndex;
        StoredU16 smodelIndexCount;
        StoredPointer smodelIndexes;
        StoredI32 childrenOffset;
    };

    struct GfxCellTreeRecord
    {
        StoredPointer aabbTree;
    };

    struct GfxPortalRecord
    {
        // GfxPortalWritable: runtime state.
        std::uint8_t isQueued;
        std::uint8_t isAncestor;
        std::uint8_t recursionDepth;
        std::uint8_t hullPointCount;
        StoredPointer hullPoints;
        StoredPointer queuedParent;
        StoredFloat plane[4];
        StoredPointer vertices;
        StoredU16 cellIndex;
        std::uint8_t vertexCount;
        std::uint8_t pad23;
        StoredFloat hullAxis[2][3];
    };

    struct GfxCellRecord
    {
        GfxWorldBoundsRecord bounds;
        StoredU32 portalCount;
        StoredPointer portals;
        std::uint8_t reflectionProbeCount;
        std::uint8_t pad21[3];
        StoredPointer reflectionProbes;
        std::uint8_t reflectionProbeReferenceCount;
        std::uint8_t pad29[3];
        StoredPointer reflectionProbeReferences;
    };

    struct GfxReflectionImageRecord
    {
        StoredPointer image;
    };

    struct GfxLightmapArrayRecord
    {
        StoredPointer primary;
        StoredPointer secondary;
    };

    // A D3D vertex or index buffer header the game fills in at run time; its eight words are not interpreted.
    struct GfxWorldD3DBufferRecord
    {
        StoredU32 words[8];
    };

    struct GfxWorldDrawRecord
    {
        StoredU32 reflectionProbeCount;
        StoredPointer reflectionProbes;
        StoredPointer reflectionProbeOrigins;
        StoredPointer reflectionProbeTextures;
        StoredU32 reflectionProbeReferenceCount;
        StoredPointer reflectionProbeReferenceOrigins;
        StoredPointer reflectionProbeReferences;
        StoredU32 lightmapCount;
        StoredPointer lightmaps;
        StoredPointer lightmapPrimaryTextures;
        StoredPointer lightmapSecondaryTextures;
        StoredPointer lightmapOverridePrimary;
        StoredPointer lightmapOverrideSecondary;
        StoredU32 vertexCount;
        StoredPointer vertices;
        GfxWorldD3DBufferRecord worldVb;
        StoredU32 vertexLayerDataSize;
        StoredPointer vertexLayerData;
        GfxWorldD3DBufferRecord layerVb;
        StoredU32 indexCount;
        StoredPointer indices;
        GfxWorldD3DBufferRecord indexBuffer;
    };

    struct GfxLightGridRecord
    {
        std::uint8_t hasLightRegions;
        std::uint8_t useSkyForLowZ;
        std::uint8_t pad02[2];
        StoredU32 lastSunPrimaryLightIndex;
        StoredU16 mins[3];
        StoredU16 maxs[3];
        StoredU32 rowAxis;
        StoredU32 colAxis;
        StoredPointer rowDataStart;
        StoredU32 rawRowDataSize;
        StoredPointer rawRowData;
        StoredU32 entryCount;
        StoredPointer entries;
        StoredU32 colorCount;
        StoredPointer colors;
    };

    struct GfxMaterialMemoryRecord
    {
        StoredPointer material;
        StoredI32 memory;
    };

    struct GfxSunFlareRecord
    {
        std::uint8_t hasValidData;
        std::uint8_t pad01[3];
        StoredPointer spriteMaterial;
        StoredPointer flareMaterial;
        StoredFloat spriteSize;
        StoredFloat flareMinSize;
        StoredFloat flareMinDot;
        StoredFloat flareMaxSize;
        StoredFloat flareMaxDot;
        StoredFloat flareMaxAlpha;
        StoredI32 flareFadeInTime;
        StoredI32 flareFadeOutTime;
        StoredFloat blindMinDot;
        StoredFloat blindMaxDot;
        StoredFloat blindMaxDarken;
        StoredI32 blindFadeInTime;
        StoredI32 blindFadeOutTime;
        StoredFloat glareMinDot;
        StoredFloat glareMaxDot;
        StoredFloat glareMaxLighten;
        StoredI32 glareFadeInTime;
        StoredI32 glareFadeOutTime;
        StoredFloat sunFxPosition[3];
    };

    struct GfxShadowGeometryRecord
    {
        StoredU16 surfaceCount;
        StoredU16 smodelCount;
        StoredPointer sortedSurfIndex;
        StoredPointer smodelIndex;
    };

    struct GfxLightRegionHullRecord
    {
        StoredFloat kdopMidPoint[9];
        StoredFloat kdopHalfSize[9];
        StoredU32 axisCount;
        StoredPointer axis;
    };

    struct GfxLightRegionRecord
    {
        StoredU32 hullCount;
        StoredPointer hulls;
    };

    struct GfxSurfaceRecord
    {
        StoredU32 vertexLayerData;
        StoredU32 firstVertex;
        StoredU16 vertexCount;
        StoredU16 triCount;
        StoredU32 baseIndex;
        StoredPointer material;
        std::uint8_t lightmapIndex;
        std::uint8_t reflectionProbeIndex;
        std::uint8_t primaryLightIndex;
        std::uint8_t flags;
    };

    struct GfxStaticModelDrawInstRecord
    {
        StoredFloat origin[3];
        StoredU32 axis[3];
        StoredFloat scale;
        StoredPointer model;
        StoredU16 cullDist;
        StoredU16 lightingHandle;
        std::uint8_t reflectionProbeIndex;
        std::uint8_t primaryLightIndex;
        std::uint8_t flags;
        std::uint8_t firstMtlSkinIndex;
        std::uint8_t groundLighting[4];
    };

    struct GfxWorldDpvsStaticRecord
    {
        StoredU32 smodelCount;
        StoredU32 staticSurfaceCount;
        StoredU32 litOpaqueSurfsBegin;
        StoredU32 litOpaqueSurfsEnd;
        StoredU32 litTransSurfsBegin;
        StoredU32 litTransSurfsEnd;
        StoredU32 shadowCasterSurfsBegin;
        StoredU32 shadowCasterSurfsEnd;
        StoredU32 emissiveSurfsBegin;
        StoredU32 emissiveSurfsEnd;
        StoredU32 smodelVisDataCount;
        StoredU32 surfaceVisDataCount;
        StoredPointer smodelVisData[3];
        StoredPointer surfaceVisData[3];
        StoredPointer sortedSurfIndex;
        StoredPointer smodelInsts;
        StoredPointer surfaces;
        StoredPointer surfacesBounds;
        StoredPointer smodelDrawInsts;
        StoredPointer surfaceMaterials;
        StoredPointer surfaceCastsSunShadow;
        StoredI32 usageCount;
    };

    struct GfxWorldDpvsDynamicRecord
    {
        StoredU32 dynEntClientWordCount[2];
        StoredU32 dynEntClientCount[2];
        StoredPointer dynEntCellBits[2];
        StoredPointer dynEntVisData[2][3];
    };

    struct GfxWorldRecord
    {
        StoredPointer name;
        StoredPointer baseName;
        StoredU32 planeCount;
        StoredU32 nodeCount;
        StoredU32 surfaceCount;
        StoredU32 skyCount;
        StoredPointer skies;
        StoredU32 lastSunPrimaryLightIndex;
        StoredU32 primaryLightCount;
        StoredU32 sortKeyLitDecal;
        StoredU32 sortKeyEffectDecal;
        StoredU32 sortKeyEffectAuto;
        StoredU32 sortKeyDistortion;
        // GfxWorldDpvsPlanes.
        StoredU32 cellCount;
        StoredPointer planes;
        StoredPointer nodes;
        StoredPointer sceneEntCellBits;
        StoredPointer aabbTreeCounts;
        StoredPointer aabbTrees;
        StoredPointer cells;
        GfxWorldDrawRecord draw;
        GfxLightGridRecord lightGrid;
        StoredU32 modelCount;
        StoredPointer models;
        GfxWorldBoundsRecord bounds;
        StoredU32 checksum;
        StoredU32 materialMemoryCount;
        StoredPointer materialMemory;
        GfxSunFlareRecord sun;
        StoredFloat outdoorLookupMatrix[4][4];
        StoredPointer outdoorImage;
        StoredPointer cellCasterBits;
        StoredPointer cellHasSunLitSurfsBits;
        StoredPointer sceneDynModel;
        StoredPointer sceneDynBrush;
        StoredPointer primaryLightEntityShadowVis;
        StoredPointer primaryLightDynEntShadowVis[2];
        StoredPointer nonSunPrimaryLightForModelDynEnt;
        StoredPointer shadowGeom;
        StoredPointer lightRegion;
        GfxWorldDpvsStaticRecord dpvs;
        GfxWorldDpvsDynamicRecord dpvsDyn;
        StoredU32 mapVtxChecksum;
        StoredU32 heroOnlyLightCount;
        StoredPointer heroOnlyLights;
        std::uint8_t fogTypesAllowed;
        std::uint8_t pad2D1[3];
    };

    static_assert(sizeof(GfxWorldBoundsRecord) == 24u);
    static_assert(sizeof(GfxSkyRecord) == 16u);
    static_assert(offsetof(GfxSkyRecord, skyStartSurfs) == 0x04u);
    static_assert(offsetof(GfxSkyRecord, skyImage) == 0x08u);
    static_assert(offsetof(GfxSkyRecord, skySamplerState) == 0x0Cu);
    static_assert(sizeof(GfxAabbTreeRecord) == 40u);
    static_assert(offsetof(GfxAabbTreeRecord, childCount) == 0x18u);
    static_assert(offsetof(GfxAabbTreeRecord, smodelIndexCount) == 0x1Eu);
    static_assert(offsetof(GfxAabbTreeRecord, smodelIndexes) == 0x20u);
    static_assert(offsetof(GfxAabbTreeRecord, childrenOffset) == 0x24u);
    static_assert(sizeof(GfxCellTreeRecord) == 4u);
    static_assert(sizeof(GfxPortalRecord) == 60u);
    static_assert(offsetof(GfxPortalRecord, plane) == 0x0Cu);
    static_assert(offsetof(GfxPortalRecord, vertices) == 0x1Cu);
    static_assert(offsetof(GfxPortalRecord, cellIndex) == 0x20u);
    static_assert(offsetof(GfxPortalRecord, vertexCount) == 0x22u);
    static_assert(offsetof(GfxPortalRecord, hullAxis) == 0x24u);
    static_assert(sizeof(GfxCellRecord) == 48u);
    static_assert(offsetof(GfxCellRecord, portalCount) == 0x18u);
    static_assert(offsetof(GfxCellRecord, portals) == 0x1Cu);
    static_assert(offsetof(GfxCellRecord, reflectionProbeCount) == 0x20u);
    static_assert(offsetof(GfxCellRecord, reflectionProbes) == 0x24u);
    static_assert(offsetof(GfxCellRecord, reflectionProbeReferenceCount) == 0x28u);
    static_assert(offsetof(GfxCellRecord, reflectionProbeReferences) == 0x2Cu);
    static_assert(sizeof(GfxReflectionImageRecord) == 4u);
    static_assert(sizeof(GfxLightmapArrayRecord) == 8u);
    static_assert(sizeof(GfxWorldD3DBufferRecord) == 32u);
    static_assert(sizeof(GfxWorldDrawRecord) == 172u);
    static_assert(offsetof(GfxWorldDrawRecord, reflectionProbeReferenceCount) == 0x10u);
    static_assert(offsetof(GfxWorldDrawRecord, lightmapCount) == 0x1Cu);
    static_assert(offsetof(GfxWorldDrawRecord, lightmapOverridePrimary) == 0x2Cu);
    static_assert(offsetof(GfxWorldDrawRecord, vertexCount) == 0x34u);
    static_assert(offsetof(GfxWorldDrawRecord, vertices) == 0x38u);
    static_assert(offsetof(GfxWorldDrawRecord, vertexLayerDataSize) == 0x5Cu);
    static_assert(offsetof(GfxWorldDrawRecord, vertexLayerData) == 0x60u);
    static_assert(offsetof(GfxWorldDrawRecord, indexCount) == 0x84u);
    static_assert(offsetof(GfxWorldDrawRecord, indices) == 0x88u);
    static_assert(offsetof(GfxWorldDrawRecord, indexBuffer) == 0x8Cu);
    static_assert(sizeof(GfxLightGridRecord) == 56u);
    static_assert(offsetof(GfxLightGridRecord, lastSunPrimaryLightIndex) == 0x04u);
    static_assert(offsetof(GfxLightGridRecord, mins) == 0x08u);
    static_assert(offsetof(GfxLightGridRecord, maxs) == 0x0Eu);
    static_assert(offsetof(GfxLightGridRecord, rowAxis) == 0x14u);
    static_assert(offsetof(GfxLightGridRecord, rowDataStart) == 0x1Cu);
    static_assert(offsetof(GfxLightGridRecord, rawRowData) == 0x24u);
    static_assert(offsetof(GfxLightGridRecord, entries) == 0x2Cu);
    static_assert(offsetof(GfxLightGridRecord, colors) == 0x34u);
    static_assert(sizeof(GfxMaterialMemoryRecord) == 8u);
    static_assert(sizeof(GfxSunFlareRecord) == 96u);
    static_assert(offsetof(GfxSunFlareRecord, spriteMaterial) == 0x04u);
    static_assert(offsetof(GfxSunFlareRecord, flareMaterial) == 0x08u);
    static_assert(offsetof(GfxSunFlareRecord, sunFxPosition) == 0x54u);
    static_assert(sizeof(GfxShadowGeometryRecord) == 12u);
    static_assert(offsetof(GfxShadowGeometryRecord, sortedSurfIndex) == 0x04u);
    static_assert(sizeof(GfxLightRegionHullRecord) == 80u);
    static_assert(offsetof(GfxLightRegionHullRecord, axisCount) == 0x48u);
    static_assert(offsetof(GfxLightRegionHullRecord, axis) == 0x4Cu);
    static_assert(sizeof(GfxLightRegionRecord) == 8u);
    static_assert(sizeof(GfxSurfaceRecord) == 24u);
    static_assert(offsetof(GfxSurfaceRecord, vertexCount) == 0x08u);
    static_assert(offsetof(GfxSurfaceRecord, baseIndex) == 0x0Cu);
    static_assert(offsetof(GfxSurfaceRecord, material) == 0x10u);
    static_assert(offsetof(GfxSurfaceRecord, lightmapIndex) == 0x14u);
    static_assert(sizeof(GfxStaticModelDrawInstRecord) == 44u);
    static_assert(offsetof(GfxStaticModelDrawInstRecord, scale) == 0x18u);
    static_assert(offsetof(GfxStaticModelDrawInstRecord, model) == 0x1Cu);
    static_assert(offsetof(GfxStaticModelDrawInstRecord, cullDist) == 0x20u);
    static_assert(offsetof(GfxStaticModelDrawInstRecord, groundLighting) == 0x28u);
    static_assert(sizeof(GfxWorldDpvsStaticRecord) == 104u);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, smodelVisDataCount) == 0x28u);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, surfaceVisDataCount) == 0x2Cu);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, smodelVisData) == 0x30u);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, surfaceVisData) == 0x3Cu);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, sortedSurfIndex) == 0x48u);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, surfaces) == 0x50u);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, smodelDrawInsts) == 0x58u);
    static_assert(offsetof(GfxWorldDpvsStaticRecord, surfaceCastsSunShadow) == 0x60u);
    static_assert(sizeof(GfxWorldDpvsDynamicRecord) == 48u);
    static_assert(offsetof(GfxWorldDpvsDynamicRecord, dynEntClientCount) == 0x08u);
    static_assert(offsetof(GfxWorldDpvsDynamicRecord, dynEntCellBits) == 0x10u);
    static_assert(offsetof(GfxWorldDpvsDynamicRecord, dynEntVisData) == 0x18u);
    static_assert(sizeof(GfxWorldRecord) == 724u);
    static_assert(offsetof(GfxWorldRecord, planeCount) == 0x008u);
    static_assert(offsetof(GfxWorldRecord, nodeCount) == 0x00Cu);
    static_assert(offsetof(GfxWorldRecord, surfaceCount) == 0x010u);
    static_assert(offsetof(GfxWorldRecord, skyCount) == 0x014u);
    static_assert(offsetof(GfxWorldRecord, skies) == 0x018u);
    static_assert(offsetof(GfxWorldRecord, lastSunPrimaryLightIndex) == 0x01Cu);
    static_assert(offsetof(GfxWorldRecord, primaryLightCount) == 0x020u);
    static_assert(offsetof(GfxWorldRecord, cellCount) == 0x034u);
    static_assert(offsetof(GfxWorldRecord, planes) == 0x038u);
    static_assert(offsetof(GfxWorldRecord, nodes) == 0x03Cu);
    static_assert(offsetof(GfxWorldRecord, sceneEntCellBits) == 0x040u);
    static_assert(offsetof(GfxWorldRecord, aabbTreeCounts) == 0x044u);
    static_assert(offsetof(GfxWorldRecord, aabbTrees) == 0x048u);
    static_assert(offsetof(GfxWorldRecord, cells) == 0x04Cu);
    static_assert(offsetof(GfxWorldRecord, draw) == 0x050u);
    static_assert(offsetof(GfxWorldRecord, lightGrid) == 0x0FCu);
    static_assert(offsetof(GfxWorldRecord, modelCount) == 0x134u);
    static_assert(offsetof(GfxWorldRecord, models) == 0x138u);
    static_assert(offsetof(GfxWorldRecord, bounds) == 0x13Cu);
    static_assert(offsetof(GfxWorldRecord, checksum) == 0x154u);
    static_assert(offsetof(GfxWorldRecord, materialMemoryCount) == 0x158u);
    static_assert(offsetof(GfxWorldRecord, materialMemory) == 0x15Cu);
    static_assert(offsetof(GfxWorldRecord, sun) == 0x160u);
    static_assert(offsetof(GfxWorldRecord, outdoorLookupMatrix) == 0x1C0u);
    static_assert(offsetof(GfxWorldRecord, outdoorImage) == 0x200u);
    static_assert(offsetof(GfxWorldRecord, cellCasterBits) == 0x204u);
    static_assert(offsetof(GfxWorldRecord, nonSunPrimaryLightForModelDynEnt) == 0x220u);
    static_assert(offsetof(GfxWorldRecord, shadowGeom) == 0x224u);
    static_assert(offsetof(GfxWorldRecord, lightRegion) == 0x228u);
    static_assert(offsetof(GfxWorldRecord, dpvs) == 0x22Cu);
    static_assert(offsetof(GfxWorldRecord, dpvsDyn) == 0x294u);
    static_assert(offsetof(GfxWorldRecord, mapVtxChecksum) == 0x2C4u);
    static_assert(offsetof(GfxWorldRecord, heroOnlyLightCount) == 0x2C8u);
    static_assert(offsetof(GfxWorldRecord, heroOnlyLights) == 0x2CCu);
    static_assert(offsetof(GfxWorldRecord, fogTypesAllowed) == 0x2D0u);

    // Each structure holds its stored record and, apart from it, the host pointers its pointer words resolve to.
    struct GfxWorldBuffer
    {
        std::uint8_t* data;
        size_t bytes;
    };

    template<typename T> struct GfxWorldArray
    {
        T* data;
        std::uint32_t count;
    };

    struct GfxWorldSky
    {
        GfxSkyRecord record;
        GfxWorldBuffer surfaceIndices;
        Image* image;
    };

    struct GfxWorldAabb
    {
        GfxAabbTreeRecord record;
        GfxWorldBuffer modelIndices;
    };

    struct GfxWorldCellTree
    {
        GfxCellTreeRecord record;
        GfxWorldArray<GfxWorldAabb> trees;
    };

    struct GfxWorldPortal
    {
        GfxPortalRecord record;
        GfxWorldBuffer vertices;
    };

    struct GfxWorldCell
    {
        GfxCellRecord record;
        GfxWorldArray<GfxWorldPortal> portals;
        GfxWorldBuffer probeIndices[2];
    };

    struct GfxWorldImageReference
    {
        GfxReflectionImageRecord record;
        Image* image;
    };

    struct GfxWorldLightmap
    {
        GfxLightmapArrayRecord record;
        Image* images[2];
    };

    struct GfxWorldDraw
    {
        GfxWorldDrawRecord record;
        GfxWorldArray<GfxWorldImageReference> reflectionImages;
        GfxWorldBuffer reflectionOrigins;
        GfxWorldBuffer probeReferenceOrigins;
        GfxWorldBuffer probeReferences;
        GfxWorldArray<GfxWorldLightmap> lightmaps;
        GfxWorldBuffer runtimeTextures[3];
        Image* additionalImages[2];
        GfxWorldBuffer vertices;
        GfxWorldBuffer vertexLayers;
        GfxWorldBuffer indices;
    };

    struct GfxWorldLightGrid
    {
        GfxLightGridRecord record;
        GfxWorldBuffer rowStarts;
        GfxWorldBuffer rawRows;
        GfxWorldBuffer entries;
        GfxWorldBuffer colors;
    };

    struct GfxWorldMaterialMemory
    {
        GfxMaterialMemoryRecord record;
        Material* material;
    };

    struct GfxWorldShadow
    {
        GfxShadowGeometryRecord record;
        GfxWorldBuffer indices[2];
    };

    struct GfxWorldLightHull
    {
        GfxLightRegionHullRecord record;
        GfxWorldBuffer axes;
    };

    struct GfxWorldLightRegion
    {
        GfxLightRegionRecord record;
        GfxWorldArray<GfxWorldLightHull> hulls;
    };

    struct GfxWorldSurface
    {
        GfxSurfaceRecord record;
        Material* material;
    };

    static_assert(offsetof(GfxWorldSurface, material) == 24u);

    struct GfxWorldModelDraw
    {
        GfxStaticModelDrawInstRecord record;
        XModel* model;
    };

    struct GfxWorldStaticVisibility
    {
        GfxWorldDpvsStaticRecord record;
        GfxWorldBuffer runtimeVisibility[6];
        GfxWorldBuffer sortedSurfaceIndices;
        GfxWorldBuffer modelInstances;
        GfxWorldArray<GfxWorldSurface> surfaces;
        GfxWorldBuffer surfaceBounds;
        GfxWorldArray<GfxWorldModelDraw> models;
        GfxWorldBuffer runtimeSurfaceMaterials;
        GfxWorldBuffer runtimeSurfaceBits;
    };

    struct GfxWorldDynamicVisibility
    {
        GfxWorldDpvsDynamicRecord record;
        GfxWorldBuffer runtime[8];
    };

    struct GfxWorld
    {
        GfxWorldRecord record;
        const char* name;
        const char* baseName;
        GfxWorldArray<GfxWorldSky> skies;
        GfxWorldBuffer planes;
        GfxWorldBuffer nodes;
        GfxWorldBuffer runtimeSceneBits;
        GfxWorldBuffer cellTreeCounts;
        GfxWorldArray<GfxWorldCellTree> cellTrees;
        GfxWorldArray<GfxWorldCell> cells;
        GfxWorldDraw draw;
        GfxWorldLightGrid lightGrid;
        GfxWorldBuffer brushModels;
        GfxWorldArray<GfxWorldMaterialMemory> materialMemory;
        Material* sunMaterials[2];
        Image* outdoorImage;
        GfxWorldBuffer runtimeLighting[8];
        GfxWorldArray<GfxWorldShadow> shadows;
        GfxWorldArray<GfxWorldLightRegion> lightRegions;
        GfxWorldStaticVisibility staticVisibility;
        GfxWorldDynamicVisibility dynamicVisibility;
        GfxWorldBuffer heroLights;
    };
} // namespace IW5Xenon
