#include "FxRecordIW5Xenon.h"

#include <bit>
#include <format>
#include <limits>

namespace
{
    using namespace IW5Xenon;

    class RecordReader
    {
    public:
        template<typename T, typename V> void Val(const Stored<T>& field, V& value) const
        {
            value = static_cast<V>(field.Get());
        }

        void B(const std::uint8_t& field, unsigned& value) const
        {
            value = field;
        }

        void S(const StoredI16& field, std::int32_t& value) const
        {
            value = field.Get();
        }
    };

    class RecordWriter
    {
    public:
        template<typename T, typename V> void Val(Stored<T>& field, const V& value) const
        {
            field.Set(static_cast<T>(value));
        }

        void B(std::uint8_t& field, const unsigned& value)
        {
            if (value > std::numeric_limits<std::uint8_t>::max())
                Fail(std::format("value {} does not fit in a byte", value));
            field = static_cast<std::uint8_t>(value);
        }

        void S(StoredI16& field, const std::int32_t& value)
        {
            if (value < std::numeric_limits<std::int16_t>::min() || value > std::numeric_limits<std::int16_t>::max())
                Fail(std::format("value {} does not fit in 16 bits", value));
            field.Set(static_cast<std::int16_t>(value));
        }

        std::string m_error;

    private:
        void Fail(std::string error)
        {
            if (m_error.empty())
                m_error = std::move(error);
        }
    };

    // Each visitor names every value field of a record once, so reading and writing share one layout.
    template<typename Op, typename Record, typename Range> void VisitFloatRange(Op& op, Record& record, Range& range)
    {
        op.Val(record.base, range.base);
        op.Val(record.amplitude, range.amplitude);
    }

    template<typename Op, typename Record, typename Range> void VisitIntRange(Op& op, Record& record, Range& range)
    {
        op.Val(record.base, range.base);
        op.Val(record.amplitude, range.amplitude);
    }

    template<typename Op, typename Record, typename Effect> void VisitEffect(Op& op, Record& record, Effect& effect)
    {
        op.Val(record.flags, effect.flags);
        // totalSize is taken from the effect's parts unless given
        op.Val(record.msecLoopingLife, effect.msecLoopingLife);
        op.Val(record.occlusionQueryDepthBias, effect.occlusionQueryDepthBias);
        op.Val(record.occlusionQueryFadeIn, effect.occlusionQueryFadeIn);
        op.Val(record.occlusionQueryFadeOut, effect.occlusionQueryFadeOut);
        VisitFloatRange(op, record.occlusionQueryScaleRange, effect.occlusionQueryScaleRange);
    }

    template<typename Op, typename Record, typename Elem> void VisitElem(Op& op, Record& record, Elem& elem)
    {
        op.Val(record.flags, elem.flags);
        // spawn is handled by the element's list
        VisitFloatRange(op, record.spawnRange, elem.spawnRange);
        VisitFloatRange(op, record.fadeInRange, elem.fadeInRange);
        VisitFloatRange(op, record.fadeOutRange, elem.fadeOutRange);
        op.Val(record.spawnFrustumCullRadius, elem.spawnFrustumCullRadius);
        VisitIntRange(op, record.spawnDelayMsec, elem.spawnDelayMsec);
        VisitIntRange(op, record.lifeSpanMsec, elem.lifeSpanMsec);
        for (auto i = 0u; i < 3u; i++)
            VisitFloatRange(op, record.spawnOrigin[i], elem.spawnOrigin[i]);
        VisitFloatRange(op, record.spawnOffsetRadius, elem.spawnOffsetRadius);
        VisitFloatRange(op, record.spawnOffsetHeight, elem.spawnOffsetHeight);
        for (auto i = 0u; i < 3u; i++)
            VisitFloatRange(op, record.spawnAngles[i], elem.spawnAngles[i]);
        for (auto i = 0u; i < 3u; i++)
            VisitFloatRange(op, record.angularVelocity[i], elem.angularVelocity[i]);
        VisitFloatRange(op, record.initialRotation, elem.initialRotation);
        VisitFloatRange(op, record.gravity, elem.gravity);
        VisitFloatRange(op, record.reflectionFactor, elem.reflectionFactor);
        op.B(record.atlas.behavior, elem.atlas.behavior);
        op.B(record.atlas.index, elem.atlas.index);
        op.B(record.atlas.fps, elem.atlas.fps);
        op.B(record.atlas.loopCount, elem.atlas.loopCount);
        op.B(record.atlas.colIndexBits, elem.atlas.colIndexBits);
        op.B(record.atlas.rowIndexBits, elem.atlas.rowIndexBits);
        op.S(record.atlas.entryCount, elem.atlas.entryCount);
        // The type and counts, the sample and visual pointers and the effect names are left to the asset loader and dumper.
        for (auto i = 0u; i < 3u; i++)
        {
            op.Val(record.collBounds.midPoint[i], elem.collBounds.midPoint[i]);
            op.Val(record.collBounds.halfSize[i], elem.collBounds.halfSize[i]);
        }
        VisitFloatRange(op, record.emitDist, elem.emitDist);
        VisitFloatRange(op, record.emitDistVariance, elem.emitDistVariance);
        op.B(record.sortOrder, elem.sortOrder);
        op.B(record.lightingFrac, elem.lightingFrac);
        op.B(record.useItemClip, elem.useItemClip);
        op.B(record.fadeInfo, elem.fadeInfo);
        op.Val(record.randomSeed, elem.randomSeed);
    }

