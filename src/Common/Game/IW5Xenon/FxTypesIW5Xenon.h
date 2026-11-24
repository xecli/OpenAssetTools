#pragma once
#include "LightDefTypesIW5Xenon.h"
#include "ModelTypesIW5Xenon.h"
#include "StoredValueIW5Xenon.h"

namespace IW5Xenon
{
    struct FxVisual
    {
        std::uint32_t sourceSelector;
        Material* material;
        XModel* model;
        LightDef* light;
        const char* name;
    };

    // The effect records as the fastfile stores them (the game's FxEffectDef, FxElemDef and FxTrailDef).
    struct FxIntRangeRecord
    {
        StoredI32 base;
        StoredI32 amplitude;
    };

    struct FxFloatRangeRecord
    {
        StoredFloat base;
        StoredFloat amplitude;
    };

    struct FxElemAtlasRecord
    {
        std::uint8_t behavior;
        std::uint8_t index;
        std::uint8_t fps;
        std::uint8_t loopCount;
        std::uint8_t colIndexBits;
        std::uint8_t rowIndexBits;
        StoredI16 entryCount;
    };

    struct FxBoundsRecord
    {
        StoredFloat midPoint[3];
        StoredFloat halfSize[3];
    };

    struct FxTrailDefRecord
    {
        StoredI32 scrollTimeMsec;
        StoredI32 repeatDist;
        StoredFloat invSplitDist;
        StoredFloat invSplitArcDist;
        StoredFloat invSplitTime;
        StoredU32 vertCount;
        StoredPointer verts;
        StoredU32 indCount;
        StoredPointer inds;
    };

    struct FxElemDefRecord
    {
        StoredI32 flags;
        // Looping: interval and count. One shot: count base and amplitude.
        FxIntRangeRecord spawn;
        FxFloatRangeRecord spawnRange;
        FxFloatRangeRecord fadeInRange;
        FxFloatRangeRecord fadeOutRange;
        StoredFloat spawnFrustumCullRadius;
        FxIntRangeRecord spawnDelayMsec;
        FxIntRangeRecord lifeSpanMsec;
        FxFloatRangeRecord spawnOrigin[3];
        FxFloatRangeRecord spawnOffsetRadius;
        FxFloatRangeRecord spawnOffsetHeight;
        FxFloatRangeRecord spawnAngles[3];
        FxFloatRangeRecord angularVelocity[3];
        FxFloatRangeRecord initialRotation;
        FxFloatRangeRecord gravity;
        FxFloatRangeRecord reflectionFactor;
        FxElemAtlasRecord atlas;
        std::uint8_t elemType;
        std::uint8_t visualCount;
        std::uint8_t velIntervalCount;
        std::uint8_t visStateIntervalCount;
        StoredPointer velSamples;
        StoredPointer visSamples;
        // One visual, an array of visuals or an array of mark material pairs, by elemType and visualCount.
        StoredPointer visuals;
        FxBoundsRecord collBounds;
        StoredPointer effectOnImpact;
        StoredPointer effectOnDeath;
        StoredPointer effectEmitted;
        FxFloatRangeRecord emitDist;
        FxFloatRangeRecord emitDistVariance;
        // A trail, spark fountain or spot light definition, by elemType.
        StoredPointer extended;
        std::uint8_t sortOrder;
        std::uint8_t lightingFrac;
        std::uint8_t useItemClip;
        std::uint8_t fadeInfo;
        StoredI32 randomSeed;
    };

    struct FxEffectDefRecord
    {
        StoredPointer name;
        StoredI32 flags;
        StoredI32 totalSize;
        StoredI32 msecLoopingLife;
        // Looping, one shot and emission element counts.
        StoredU32 elemDefCounts[3];
        StoredFloat occlusionQueryDepthBias;
        StoredI32 occlusionQueryFadeIn;
        StoredI32 occlusionQueryFadeOut;
        FxFloatRangeRecord occlusionQueryScaleRange;
        StoredPointer elemDefs;
    };

    struct FxFloatVec3RangeRecord
    {
        StoredFloat base[3];
        StoredFloat amplitude[3];
    };

    // The velocity state of an element at one point of its life: the local and the world frame.
    struct FxVelStateInFrameRecord
    {
        FxFloatVec3RangeRecord velocity;
        FxFloatVec3RangeRecord totalDelta;
    };

