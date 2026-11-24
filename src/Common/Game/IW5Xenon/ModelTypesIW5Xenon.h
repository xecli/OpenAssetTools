#pragma once
#include "Game/IW5/IW5.h"
#include "MaterialTypesIW5Xenon.h"
#include "PhysicsTypesIW5Xenon.h"
#include "SurfaceTypesIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    constexpr auto XMODEL_LOD_COUNT = 4u;
    constexpr auto XMODEL_PART_BIT_WORDS = 6u;

    // The game's XModelLodInfo. surfs is a runtime pointer the game's loader does not follow; it is stored as zero.
    struct XModelLodInfo
    {
        float dist;
        std::uint16_t numsurfs;
        std::uint16_t surfIndex;
        XModelSurfs* modelSurfs;
        std::uint32_t partBits[XMODEL_PART_BIT_WORDS];
        XSurface* surfs;
    };

    // The game's XModel. Values are held in host byte order. The six bone arrays (boneNames, parentList, quats, trans,
    // partClassification and baseMat in the game) are kept as stored (big-endian), as are the collision surfaces, bone
    // info and surface info (invHighMipRadius in the game).
    struct XModel
    {
        const char* name;
        std::uint8_t boneCount;
        std::uint8_t rootBoneCount;
        std::uint8_t surfaceCount;
        std::uint8_t pad07;
        float scale;
        std::uint32_t noScalePartBits[XMODEL_PART_BIT_WORDS];
        std::uint8_t* boneData[6];
        Material** materials;
        XModelLodInfo lodInfo[XMODEL_LOD_COUNT];
        std::uint8_t maxLoadedLod;
        std::uint8_t numLods;
        std::uint8_t collLod;
        std::uint8_t flags;
        std::uint8_t* collisionSurfaces;
        std::uint32_t collisionCount;
        std::int32_t contents;
        std::uint8_t* boneInfo;
        float radius;
        IW5::Bounds bounds;
        std::uint8_t* surfaceInfo;
        std::int32_t memUsage;
        IW5::PhysPreset* physPreset;
        PhysCollmap* physCollmap;
        float quantization;

        [[nodiscard]] std::uint16_t BoneName(size_t index) const
        {
            const auto* p = boneData[0] + index * 2u;
            return (std::uint16_t(p[0]) << 8u) | p[1];
        }
    };

    // Fixed 32-bit layouts as the fastfile stores them (big-endian).
    struct XModelLodInfoWire
    {
        float dist;
        std::uint16_t numsurfs;
        std::uint16_t surfIndex;
        std::uint32_t modelSurfs;
        std::uint32_t partBits[XMODEL_PART_BIT_WORDS];
        std::uint32_t surfs;
    };

    struct XModelWire
    {
        std::uint32_t name;
        std::uint8_t boneCount;
        std::uint8_t rootBoneCount;
        std::uint8_t surfaceCount;
        std::uint8_t pad07;
        float scale;
        std::uint32_t noScalePartBits[XMODEL_PART_BIT_WORDS];
        std::uint32_t boneData[6];
        std::uint32_t materials;
        XModelLodInfoWire lodInfo[XMODEL_LOD_COUNT];
        std::uint8_t maxLoadedLod;
        std::uint8_t numLods;
        std::uint8_t collLod;
        std::uint8_t flags;
        std::uint32_t collisionSurfaces;
        std::uint32_t collisionCount;
        std::int32_t contents;
        std::uint32_t boneInfo;
        float radius;
        float bounds[6];
        std::uint32_t surfaceInfo;
        std::int32_t memUsage;
        std::uint32_t physPreset;
        std::uint32_t physCollmap;
        float quantization;
    };

    static_assert(sizeof(XModelLodInfoWire) == 40u);
    static_assert(offsetof(XModelLodInfoWire, numsurfs) == 0x04u);
    static_assert(offsetof(XModelLodInfoWire, surfIndex) == 0x06u);
    static_assert(offsetof(XModelLodInfoWire, modelSurfs) == 0x08u);
    static_assert(offsetof(XModelLodInfoWire, partBits) == 0x0Cu);
    static_assert(offsetof(XModelLodInfoWire, surfs) == 0x24u);
    static_assert(sizeof(XModelWire) == 292u);
    static_assert(offsetof(XModelWire, boneCount) == 0x04u);
    static_assert(offsetof(XModelWire, scale) == 0x08u);
    static_assert(offsetof(XModelWire, noScalePartBits) == 0x0Cu);
    static_assert(offsetof(XModelWire, boneData) == 0x24u);
    static_assert(offsetof(XModelWire, materials) == 0x3Cu);
    static_assert(offsetof(XModelWire, lodInfo) == 0x40u);
    static_assert(offsetof(XModelWire, maxLoadedLod) == 0xE0u);
    static_assert(offsetof(XModelWire, numLods) == 0xE1u);
    static_assert(offsetof(XModelWire, collLod) == 0xE2u);
    static_assert(offsetof(XModelWire, flags) == 0xE3u);
    static_assert(offsetof(XModelWire, collisionSurfaces) == 0xE4u);
    static_assert(offsetof(XModelWire, collisionCount) == 0xE8u);
    static_assert(offsetof(XModelWire, contents) == 0xECu);
    static_assert(offsetof(XModelWire, boneInfo) == 0xF0u);
    static_assert(offsetof(XModelWire, radius) == 0xF4u);
    static_assert(offsetof(XModelWire, bounds) == 0xF8u);
    static_assert(offsetof(XModelWire, surfaceInfo) == 0x110u);
    static_assert(offsetof(XModelWire, memUsage) == 0x114u);
    static_assert(offsetof(XModelWire, physPreset) == 0x118u);
    static_assert(offsetof(XModelWire, physCollmap) == 0x11Cu);
    static_assert(offsetof(XModelWire, quantization) == 0x120u);

    struct ModelBufferExtent
    {
        size_t bytes, stride;
        unsigned kind;
    };
} // namespace IW5Xenon