    template<typename Op, typename Record, typename Range> void VisitVec3Range(Op& op, Record& record, Range& range)
    {
        for (auto i = 0u; i < 3u; i++)
            op.Val(record.base[i], range.base[i]);
        for (auto i = 0u; i < 3u; i++)
            op.Val(record.amplitude[i], range.amplitude[i]);
    }

    template<typename Op, typename Record, typename Sample> void VisitVelSample(Op& op, Record& record, Sample& sample)
    {
        VisitVec3Range(op, record.local.velocity, sample.local.velocity);
        VisitVec3Range(op, record.local.totalDelta, sample.local.totalDelta);
        VisitVec3Range(op, record.world.velocity, sample.world.velocity);
        VisitVec3Range(op, record.world.totalDelta, sample.world.totalDelta);
    }

    template<typename Op, typename Record, typename State> void VisitVisualState(Op& op, Record& record, State& state)
    {
        for (auto i = 0u; i < 4u; i++)
            op.B(record.color[i], state.color[i]);
        op.Val(record.rotationDelta, state.rotationDelta);
        op.Val(record.rotationTotal, state.rotationTotal);
        op.Val(record.size[0], state.size[0]);
        op.Val(record.size[1], state.size[1]);
        op.Val(record.scale, state.scale);
    }

    template<typename Op, typename Record, typename Sample> void VisitVisSample(Op& op, Record& record, Sample& sample)
    {
        VisitVisualState(op, record.base, sample.base);
        VisitVisualState(op, record.amplitude, sample.amplitude);
    }

    template<typename Op, typename Record, typename Trail> void VisitTrail(Op& op, Record& record, Trail& trail)
    {
        op.Val(record.scrollTimeMsec, trail.scrollTimeMsec);
        op.Val(record.repeatDist, trail.repeatDist);
        op.Val(record.invSplitDist, trail.invSplitDist);
        op.Val(record.invSplitArcDist, trail.invSplitArcDist);
        op.Val(record.invSplitTime, trail.invSplitTime);
    }

    template<typename Op, typename Record, typename Vertex> void VisitTrailVertex(Op& op, Record& record, Vertex& vertex)
    {
        op.Val(record.pos[0], vertex.pos[0]);
        op.Val(record.pos[1], vertex.pos[1]);
        op.Val(record.normal[0], vertex.normal[0]);
        op.Val(record.normal[1], vertex.normal[1]);
        op.Val(record.texCoord, vertex.texCoord);
    }