    struct FxVelStateSampleRecord
    {
        FxVelStateInFrameRecord local;
        FxVelStateInFrameRecord world;
    };

    struct FxVisualStateRecord
    {
        std::uint8_t color[4];
        StoredFloat rotationDelta;
        StoredFloat rotationTotal;
        StoredFloat size[2];
        StoredFloat scale;
    };

    struct FxVisStateSampleRecord
    {
        FxVisualStateRecord base;
        FxVisualStateRecord amplitude;
    };

    struct FxTrailVertexRecord
    {
        StoredFloat pos[2];
        StoredFloat normal[2];
        StoredFloat texCoord;
    };

    struct FxSparkFountainRecord
    {
        StoredFloat gravity;
        StoredFloat bounceFrac;
        StoredFloat bounceRand;
        StoredFloat sparkSpacing;
        StoredFloat sparkLength;
        StoredI32 sparkCount;
        StoredFloat loopTime;
        StoredFloat velMin;
        StoredFloat velMax;
        StoredFloat velConeFrac;
        StoredFloat restSpeed;
        StoredFloat boostTime;
        StoredFloat boostFactor;
    };

    struct FxSpotLightRecord
    {
        StoredFloat fovInnerFraction;
        StoredFloat startRadius;
        StoredFloat endRadius;
        StoredFloat brightness;
        StoredFloat maxLength;
        StoredI32 exponent;
    };

    static_assert(sizeof(FxVelStateSampleRecord) == 0x60u);
    static_assert(offsetof(FxVelStateSampleRecord, world) == 0x30u);
    static_assert(offsetof(FxVelStateInFrameRecord, totalDelta) == 0x18u);
    static_assert(sizeof(FxVisStateSampleRecord) == 0x30u);
    static_assert(offsetof(FxVisualStateRecord, rotationDelta) == 0x04u);
    static_assert(offsetof(FxVisualStateRecord, scale) == 0x14u);
    static_assert(offsetof(FxVisStateSampleRecord, amplitude) == 0x18u);
    static_assert(sizeof(FxTrailVertexRecord) == 0x14u);
    static_assert(offsetof(FxTrailVertexRecord, normal) == 0x08u);
    static_assert(sizeof(FxSparkFountainRecord) == 0x34u);
    static_assert(offsetof(FxSparkFountainRecord, sparkCount) == 0x14u);
    static_assert(offsetof(FxSparkFountainRecord, boostFactor) == 0x30u);
    static_assert(sizeof(FxSpotLightRecord) == 0x18u);
    static_assert(offsetof(FxSpotLightRecord, exponent) == 0x14u);

