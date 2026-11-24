#pragma once

#include "Game/IW5Xenon/GfxWorldTypesIW5Xenon.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // gfxworld/<name>.json: the 724-byte root record (a blob, every count and scalar of the world as the fastfile stores
    // it), the base name, and each array the root points to: record arrays as blobs with the assets their records name
    // (images, materials, models) in JSON arrays, data buffers as blobs. Arrays that every element of a record array
    // points to are one blob holding them in order (sky surface indices, cell trees, portals, portal vertices, probe
    // indices, shadow indices, light hulls and their axes), each element's size taken from its record. Runtime buffers
    // hold no data in the fastfile; their sizes follow from the counts (GetGfxWorldRuntimeSizes).
    inline constexpr size_t GFXWORLD_ROOT_SIZE = 724u;

    // Pointer words of the root record.
    inline constexpr size_t GFXWORLD_ROOT_POINTERS[]{
        0x000, 0x004, 0x018, 0x038, 0x03C, 0x040, 0x044, 0x048, 0x04C, 0x054, 0x058, 0x05C, 0x064, 0x068, 0x070, 0x074, 0x078, 0x07C, 0x080, 0x088, 0x0B0,
        0x0D8, 0x118, 0x120, 0x128, 0x130, 0x138, 0x15C, 0x164, 0x168, 0x200, 0x204, 0x208, 0x20C, 0x210, 0x214, 0x218, 0x21C, 0x220, 0x224, 0x228, 0x25C,
        0x260, 0x264, 0x268, 0x26C, 0x270, 0x274, 0x278, 0x27C, 0x280, 0x284, 0x288, 0x28C, 0x2A4, 0x2A8, 0x2AC, 0x2B0, 0x2B4, 0x2B8, 0x2BC, 0x2C0, 0x2CC,
    };

    // Record sizes and their pointer words.
    inline constexpr size_t GFXWORLD_SKY_SIZE = 16u;
    inline constexpr size_t GFXWORLD_CELL_TREE_SIZE = 4u;
    inline constexpr size_t GFXWORLD_AABB_TREE_SIZE = 40u;
    inline constexpr size_t GFXWORLD_CELL_SIZE = 48u;
    inline constexpr size_t GFXWORLD_PORTAL_SIZE = 60u;
    inline constexpr size_t GFXWORLD_REFLECTION_IMAGE_SIZE = 4u;
    inline constexpr size_t GFXWORLD_LIGHTMAP_SIZE = 8u;
    inline constexpr size_t GFXWORLD_MATERIAL_MEMORY_SIZE = 8u;
    inline constexpr size_t GFXWORLD_SHADOW_SIZE = 12u;
    inline constexpr size_t GFXWORLD_LIGHT_REGION_SIZE = 8u;
    inline constexpr size_t GFXWORLD_LIGHT_HULL_SIZE = 80u;
    inline constexpr size_t GFXWORLD_SURFACE_SIZE = 24u;
    inline constexpr size_t GFXWORLD_MODEL_SIZE = 44u;

    inline constexpr size_t GFXWORLD_SKY_POINTERS[]{4u, 8u};
    inline constexpr size_t GFXWORLD_CELL_TREE_POINTERS[]{0u};
    inline constexpr size_t GFXWORLD_AABB_TREE_POINTERS[]{0x20u};
    inline constexpr size_t GFXWORLD_CELL_POINTERS[]{0x1Cu, 0x24u, 0x2Cu};
    inline constexpr size_t GFXWORLD_PORTAL_POINTERS[]{0x1Cu};
    inline constexpr size_t GFXWORLD_REFLECTION_IMAGE_POINTERS[]{0u};
    inline constexpr size_t GFXWORLD_LIGHTMAP_POINTERS[]{0u, 4u};
    inline constexpr size_t GFXWORLD_MATERIAL_MEMORY_POINTERS[]{0u};
    inline constexpr size_t GFXWORLD_SHADOW_POINTERS[]{4u, 8u};
    inline constexpr size_t GFXWORLD_LIGHT_REGION_POINTERS[]{4u};
    inline constexpr size_t GFXWORLD_LIGHT_HULL_POINTERS[]{0x4Cu};
    inline constexpr size_t GFXWORLD_SURFACE_POINTERS[]{0x10u};
    inline constexpr size_t GFXWORLD_MODEL_POINTERS[]{0x1Cu};

    // Offsets of the embedded records in the root.
    inline constexpr size_t GFXWORLD_DRAW = 0x50u;
    inline constexpr size_t GFXWORLD_LIGHT_GRID = 0xFCu;
    inline constexpr size_t GFXWORLD_STATIC_VISIBILITY = 0x22Cu;
    inline constexpr size_t GFXWORLD_DYNAMIC_VISIBILITY = 0x294u;

    inline std::uint32_t GfxWorldU32(const std::uint8_t* p, const size_t offset)
    {
        return static_cast<std::uint32_t>(p[offset]) << 24u | static_cast<std::uint32_t>(p[offset + 1u]) << 16u
               | static_cast<std::uint32_t>(p[offset + 2u]) << 8u | p[offset + 3u];
    }

    static_assert(GFXWORLD_ROOT_SIZE == sizeof(GfxWorldRecord));
    static_assert(GFXWORLD_SKY_SIZE == sizeof(GfxSkyRecord));
    static_assert(GFXWORLD_CELL_TREE_SIZE == sizeof(GfxCellTreeRecord));
    static_assert(GFXWORLD_AABB_TREE_SIZE == sizeof(GfxAabbTreeRecord));
    static_assert(GFXWORLD_CELL_SIZE == sizeof(GfxCellRecord));
    static_assert(GFXWORLD_PORTAL_SIZE == sizeof(GfxPortalRecord));
    static_assert(GFXWORLD_REFLECTION_IMAGE_SIZE == sizeof(GfxReflectionImageRecord));
    static_assert(GFXWORLD_LIGHTMAP_SIZE == sizeof(GfxLightmapArrayRecord));
    static_assert(GFXWORLD_MATERIAL_MEMORY_SIZE == sizeof(GfxMaterialMemoryRecord));
    static_assert(GFXWORLD_SHADOW_SIZE == sizeof(GfxShadowGeometryRecord));
    static_assert(GFXWORLD_LIGHT_REGION_SIZE == sizeof(GfxLightRegionRecord));
    static_assert(GFXWORLD_LIGHT_HULL_SIZE == sizeof(GfxLightRegionHullRecord));
    static_assert(GFXWORLD_SURFACE_SIZE == sizeof(GfxSurfaceRecord));
    static_assert(GFXWORLD_MODEL_SIZE == sizeof(GfxStaticModelDrawInstRecord));
    static_assert(GFXWORLD_DRAW == offsetof(GfxWorldRecord, draw));
    static_assert(GFXWORLD_LIGHT_GRID == offsetof(GfxWorldRecord, lightGrid));
    static_assert(GFXWORLD_STATIC_VISIBILITY == offsetof(GfxWorldRecord, dpvs));
    static_assert(GFXWORLD_DYNAMIC_VISIBILITY == offsetof(GfxWorldRecord, dpvsDyn));

    // The light grid's row count: the extent of its row axis (0 without row starts; std::nullopt-like 0 for a bad axis).
    inline std::uint64_t GfxWorldLightGridRows(const GfxWorldRecord& root)
    {
        const auto& grid = root.lightGrid;
        const std::uint32_t axis = grid.rowAxis;
        if (axis > 2u)
            return 0u;
        const std::uint16_t minimum = grid.mins[axis], maximum = grid.maxs[axis];
        return maximum < minimum ? 0u : std::uint64_t(maximum) - minimum + 1u;
    }

    // The runtime buffers in the order of GfxWorld (runtime scene bits, three runtime textures, eight runtime lighting
    // buffers, six static and eight dynamic visibility buffers, the runtime surface materials and bits), with the root
    // offset of their pointer, their alignment and size (TU24 GfxWorld load).
    struct GfxWorldRuntimeBuffer
    {
        const char* name;
        size_t pointer;
        unsigned alignment;
        std::uint64_t size;
    };

    inline constexpr size_t GFXWORLD_RUNTIME_COUNT = 1u + 3u + 8u + 6u + 2u + 8u;

    inline std::array<GfxWorldRuntimeBuffer, GFXWORLD_RUNTIME_COUNT> GetGfxWorldRuntimeBuffers(const GfxWorldRecord& root)
    {
        const auto& v = root.dpvs;
        const auto& dyn = root.dpvsDyn;
        const std::uint64_t cells = root.cellCount, words = (cells + 31u) / 32u, d0 = dyn.dynEntClientCount[0], d1 = dyn.dynEntClientCount[1];
        const auto lights = std::int64_t(root.primaryLightCount.Get());
        const auto nonSun = lights - std::int64_t(root.lastSunPrimaryLightIndex.Get()) - 1;
        const std::uint64_t n = nonSun < 0 ? 0u : static_cast<std::uint64_t>(nonSun);
        const std::uint64_t reflections = root.draw.reflectionProbeCount, lightmaps = root.draw.lightmapCount;
        const std::uint64_t surfaces = root.surfaceCount;
        const auto dynamic = [&](const size_t i, const size_t pointer, const char* name) -> GfxWorldRuntimeBuffer
        {
            const std::uint64_t count = dyn.dynEntClientWordCount[i % 2u];
            const auto stride = i < 2u ? cells * 4u : std::uint64_t{32u};
            return {name, pointer, i < 2u ? 4u : 16u, count * stride};
        };
        const auto dynCellBits = [](const size_t i)
        {
            return offsetof(GfxWorldRecord, dpvsDyn) + offsetof(GfxWorldDpvsDynamicRecord, dynEntCellBits) + i * sizeof(StoredPointer);
        };
        const auto dynVisData = [](const size_t kind, const size_t i)
        {
            return offsetof(GfxWorldRecord, dpvsDyn) + offsetof(GfxWorldDpvsDynamicRecord, dynEntVisData) + (kind * 3u + i) * sizeof(StoredPointer);
        };
        const auto smodelVisData = [](const size_t i)
        {
            return offsetof(GfxWorldRecord, dpvs) + offsetof(GfxWorldDpvsStaticRecord, smodelVisData) + i * sizeof(StoredPointer);
        };
        const auto surfaceVisData = [](const size_t i)
        {
            return offsetof(GfxWorldRecord, dpvs) + offsetof(GfxWorldDpvsStaticRecord, surfaceVisData) + i * sizeof(StoredPointer);
        };
        const auto lightDynEnt = [](const size_t i)
        {
            return offsetof(GfxWorldRecord, primaryLightDynEntShadowVis) + i * sizeof(StoredPointer);
        };
        constexpr auto draw = offsetof(GfxWorldRecord, draw);
        constexpr auto dpvs = offsetof(GfxWorldRecord, dpvs);
        return {
            {
             {"sceneBits", offsetof(GfxWorldRecord, sceneEntCellBits), 4u, cells * 2048u},
             {"reflectionTextures", draw + offsetof(GfxWorldDrawRecord, reflectionProbeTextures), 4u, reflections * 52u},
             {"lightmapTextures", draw + offsetof(GfxWorldDrawRecord, lightmapPrimaryTextures), 4u, lightmaps * 52u},
             {"lightmapTextures2", draw + offsetof(GfxWorldDrawRecord, lightmapSecondaryTextures), 4u, lightmaps * 52u},
             {"lighting0", offsetof(GfxWorldRecord, cellCasterBits), 4u, words * cells * 4u},
             {"lighting1", offsetof(GfxWorldRecord, cellHasSunLitSurfsBits), 4u, words * 4u},
             {"lighting2", offsetof(GfxWorldRecord, sceneDynModel), 4u, d0 * 6u},
             {"lighting3", offsetof(GfxWorldRecord, sceneDynBrush), 4u, d1 * 4u},
             {"lighting4", offsetof(GfxWorldRecord, primaryLightEntityShadowVis), 4u, n * 32768u},
             {"lighting5", lightDynEnt(0u), 4u, n * d0 * 4u},
             {"lighting6", lightDynEnt(1u), 4u, n * d1 * 4u},
             {"lighting7", offsetof(GfxWorldRecord, nonSunPrimaryLightForModelDynEnt), 1u, d0},
             {"staticVisibility0", smodelVisData(0u), 1u, v.smodelCount},
             {"staticVisibility1", smodelVisData(1u), 1u, v.smodelCount},
             {"staticVisibility2", smodelVisData(2u), 1u, v.smodelCount},
             {"staticVisibility3", surfaceVisData(0u), 1u, v.staticSurfaceCount},
             {"staticVisibility4", surfaceVisData(1u), 1u, v.staticSurfaceCount},
             {"staticVisibility5", surfaceVisData(2u), 1u, v.staticSurfaceCount},
             {"surfaceMaterials", dpvs + offsetof(GfxWorldDpvsStaticRecord, surfaceMaterials), 8u, surfaces * 8u},
             {"surfaceBits", dpvs + offsetof(GfxWorldDpvsStaticRecord, surfaceCastsSunShadow), 128u, std::uint64_t(v.surfaceVisDataCount) * 4u},
             dynamic(0u, dynCellBits(0u), "dynamicVisibility0"),
             dynamic(1u, dynCellBits(1u), "dynamicVisibility1"),
             dynamic(2u, dynVisData(0u, 0u), "dynamicVisibility2"),
             dynamic(3u, dynVisData(1u, 0u), "dynamicVisibility3"),
             dynamic(4u, dynVisData(0u, 1u), "dynamicVisibility4"),
             dynamic(5u, dynVisData(1u, 1u), "dynamicVisibility5"),
             dynamic(6u, dynVisData(0u, 2u), "dynamicVisibility6"),
             dynamic(7u, dynVisData(1u, 2u), "dynamicVisibility7"),
             }
        };
    }

    // The GfxWorld member of each runtime buffer, in the order of GetGfxWorldRuntimeBuffers.
    inline GfxWorldBuffer& GfxWorldRuntimeBufferOf(GfxWorld& world, const size_t i)
    {
        if (i == 0u)
            return world.runtimeSceneBits;
        if (i < 4u)
            return world.draw.runtimeTextures[i - 1u];
        if (i < 12u)
            return world.runtimeLighting[i - 4u];
        if (i < 18u)
            return world.staticVisibility.runtimeVisibility[i - 12u];
        if (i == 18u)
            return world.staticVisibility.runtimeSurfaceMaterials;
        if (i == 19u)
            return world.staticVisibility.runtimeSurfaceBits;
        return world.dynamicVisibility.runtime[i - 20u];
    }
} // namespace IW5Xenon