    template<typename Op, typename Record, typename Def> void VisitSparkFountain(Op& op, Record& record, Def& def)
    {
        op.Val(record.gravity, def.gravity);
        op.Val(record.bounceFrac, def.bounceFrac);
        op.Val(record.bounceRand, def.bounceRand);
        op.Val(record.sparkSpacing, def.sparkSpacing);
        op.Val(record.sparkLength, def.sparkLength);
        op.Val(record.sparkCount, def.sparkCount);
        op.Val(record.loopTime, def.loopTime);
        op.Val(record.velMin, def.velMin);
        op.Val(record.velMax, def.velMax);
        op.Val(record.velConeFrac, def.velConeFrac);
        op.Val(record.restSpeed, def.restSpeed);
        op.Val(record.boostTime, def.boostTime);
        op.Val(record.boostFactor, def.boostFactor);
    }

    template<typename Op, typename Record, typename Def> void VisitSpotLight(Op& op, Record& record, Def& def)
    {
        op.Val(record.fovInnerFraction, def.fovInnerFraction);
        op.Val(record.startRadius, def.startRadius);
        op.Val(record.endRadius, def.endRadius);
        op.Val(record.brightness, def.brightness);
        op.Val(record.maxLength, def.maxLength);
        op.Val(record.exponent, def.exponent);
    }
} // namespace

namespace IW5Xenon::fx_record
{
    std::uint32_t GetU32(const std::uint8_t* record, const size_t offset)
    {
        const auto* p = record + offset;
        return (static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3];
    }

    void SetU32(std::uint8_t* record, const size_t offset, const std::uint32_t value)
    {
        auto* p = record + offset;
        p[0] = static_cast<std::uint8_t>(value >> 24u);
        p[1] = static_cast<std::uint8_t>(value >> 16u);
        p[2] = static_cast<std::uint8_t>(value >> 8u);
        p[3] = static_cast<std::uint8_t>(value);
    }

    unsigned ElemTypeByName(const std::string& name)
    {
        for (auto i = 0u; i < FX_ELEM_TYPE_COUNT; i++)
        {
            if (name == FX_ELEM_TYPE_NAMES[i])
                return i;
        }
        return FX_ELEM_TYPE_COUNT;
    }

    void ReadEffect(const FxEffectDefRecord& record, JsonFxEffect& effect)
    {
        const RecordReader op;
        VisitEffect(op, record, effect);
    }

    void WriteEffect(const JsonFxEffect& effect, FxEffectDefRecord& record)
    {
        RecordWriter op;
        VisitEffect(op, record, effect);
    }

    size_t VisualSlots(const JsonFxElem& elem)
    {
        const auto decal = ElemTypeByName(elem.type) == ELEM_TYPE_DECAL;
        const auto listed = decal ? (elem.markVisuals ? elem.markVisuals->size() : 0u) : (elem.visuals ? elem.visuals->size() : 0u);
        const auto count = elem.visualCount.value_or(static_cast<unsigned>(listed));
        if ((!decal && count <= 1u) || listed == 0u)
            return 0u;
        return static_cast<size_t>(count) * (decal ? 2u : 1u);
    }

    std::int32_t TotalSize(const std::string& name, const JsonFxEffect& effect)
    {
        size_t size = name.size() + 1u + FX_EFFECT_DEF_SIZE;
        for (const auto* list : {&effect.looping, &effect.oneShot, &effect.emission})
        {
            for (const auto& elem : *list)
            {
                size += FX_ELEM_DEF_SIZE;
                size += (elem.velSamples ? elem.velSamples->size() : 0u) * FX_VEL_SAMPLE_SIZE;
                size += (elem.visSamples ? elem.visSamples->size() : 0u) * FX_VIS_SAMPLE_SIZE;
                size += VisualSlots(elem) * 4u;
                if (elem.trail)
                {
                    // The game's tools count a trail's vertices by its index count
                    const auto indices =
                        elem.trail->inds ? elem.trail->inds->size() : static_cast<size_t>(static_cast<std::uint32_t>(elem.trail->indCount.value_or(0)));
                    size += FX_TRAIL_DEF_SIZE + indices * (FX_TRAIL_VERTEX_SIZE + 2u);
                }
                if (elem.sparkFountain)
                    size += FX_SPARK_FOUNTAIN_DEF_SIZE;
                if (elem.spotLight)
                    size += FX_SPOT_LIGHT_DEF_SIZE;
                if (elem.extended)
                    size += 1u;
            }
        }
        return static_cast<std::int32_t>(size);
    }

