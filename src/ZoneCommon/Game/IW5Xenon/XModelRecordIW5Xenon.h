#pragma once

#include "Game/IW5Xenon/IW5Xenon.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

// The values of an XModel record as the fastfile stores it (292 bytes, big-endian). Pointer words are left to the
// caller when reading and written as zero.
namespace IW5Xenon::xmodel_record
{
    namespace detail
    {
        inline std::uint32_t Get32(const std::uint8_t* p)
        {
            return (static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3];
        }

        inline std::uint16_t Get16(const std::uint8_t* p)
        {
            return static_cast<std::uint16_t>((p[0] << 8u) | p[1]);
        }

        // Floats are copied by their bits, so a value that is not a number is kept exactly.
        inline void GetFloat(float& out, const std::uint8_t* p)
        {
            const auto bits = Get32(p);
            std::memcpy(&out, &bits, sizeof(out));
        }

        inline void Put32(std::uint8_t* p, const std::uint32_t value)
        {
            for (auto i = 0u; i < 4u; i++)
                p[i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
        }

        inline void Put16(std::uint8_t* p, const std::uint16_t value)
        {
            p[0] = static_cast<std::uint8_t>(value >> 8u);
            p[1] = static_cast<std::uint8_t>(value);
        }

        inline void PutFloat(std::uint8_t* p, const float& value)
        {
            std::uint32_t bits;
            std::memcpy(&bits, &value, sizeof(bits));
            Put32(p, bits);
        }
    } // namespace detail

    inline constexpr std::size_t RECORD_SIZE = sizeof(XModelWire);

    inline void ReadValues(const std::uint8_t* record, XModel& model)
    {
        using namespace detail;

        model.boneCount = record[offsetof(XModelWire, boneCount)];
        model.rootBoneCount = record[offsetof(XModelWire, rootBoneCount)];
        model.surfaceCount = record[offsetof(XModelWire, surfaceCount)];
        model.pad07 = record[offsetof(XModelWire, pad07)];
        GetFloat(model.scale, record + offsetof(XModelWire, scale));
        for (auto i = 0u; i < XMODEL_PART_BIT_WORDS; i++)
            model.noScalePartBits[i] = Get32(record + offsetof(XModelWire, noScalePartBits) + i * 4u);
        for (auto lod = 0u; lod < XMODEL_LOD_COUNT; lod++)
        {
            const auto* stored = record + offsetof(XModelWire, lodInfo) + lod * sizeof(XModelLodInfoWire);
            auto& lodInfo = model.lodInfo[lod];
            GetFloat(lodInfo.dist, stored + offsetof(XModelLodInfoWire, dist));
            lodInfo.numsurfs = Get16(stored + offsetof(XModelLodInfoWire, numsurfs));
            lodInfo.surfIndex = Get16(stored + offsetof(XModelLodInfoWire, surfIndex));
            for (auto i = 0u; i < XMODEL_PART_BIT_WORDS; i++)
                lodInfo.partBits[i] = Get32(stored + offsetof(XModelLodInfoWire, partBits) + i * 4u);
        }
        model.maxLoadedLod = record[offsetof(XModelWire, maxLoadedLod)];
        model.numLods = record[offsetof(XModelWire, numLods)];
        model.collLod = record[offsetof(XModelWire, collLod)];
        model.flags = record[offsetof(XModelWire, flags)];
        model.collisionCount = Get32(record + offsetof(XModelWire, collisionCount));
        model.contents = static_cast<std::int32_t>(Get32(record + offsetof(XModelWire, contents)));
        GetFloat(model.radius, record + offsetof(XModelWire, radius));
        for (auto i = 0u; i < 3u; i++)
        {
            GetFloat(model.bounds.midPoint.v[i], record + offsetof(XModelWire, bounds) + i * 4u);
            GetFloat(model.bounds.halfSize.v[i], record + offsetof(XModelWire, bounds) + 12u + i * 4u);
        }
        model.memUsage = static_cast<std::int32_t>(Get32(record + offsetof(XModelWire, memUsage)));
        GetFloat(model.quantization, record + offsetof(XModelWire, quantization));
    }

    inline void WriteValues(const XModel& model, std::uint8_t* record)
    {
        using namespace detail;

        std::memset(record, 0, RECORD_SIZE);
        record[offsetof(XModelWire, boneCount)] = model.boneCount;
        record[offsetof(XModelWire, rootBoneCount)] = model.rootBoneCount;
        record[offsetof(XModelWire, surfaceCount)] = model.surfaceCount;
        record[offsetof(XModelWire, pad07)] = model.pad07;
        PutFloat(record + offsetof(XModelWire, scale), model.scale);
        for (auto i = 0u; i < XMODEL_PART_BIT_WORDS; i++)
            Put32(record + offsetof(XModelWire, noScalePartBits) + i * 4u, model.noScalePartBits[i]);
        for (auto lod = 0u; lod < XMODEL_LOD_COUNT; lod++)
        {
            auto* stored = record + offsetof(XModelWire, lodInfo) + lod * sizeof(XModelLodInfoWire);
            const auto& lodInfo = model.lodInfo[lod];
            PutFloat(stored + offsetof(XModelLodInfoWire, dist), lodInfo.dist);
            Put16(stored + offsetof(XModelLodInfoWire, numsurfs), lodInfo.numsurfs);
            Put16(stored + offsetof(XModelLodInfoWire, surfIndex), lodInfo.surfIndex);
            for (auto i = 0u; i < XMODEL_PART_BIT_WORDS; i++)
                Put32(stored + offsetof(XModelLodInfoWire, partBits) + i * 4u, lodInfo.partBits[i]);
        }
        record[offsetof(XModelWire, maxLoadedLod)] = model.maxLoadedLod;
        record[offsetof(XModelWire, numLods)] = model.numLods;
        record[offsetof(XModelWire, collLod)] = model.collLod;
        record[offsetof(XModelWire, flags)] = model.flags;
        Put32(record + offsetof(XModelWire, collisionCount), model.collisionCount);
        Put32(record + offsetof(XModelWire, contents), static_cast<std::uint32_t>(model.contents));
        PutFloat(record + offsetof(XModelWire, radius), model.radius);
        for (auto i = 0u; i < 3u; i++)
        {
            PutFloat(record + offsetof(XModelWire, bounds) + i * 4u, model.bounds.midPoint.v[i]);
            PutFloat(record + offsetof(XModelWire, bounds) + 12u + i * 4u, model.bounds.halfSize.v[i]);
        }
        Put32(record + offsetof(XModelWire, memUsage), static_cast<std::uint32_t>(model.memUsage));
        PutFloat(record + offsetof(XModelWire, quantization), model.quantization);
    }
} // namespace IW5Xenon::xmodel_record