    static_assert(sizeof(FxIntRangeRecord) == 8u);
    static_assert(sizeof(FxFloatRangeRecord) == 8u);
    static_assert(sizeof(FxElemAtlasRecord) == 8u);
    static_assert(offsetof(FxElemAtlasRecord, entryCount) == 0x06u);
    static_assert(sizeof(FxTrailDefRecord) == 36u);
    static_assert(offsetof(FxTrailDefRecord, invSplitDist) == 0x08u);
    static_assert(offsetof(FxTrailDefRecord, vertCount) == 0x14u);
    static_assert(offsetof(FxTrailDefRecord, verts) == 0x18u);
    static_assert(offsetof(FxTrailDefRecord, indCount) == 0x1Cu);
    static_assert(offsetof(FxTrailDefRecord, inds) == 0x20u);
    static_assert(sizeof(FxElemDefRecord) == 256u);
    static_assert(offsetof(FxElemDefRecord, spawn) == 0x04u);
    static_assert(offsetof(FxElemDefRecord, spawnRange) == 0x0Cu);
    static_assert(offsetof(FxElemDefRecord, spawnFrustumCullRadius) == 0x24u);
    static_assert(offsetof(FxElemDefRecord, spawnDelayMsec) == 0x28u);
    static_assert(offsetof(FxElemDefRecord, lifeSpanMsec) == 0x30u);
    static_assert(offsetof(FxElemDefRecord, spawnOrigin) == 0x38u);
    static_assert(offsetof(FxElemDefRecord, spawnOffsetRadius) == 0x50u);
    static_assert(offsetof(FxElemDefRecord, spawnAngles) == 0x60u);
    static_assert(offsetof(FxElemDefRecord, angularVelocity) == 0x78u);
    static_assert(offsetof(FxElemDefRecord, initialRotation) == 0x90u);
    static_assert(offsetof(FxElemDefRecord, gravity) == 0x98u);
    static_assert(offsetof(FxElemDefRecord, reflectionFactor) == 0xA0u);
    static_assert(offsetof(FxElemDefRecord, atlas) == 0xA8u);
    static_assert(offsetof(FxElemDefRecord, elemType) == 0xB0u);
    static_assert(offsetof(FxElemDefRecord, visualCount) == 0xB1u);
    static_assert(offsetof(FxElemDefRecord, velIntervalCount) == 0xB2u);
    static_assert(offsetof(FxElemDefRecord, visStateIntervalCount) == 0xB3u);
    static_assert(offsetof(FxElemDefRecord, velSamples) == 0xB4u);
    static_assert(offsetof(FxElemDefRecord, visSamples) == 0xB8u);
    static_assert(offsetof(FxElemDefRecord, visuals) == 0xBCu);
    static_assert(offsetof(FxElemDefRecord, collBounds) == 0xC0u);
    static_assert(offsetof(FxElemDefRecord, effectOnImpact) == 0xD8u);
    static_assert(offsetof(FxElemDefRecord, effectOnDeath) == 0xDCu);
    static_assert(offsetof(FxElemDefRecord, effectEmitted) == 0xE0u);
    static_assert(offsetof(FxElemDefRecord, emitDist) == 0xE4u);
    static_assert(offsetof(FxElemDefRecord, emitDistVariance) == 0xECu);
    static_assert(offsetof(FxElemDefRecord, extended) == 0xF4u);
    static_assert(offsetof(FxElemDefRecord, sortOrder) == 0xF8u);
    static_assert(offsetof(FxElemDefRecord, fadeInfo) == 0xFBu);
    static_assert(offsetof(FxElemDefRecord, randomSeed) == 0xFCu);
    static_assert(sizeof(FxEffectDefRecord) == 52u);
    static_assert(offsetof(FxEffectDefRecord, flags) == 0x04u);
    static_assert(offsetof(FxEffectDefRecord, totalSize) == 0x08u);
    static_assert(offsetof(FxEffectDefRecord, msecLoopingLife) == 0x0Cu);
    static_assert(offsetof(FxEffectDefRecord, elemDefCounts) == 0x10u);
    static_assert(offsetof(FxEffectDefRecord, occlusionQueryDepthBias) == 0x1Cu);
    static_assert(offsetof(FxEffectDefRecord, occlusionQueryScaleRange) == 0x28u);
    static_assert(offsetof(FxEffectDefRecord, elemDefs) == 0x30u);

    struct FxTrail
    {
        FxTrailDefRecord source;
        std::uint32_t vertexCount, indexCount;
        std::uint8_t* vertices;
        std::uint8_t* indices;
    };

    struct FxElement
    {
        FxElemDefRecord source;
        std::uint8_t type, visualCount, velocityCount, stateCount;
        std::uint8_t* velocity;
        std::uint8_t* states;
        FxVisual* visuals;
        size_t visualSlots;
        const char* effectNames[3];
        FxTrail* trail;
        std::uint8_t* extended;
        size_t extendedSize;
    };

    struct FxEffectDef
    {
        const char* name;
        FxEffectDefRecord source;
        std::uint32_t counts[3];
        size_t elementCount;
        FxElement* elements;
    };

    struct FxImpactEntry
    {
        FxEffectDef* nonflesh[IW5::SURF_TYPE_COUNT];
        FxEffectDef* flesh[IW5::FX_FLESHTYPE_COUNT];
    };

    struct FxImpactTable
    {
        const char* name;
        FxImpactEntry* table;
    };

    struct SurfaceFxEntry
    {
        FxEffectDef* surfaceEffect[IW5::SURF_TYPE_COUNT];
    };

    // TU24 SurfaceFxTable: name + 6 SurfaceFxEntry records (same layout as PC).
    struct SurfaceFxTable
    {
        const char* name;
        SurfaceFxEntry* table;
    };
} // namespace IW5Xenon