    void ReadElem(const FxElemDefRecord& record, const bool looping, JsonFxElem& elem)
    {
        const RecordReader op;
        VisitElem(op, record, elem);
        const auto type = record.elemType;
        elem.type = type < FX_ELEM_TYPE_COUNT ? FX_ELEM_TYPE_NAMES[type] : std::to_string(type);
        if (looping)
        {
            auto& spawn = elem.spawnLooping.emplace();
            op.Val(record.spawn.base, spawn.intervalMsec);
            op.Val(record.spawn.amplitude, spawn.count);
        }
        else
            VisitIntRange(op, record.spawn, elem.spawnOneShot.emplace());
    }

    bool WriteElem(const JsonFxElem& elem, const bool looping, FxElemDefRecord& record, std::string& error)
    {
        RecordWriter op;
        VisitElem(op, record, elem);
        if (looping && elem.spawnOneShot)
        {
            error = "a looping element has spawnOneShot";
            return false;
        }
        if (!looping && elem.spawnLooping)
        {
            error = "an element that is not looping has spawnLooping";
            return false;
        }
        if (elem.spawnLooping)
        {
            op.Val(record.spawn.base, elem.spawnLooping->intervalMsec);
            op.Val(record.spawn.amplitude, elem.spawnLooping->count);
        }
        else if (elem.spawnOneShot)
            VisitIntRange(op, record.spawn, *elem.spawnOneShot);
        const auto type = ElemTypeByName(elem.type);
        if (type >= FX_ELEM_TYPE_COUNT)
        {
            error = std::format("unknown element type \"{}\"", elem.type);
            return false;
        }
        record.elemType = static_cast<std::uint8_t>(type);
        error = std::move(op.m_error);
        return error.empty();
    }

    void ReadVelSample(const FxVelStateSampleRecord& record, JsonFxVelStateSample& sample)
    {
        const RecordReader op;
        VisitVelSample(op, record, sample);
    }

    void WriteVelSample(const JsonFxVelStateSample& sample, FxVelStateSampleRecord& record)
    {
        RecordWriter op;
        VisitVelSample(op, record, sample);
    }

    void ReadVisSample(const FxVisStateSampleRecord& record, JsonFxVisStateSample& sample)
    {
        const RecordReader op;
        VisitVisSample(op, record, sample);
    }

    bool WriteVisSample(const JsonFxVisStateSample& sample, FxVisStateSampleRecord& record, std::string& error)
    {
        RecordWriter op;
        VisitVisSample(op, record, sample);
        error = std::move(op.m_error);
        return error.empty();
    }

    void ReadTrail(const FxTrailDefRecord& record, JsonFxTrail& trail)
    {
        const RecordReader op;
        VisitTrail(op, record, trail);
    }

    void WriteTrail(const JsonFxTrail& trail, FxTrailDefRecord& record)
    {
        RecordWriter op;
        VisitTrail(op, record, trail);
    }

    void ReadTrailVertex(const FxTrailVertexRecord& record, JsonFxTrailVertex& vertex)
    {
        const RecordReader op;
        VisitTrailVertex(op, record, vertex);
    }

    void WriteTrailVertex(const JsonFxTrailVertex& vertex, FxTrailVertexRecord& record)
    {
        RecordWriter op;
        VisitTrailVertex(op, record, vertex);
    }

    void ReadSparkFountain(const FxSparkFountainRecord& record, JsonFxSparkFountain& sparkFountain)
    {
        const RecordReader op;
        VisitSparkFountain(op, record, sparkFountain);
    }

    void WriteSparkFountain(const JsonFxSparkFountain& sparkFountain, FxSparkFountainRecord& record)
    {
        RecordWriter op;
        VisitSparkFountain(op, record, sparkFountain);
    }

    void ReadSpotLight(const FxSpotLightRecord& record, JsonFxSpotLight& spotLight)
    {
        const RecordReader op;
        VisitSpotLight(op, record, spotLight);
    }

    void WriteSpotLight(const JsonFxSpotLight& spotLight, FxSpotLightRecord& record)
    {
        RecordWriter op;
        VisitSpotLight(op, record, spotLight);
    }
} // namespace IW5Xenon::fx_record
