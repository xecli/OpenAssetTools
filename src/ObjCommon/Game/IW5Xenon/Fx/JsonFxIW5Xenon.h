#pragma once

#include "Json/JsonExtension.h"
#include <array>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

// Every member is optional when a file is read: a missing member keeps its default (zero, empty, absent), so an effect
// only needs the members it uses. The dump writes every member that is not absent.
#define FX_JSON_FROM(v1)                                                                                                                                       \
    {                                                                                                                                                          \
        const auto it = nlohmann_json_j.find(#v1);                                                                                                             \
        if (it != nlohmann_json_j.end() && !it->is_null())                                                                                                     \
            it->get_to(nlohmann_json_t.v1);                                                                                                                    \
    }

#define FX_JSON_DEFINE(Type, ...)                                                                                                                              \
    NLOHMANN_TO_JSON_METHOD(Type){NLOHMANN_JSON_EXPAND(NLOHMANN_JSON_PASTE(EXTEND_JSON_TO, __VA_ARGS__))}                                                      \
                                                                                                                                                               \
    NLOHMANN_FROM_JSON_METHOD(Type)                                                                                                                            \
    {                                                                                                                                                          \
        NLOHMANN_JSON_EXPAND(NLOHMANN_JSON_PASTE(FX_JSON_FROM, __VA_ARGS__))                                                                                   \
    }

namespace IW5Xenon
{
    // An effect (FxEffectDef) is written to fx/<name>.json: every field of the game's effect record and of its elements
    // (FxElemDef), their velocity and visual state samples, visuals, trails, spark fountains and spot lights, by the
    // names of the game's structures. Assets are named (materials, models, lights, effects, sound aliases), the element
    // type by name. The record is linked from these fields alone. The game's own effect files (.efx) hold curves that its
    // tools sample into these records; the sampled records are what this file holds.
    //
    // Counts the game stores next to an array are taken from the array: elemDefCountLooping/OneShot/Emission from the
    // three element lists, velIntervalCount and visStateIntervalCount from the sample lists (one sample more than
    // intervals), visualCount from the visuals, a trail's vertex and index counts from its lists. Only where a stored
    // count has no array (the record holds the count but a null array) does the dump write the count member.
    inline constexpr auto FX_FOLDER = "fx/";

    // The path of an effect's file below its folder: the asset name, with a '/' that a path cannot keep (at the start of
    // the name or after another '/': stock zones hold both "props/books/nol_postcard" and "/props/books/nol_postcard")
    // written as "%2F", and '%' as "%25".
    inline std::string GetFxFilePathForAssetName(const std::string& assetName)
    {
        std::string path;
        for (size_t i = 0u; i < assetName.size(); i++)
        {
            const auto c = assetName[i];
            if (c == '%')
                path += "%25";
            else if (c == '/' && (i == 0u || assetName[i - 1u] == '/'))
                path += "%2F";
            else
                path += c;
        }
        return path;
    }

    inline std::string GetFxJsonFileName(const std::string& assetName)
    {
        return std::string(FX_FOLDER) + GetFxFilePathForAssetName(assetName) + ".json";
    }

    // Game element types (FxElemType)
    inline constexpr const char* FX_ELEM_TYPE_NAMES[]{
        "sprite_billboard",
        "sprite_oriented",
        "tail",
        "trail",
        "cloud",
        "spark_cloud",
        "spark_fountain",
        "model",
        "omni_light",
        "spot_light",
        "sound",
        "decal",
        "runner",
    };
    inline constexpr unsigned FX_ELEM_TYPE_COUNT = static_cast<unsigned>(std::extent_v<decltype(FX_ELEM_TYPE_NAMES)>);

    // Wire sizes of the TU24 records (big-endian; same field layout as the PC structures)
    inline constexpr size_t FX_EFFECT_DEF_SIZE = 0x34u;
    inline constexpr size_t FX_ELEM_DEF_SIZE = 0x100u;
    inline constexpr size_t FX_VEL_SAMPLE_SIZE = 0x60u;
    inline constexpr size_t FX_VIS_SAMPLE_SIZE = 0x30u;
    inline constexpr size_t FX_TRAIL_DEF_SIZE = 0x24u;
    inline constexpr size_t FX_TRAIL_VERTEX_SIZE = 0x14u;
    inline constexpr size_t FX_SPARK_FOUNTAIN_DEF_SIZE = 0x34u;
    inline constexpr size_t FX_SPOT_LIGHT_DEF_SIZE = 0x18u;

    class JsonFxFloatRange
    {
    public:
        float base = 0.0f;
        float amplitude = 0.0f;
    };

    FX_JSON_DEFINE(JsonFxFloatRange, base, amplitude);

    class JsonFxIntRange
    {
    public:
        std::int32_t base = 0;
        std::int32_t amplitude = 0;
    };

    FX_JSON_DEFINE(JsonFxIntRange, base, amplitude);

    // FxSpawnDefLooping, used by looping elements
    class JsonFxSpawnLooping
    {
    public:
        std::int32_t intervalMsec = 0;
        std::int32_t count = 0;
    };

    FX_JSON_DEFINE(JsonFxSpawnLooping, intervalMsec, count);

    class JsonFxElemAtlas
    {
    public:
        unsigned behavior = 0;
        unsigned index = 0;
        unsigned fps = 0;
        unsigned loopCount = 0;
        unsigned colIndexBits = 0;
        unsigned rowIndexBits = 0;
        std::int32_t entryCount = 0;
    };

    FX_JSON_DEFINE(JsonFxElemAtlas, behavior, index, fps, loopCount, colIndexBits, rowIndexBits, entryCount);

    class JsonFxVec3Range
    {
    public:
        std::array<float, 3> base{};
        std::array<float, 3> amplitude{};
    };

    FX_JSON_DEFINE(JsonFxVec3Range, base, amplitude);

    class JsonFxVelStateInFrame
    {
    public:
        JsonFxVec3Range velocity;
        JsonFxVec3Range totalDelta;
    };

    FX_JSON_DEFINE(JsonFxVelStateInFrame, velocity, totalDelta);

    class JsonFxVelStateSample
    {
    public:
        JsonFxVelStateInFrame local;
        JsonFxVelStateInFrame world;
    };

    FX_JSON_DEFINE(JsonFxVelStateSample, local, world);

    class JsonFxVisualState
    {
    public:
        std::array<unsigned, 4> color{};
        float rotationDelta = 0.0f;
        float rotationTotal = 0.0f;
        std::array<float, 2> size{};
        float scale = 0.0f;
    };

    FX_JSON_DEFINE(JsonFxVisualState, color, rotationDelta, rotationTotal, size, scale);

    class JsonFxVisStateSample
    {
    public:
        JsonFxVisualState base;
        JsonFxVisualState amplitude;
    };

    FX_JSON_DEFINE(JsonFxVisStateSample, base, amplitude);

    class JsonFxBounds
    {
    public:
        std::array<float, 3> midPoint{};
        std::array<float, 3> halfSize{};
    };

    FX_JSON_DEFINE(JsonFxBounds, midPoint, halfSize);

    class JsonFxTrailVertex
    {
    public:
        std::array<float, 2> pos{};
        std::array<float, 2> normal{};
        float texCoord = 0.0f;
    };

    FX_JSON_DEFINE(JsonFxTrailVertex, pos, normal, texCoord);

    // FxTrailDef of a trail element
    class JsonFxTrail
    {
    public:
        std::int32_t scrollTimeMsec = 0;
        std::int32_t repeatDist = 0;
        float invSplitDist = 0.0f;
        float invSplitArcDist = 0.0f;
        float invSplitTime = 0.0f;
        std::optional<std::vector<JsonFxTrailVertex>> verts;
        std::optional<std::vector<unsigned>> inds;
        std::optional<std::int32_t> vertCount; // only for a count without vertices
        std::optional<std::int32_t> indCount;  // only for a count without indices
    };

    FX_JSON_DEFINE(JsonFxTrail, scrollTimeMsec, repeatDist, invSplitDist, invSplitArcDist, invSplitTime, verts, inds, vertCount, indCount);

    // FxSparkFountainDef of a spark fountain element
    class JsonFxSparkFountain
    {
    public:
        float gravity = 0.0f;
        float bounceFrac = 0.0f;
        float bounceRand = 0.0f;
        float sparkSpacing = 0.0f;
        float sparkLength = 0.0f;
        std::int32_t sparkCount = 0;
        float loopTime = 0.0f;
        float velMin = 0.0f;
        float velMax = 0.0f;
        float velConeFrac = 0.0f;
        float restSpeed = 0.0f;
        float boostTime = 0.0f;
        float boostFactor = 0.0f;
    };

    FX_JSON_DEFINE(JsonFxSparkFountain,
                   gravity,
                   bounceFrac,
                   bounceRand,
                   sparkSpacing,
                   sparkLength,
                   sparkCount,
                   loopTime,
                   velMin,
                   velMax,
                   velConeFrac,
                   restSpeed,
                   boostTime,
                   boostFactor);

    // FxSpotLightDef of a spot light element
    class JsonFxSpotLight
    {
    public:
        float fovInnerFraction = 0.0f;
        float startRadius = 0.0f;
        float endRadius = 0.0f;
        float brightness = 0.0f;
        float maxLength = 0.0f;
        std::int32_t exponent = 0;
    };

    FX_JSON_DEFINE(JsonFxSpotLight, fovInnerFraction, startRadius, endRadius, brightness, maxLength, exponent);

    // FxElemDef. The element list it is in (looping, oneShot, emission) selects the spawn member: spawnLooping for a
    // looping element, spawnOneShot (FxSpawnDefOneShot count) for the others.
    // visuals names what the element draws or plays, by its type: a material for sprites, tails, trails, clouds and
    // sparks, a model, a light definition for a spot light, a sound alias for a sound, an effect for a runner (an omni
    // light has none). A decal names its visuals in markVisuals, two materials each.
    // extended holds the one byte the record points to for an element type without a trail, spark fountain or spot light.
    class JsonFxElem
    {
    public:
        std::string type = FX_ELEM_TYPE_NAMES[0];
        std::uint32_t flags = 0;
        std::optional<JsonFxSpawnLooping> spawnLooping;
        std::optional<JsonFxIntRange> spawnOneShot;
        JsonFxFloatRange spawnRange;
        JsonFxFloatRange fadeInRange;
        JsonFxFloatRange fadeOutRange;
        float spawnFrustumCullRadius = 0.0f;
        JsonFxIntRange spawnDelayMsec;
        JsonFxIntRange lifeSpanMsec;
        std::array<JsonFxFloatRange, 3> spawnOrigin{};
        JsonFxFloatRange spawnOffsetRadius;
        JsonFxFloatRange spawnOffsetHeight;
        std::array<JsonFxFloatRange, 3> spawnAngles{};
        std::array<JsonFxFloatRange, 3> angularVelocity{};
        JsonFxFloatRange initialRotation;
        JsonFxFloatRange gravity;
        JsonFxFloatRange reflectionFactor;
        JsonFxElemAtlas atlas;
        std::optional<std::vector<JsonFxVelStateSample>> velSamples;
        std::optional<std::vector<JsonFxVisStateSample>> visSamples;
        std::optional<unsigned> velIntervalCount;      // only for a count without samples
        std::optional<unsigned> visStateIntervalCount; // only for a count without samples
        std::optional<std::vector<std::optional<std::string>>> visuals;
        std::optional<std::vector<std::array<std::optional<std::string>, 2>>> markVisuals;
        std::optional<unsigned> visualCount; // only for a count that is not the number of visuals
        JsonFxBounds collBounds;
        std::optional<std::string> effectOnImpact;
        std::optional<std::string> effectOnDeath;
        std::optional<std::string> effectEmitted;
        JsonFxFloatRange emitDist;
        JsonFxFloatRange emitDistVariance;
        std::optional<JsonFxTrail> trail;
        std::optional<JsonFxSparkFountain> sparkFountain;
        std::optional<JsonFxSpotLight> spotLight;
        std::optional<unsigned> extended;
        unsigned sortOrder = 0;
        unsigned lightingFrac = 0;
        unsigned useItemClip = 0;
        unsigned fadeInfo = 0;
        std::int32_t randomSeed = 0;
    };

    FX_JSON_DEFINE(JsonFxElem,
                   type,
                   flags,
                   spawnLooping,
                   spawnOneShot,
                   spawnRange,
                   fadeInRange,
                   fadeOutRange,
                   spawnFrustumCullRadius,
                   spawnDelayMsec,
                   lifeSpanMsec,
                   spawnOrigin,
                   spawnOffsetRadius,
                   spawnOffsetHeight,
                   spawnAngles,
                   angularVelocity,
                   initialRotation,
                   gravity,
                   reflectionFactor,
                   atlas,
                   velSamples,
                   visSamples,
                   velIntervalCount,
                   visStateIntervalCount,
                   visuals,
                   markVisuals,
                   visualCount,
                   collBounds,
                   effectOnImpact,
                   effectOnDeath,
                   effectEmitted,
                   emitDist,
                   emitDistVariance,
                   trail,
                   sparkFountain,
                   spotLight,
                   extended,
                   sortOrder,
                   lightingFrac,
                   useItemClip,
                   fadeInfo,
                   randomSeed);

    // FxEffectDef. The elements are stored looping first, then one-shot, then emission (the elements other elements
    // emit). totalSize is the size the game's tools give the effect, taken from its parts when the member is absent (see
    // fx_record::TotalSize); the dump writes it only where the stored size is another.
    class JsonFxEffect
    {
    public:
        std::uint32_t flags = 0;
        std::optional<std::int32_t> totalSize;
        std::int32_t msecLoopingLife = 0;
        float occlusionQueryDepthBias = 0.0f;
        std::int32_t occlusionQueryFadeIn = 0;
        std::int32_t occlusionQueryFadeOut = 0;
        JsonFxFloatRange occlusionQueryScaleRange;
        std::vector<JsonFxElem> looping;
        std::vector<JsonFxElem> oneShot;
        std::vector<JsonFxElem> emission;
        std::optional<std::array<std::int32_t, 3>> elemDefCounts; // only for counts without elements
    };

    FX_JSON_DEFINE(JsonFxEffect,
                   flags,
                   totalSize,
                   msecLoopingLife,
                   occlusionQueryDepthBias,
                   occlusionQueryFadeIn,
                   occlusionQueryFadeOut,
                   occlusionQueryScaleRange,
                   looping,
                   oneShot,
                   emission,
                   elemDefCounts);
} // namespace IW5Xenon
