#include "gfxworld_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/image/image_load_db.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodel/xmodel_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
using namespace IW5Xenon;

namespace
{
    std::uint32_t U32(const void* raw)
    {
        const auto* p = static_cast<const std::uint8_t*>(raw);
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    template<typename T> T* Pointer(std::uint32_t p)
    {
        return reinterpret_cast<T*>(std::uintptr_t(p));
    }

    [[noreturn]] void Reject(const char* text)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_GFXWORLD, text, -1);
    }
} // namespace

Loader_GfxWorld::Loader_GfxWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_GFXWORLD, zone, stream, context)
{
}

XAssetInfo<GfxWorld>* Loader_GfxWorld::Load(GfxWorld** asset)
{
    assert(asset);
    m_dependencies.clear();
    XAssetInfo<GfxWorld>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* value = LoadInline();
            auto* copy = m_memory.Alloc<GfxWorld>();
            std::memcpy(copy, value, sizeof(*copy));
            info = static_cast<XAssetInfo<GfxWorld>*>(LinkAsset(copy->name, copy, std::move(m_dependencies), {}, {}));
            *asset = info->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_GFXWORLD, *asset);
        }
    }
    m_stream.PopBlock();
    return info;
}

void Loader_GfxWorld::AddDependency(XAssetInfoGeneric* info)
{
    if (info && std::find(m_dependencies.begin(), m_dependencies.end(), info) == m_dependencies.end())
        m_dependencies.push_back(info);
}

void Loader_GfxWorld::LoadBuffer(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint64_t bytes, unsigned alignment)
{
    buffer = {};
    if (!selector)
        return;
    if (bytes > 0x7FFFFFFFu || bytes > std::numeric_limits<size_t>::max())
        Reject("GfxWorld buffer length");
    buffer.bytes = static_cast<size_t>(bytes);
    buffer.data = m_stream.Alloc<std::uint8_t>(alignment);
    m_stream.Load(buffer.data, buffer.bytes);
}

void Loader_GfxWorld::LoadRuntime(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint64_t bytes, unsigned alignment)
{
    m_stream.PushBlock(XFILE_BLOCK_RUNTIME);
    LoadBuffer(buffer, selector, bytes, alignment);
    m_stream.PopBlock();
}

template<typename T>
const std::uint8_t*
    Loader_GfxWorld::LoadArray(GfxWorldArray<T>& array, std::uint32_t selector, std::uint32_t count, unsigned alignment, bool registerRootLookup)
{
    array = {};
    array.count = count;
    if (!selector)
        return nullptr;
    constexpr size_t stride = sizeof(T{}.record);
    if (count > 0x7FFFFFFFu / stride || count > std::numeric_limits<size_t>::max() / sizeof(T))
        Reject("GfxWorld array length");
    m_stream.Alloc(alignment);
    const auto roots = m_stream.LoadWithFill(static_cast<size_t>(count) * stride);
    array.data = m_memory.Alloc<T>(count ? count : 1u);
    const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
    for (size_t i = 0; i < count; ++i)
    {
        array.data[i] = {};
        std::memcpy(&array.data[i].record, wire + i * stride, stride);
        if (registerRootLookup)
            m_stream.AddPointerLookup(&array.data[i], wire + i * stride);
    }
    return wire;
}

void Loader_GfxWorld::LoadImage(Image*& image, std::uint32_t selector, const void* wire)
{
    image = Pointer<Image>(selector);
    if (wire)
        m_stream.AddPointerLookup(&image, wire);
    Loader_Image loader(m_zone, m_stream, m_context);
    AddDependency(loader.Load(&image));
}

void Loader_GfxWorld::LoadMaterial(Material*& material, std::uint32_t selector, const void* wire)
{
    material = Pointer<Material>(selector);
    if (wire)
        m_stream.AddPointerLookup(&material, wire);
    Loader_Material loader(m_zone, m_stream, m_context);
    AddDependency(loader.Load(&material));
}

void Loader_GfxWorld::LoadModel(XModel*& model, std::uint32_t selector, const void* wire)
{
    model = Pointer<XModel>(selector);
    if (wire)
        m_stream.AddPointerLookup(&model, wire);
    Loader_XModel loader(m_zone, m_stream, m_context);
    AddDependency(loader.Load(&model));
}

void Loader_GfxWorld::LoadDraw(GfxWorldDraw& draw)
{
    const auto& s = draw.record;
    const std::uint32_t reflectionCount = s.reflectionProbeCount;
    const auto* images = LoadArray(draw.reflectionImages, s.reflectionProbes, reflectionCount, 4u);
    if (images)
        for (size_t i = 0; i < reflectionCount; ++i)
            LoadImage(draw.reflectionImages.data[i].image, draw.reflectionImages.data[i].record.image, images + i * sizeof(GfxReflectionImageRecord));
    LoadBuffer(draw.reflectionOrigins, s.reflectionProbeOrigins, std::uint64_t(reflectionCount) * 12u, 4u);
    LoadRuntime(draw.runtimeTextures[0], s.reflectionProbeTextures, std::uint64_t(reflectionCount) * 52u, 4u);
    const std::uint32_t references = s.reflectionProbeReferenceCount;
    LoadBuffer(draw.probeReferenceOrigins, s.reflectionProbeReferenceOrigins, std::uint64_t(references) * 12u, 4u);
    LoadBuffer(draw.probeReferences, s.reflectionProbeReferences, references, 1u);
    const std::uint32_t count = s.lightmapCount;
    const auto* maps = LoadArray(draw.lightmaps, s.lightmaps, count, 4u);
    if (maps)
        for (size_t i = 0; i < count; ++i)
        {
            const auto& map = draw.lightmaps.data[i].record;
            const auto* wire = maps + i * sizeof(GfxLightmapArrayRecord);
            LoadImage(draw.lightmaps.data[i].images[0], map.primary, wire + offsetof(GfxLightmapArrayRecord, primary));
            LoadImage(draw.lightmaps.data[i].images[1], map.secondary, wire + offsetof(GfxLightmapArrayRecord, secondary));
        }
    LoadRuntime(draw.runtimeTextures[1], s.lightmapPrimaryTextures, std::uint64_t(count) * 52u, 4u);
    LoadRuntime(draw.runtimeTextures[2], s.lightmapSecondaryTextures, std::uint64_t(count) * 52u, 4u);
    // Embedded root fields are mapped while TEMP is active in LoadInline.
    LoadImage(draw.additionalImages[0], s.lightmapOverridePrimary, nullptr);
    LoadImage(draw.additionalImages[1], s.lightmapOverrideSecondary, nullptr);
    LoadBuffer(draw.vertices, s.vertices, std::uint64_t(s.vertexCount) * 44u, 4u);
    LoadBuffer(draw.vertexLayers, s.vertexLayerData, s.vertexLayerDataSize, 1u);
    LoadBuffer(draw.indices, s.indices, std::uint64_t(s.indexCount) * 2u, 2u);
}

void Loader_GfxWorld::LoadLighting(GfxWorld& world)
{
    const auto& s = world.record;
    auto& grid = world.lightGrid;
    const auto& g = grid.record;
    std::uint64_t rows = 0;
    if (g.rowDataStart)
    {
        const std::uint32_t axis = g.rowAxis;
        if (axis > 2u)
            Reject("light-grid row axis");
        const std::uint16_t minimum = g.mins[axis], maximum = g.maxs[axis];
        if (maximum < minimum)
            Reject("light-grid row bounds");
        rows = std::uint64_t(maximum) - minimum + 1u;
    }
    LoadBuffer(grid.rowStarts, g.rowDataStart, rows * 2u, 2u);
    LoadBuffer(grid.rawRows, g.rawRowData, g.rawRowDataSize, 1u);
    LoadBuffer(grid.entries, g.entries, std::uint64_t(g.entryCount) * 4u, 4u);
    LoadBuffer(grid.colors, g.colors, std::uint64_t(g.colorCount) * 168u, 4u);
    LoadBuffer(world.brushModels, s.models, std::uint64_t(s.modelCount) * 56u, 4u);
    const std::uint32_t count = s.materialMemoryCount;
    const auto* memory = LoadArray(world.materialMemory, s.materialMemory, count, 4u, false);
    if (memory)
        for (size_t i = 0; i < count; ++i)
            LoadMaterial(world.materialMemory.data[i].material, world.materialMemory.data[i].record.material, memory + i * sizeof(GfxMaterialMemoryRecord));
    LoadMaterial(world.sunMaterials[0], s.sun.spriteMaterial, nullptr);
    LoadMaterial(world.sunMaterials[1], s.sun.flareMaterial, nullptr);
    LoadImage(world.outdoorImage, s.outdoorImage, nullptr);
    const std::uint64_t cells = s.cellCount, words = (cells + 31u) / 32u, d0 = s.dpvsDyn.dynEntClientCount[0], d1 = s.dpvsDyn.dynEntClientCount[1];
    const std::uint32_t lights = s.primaryLightCount;
    const auto nonSun = std::int64_t(lights) - s.lastSunPrimaryLightIndex.Get() - 1;
    const std::uint32_t lightEntityVis = s.primaryLightEntityShadowVis;
    const std::uint32_t lightModelVis = s.primaryLightDynEntShadowVis[0], lightBrushVis = s.primaryLightDynEntShadowVis[1];
    if (nonSun < 0 && (lightEntityVis || lightModelVis || lightBrushVis))
        Reject("runtime non-sun-light count");
    const auto n = nonSun < 0 ? std::uint64_t{0} : static_cast<std::uint64_t>(nonSun);
    // Validate products before multiplying by the byte stride.
    if (lightModelVis && n * d0 > 0x7FFFFFFFu / 4u)
        Reject("runtime light/model extent");
    if (lightBrushVis && n * d1 > 0x7FFFFFFFu / 4u)
        Reject("runtime light/brush extent");
    const std::uint64_t sizes[8] = {words * cells * 4u, words * 4u, d0 * 6u, d1 * 4u, n * 32768u, n * d0 * 4u, n * d1 * 4u, d0};
    const std::uint32_t runtimeLighting[8] = {
        s.cellCasterBits,
        s.cellHasSunLitSurfsBits,
        s.sceneDynModel,
        s.sceneDynBrush,
        lightEntityVis,
        lightModelVis,
        lightBrushVis,
        s.nonSunPrimaryLightForModelDynEnt,
    };
    for (size_t i = 0; i < 8u; ++i)
        LoadRuntime(world.runtimeLighting[i], runtimeLighting[i], sizes[i], i == 7u ? 1u : 4u);
    const auto* shadows = LoadArray(world.shadows, s.shadowGeom, lights, 4u);
    if (shadows)
        for (size_t i = 0; i < lights; ++i)
        {
            const auto* wire = shadows + i * sizeof(GfxShadowGeometryRecord);
            auto& shadow = world.shadows.data[i];
            m_stream.AddPointerLookup(&shadow.indices[0].data, wire + offsetof(GfxShadowGeometryRecord, sortedSurfIndex));
            LoadBuffer(shadow.indices[0], shadow.record.sortedSurfIndex, std::uint64_t(shadow.record.surfaceCount) * 2u, 2u);
            m_stream.AddPointerLookup(&shadow.indices[1].data, wire + offsetof(GfxShadowGeometryRecord, smodelIndex));
            LoadBuffer(shadow.indices[1], shadow.record.smodelIndex, std::uint64_t(shadow.record.smodelCount) * 2u, 2u);
        }
    const auto* regions = LoadArray(world.lightRegions, s.lightRegion, lights, 4u);
    if (regions)
        for (size_t i = 0; i < lights; ++i)
        {
            auto& region = world.lightRegions.data[i];
            const auto* wire = regions + i * sizeof(GfxLightRegionRecord);
            m_stream.AddPointerLookup(&region.hulls.data, wire + offsetof(GfxLightRegionRecord, hulls));
            const std::uint32_t hullCount = region.record.hullCount;
            const auto* hulls = LoadArray(region.hulls, region.record.hulls, hullCount, 4u);
            if (hulls)
                for (size_t j = 0; j < hullCount; ++j)
                {
                    auto& hull = region.hulls.data[j];
                    const auto* h = hulls + j * sizeof(GfxLightRegionHullRecord);
                    m_stream.AddPointerLookup(&hull.axes.data, h + offsetof(GfxLightRegionHullRecord, axis));
                    LoadBuffer(hull.axes, hull.record.axis, std::uint64_t(hull.record.axisCount) * 20u, 4u);
                }
        }
}

void Loader_GfxWorld::LoadVisibility(GfxWorld& world)
{
    auto& v = world.staticVisibility;
    const auto& s = v.record;
    const std::uint32_t modelCount = s.smodelCount, surfaceCount = world.record.surfaceCount;
    for (size_t i = 0; i < 3u; ++i)
        LoadRuntime(v.runtimeVisibility[i], s.smodelVisData[i], s.smodelCount, 1u);
    for (size_t i = 0; i < 3u; ++i)
        LoadRuntime(v.runtimeVisibility[i + 3u], s.surfaceVisData[i], s.staticSurfaceCount, 1u);
    LoadBuffer(v.sortedSurfaceIndices, s.sortedSurfIndex, std::uint64_t(s.staticSurfaceCount) * 2u, 2u);
    LoadBuffer(v.modelInstances, s.smodelInsts, std::uint64_t(modelCount) * 36u, 4u);
    const auto* surfaces = LoadArray(v.surfaces, s.surfaces, surfaceCount, 4u);
    if (surfaces)
        for (size_t i = 0; i < surfaceCount; ++i)
        {
            const auto* wire = surfaces + i * sizeof(GfxSurfaceRecord) + offsetof(GfxSurfaceRecord, material);
            LoadMaterial(v.surfaces.data[i].material, v.surfaces.data[i].record.material, wire);
        }
    LoadBuffer(v.surfaceBounds, s.surfacesBounds, std::uint64_t(surfaceCount) * 32u, 4u);
    const auto* models = LoadArray(v.models, s.smodelDrawInsts, modelCount, 4u);
    if (models)
        for (size_t i = 0; i < modelCount; ++i)
        {
            const auto* wire = models + i * sizeof(GfxStaticModelDrawInstRecord) + offsetof(GfxStaticModelDrawInstRecord, model);
            LoadModel(v.models.data[i].model, v.models.data[i].record.model, wire);
        }
    LoadRuntime(v.runtimeSurfaceMaterials, s.surfaceMaterials, std::uint64_t(surfaceCount) * 8u, 8u);
    LoadRuntime(v.runtimeSurfaceBits, s.surfaceCastsSunShadow, std::uint64_t(s.surfaceVisDataCount) * 4u, 128u);
    auto& dynamic = world.dynamicVisibility;
    const auto& d = dynamic.record;
    const std::uint64_t cells = world.record.cellCount;
    const std::uint32_t pointers[8] = {
        d.dynEntCellBits[0],
        d.dynEntCellBits[1],
        d.dynEntVisData[0][0],
        d.dynEntVisData[1][0],
        d.dynEntVisData[0][1],
        d.dynEntVisData[1][1],
        d.dynEntVisData[0][2],
        d.dynEntVisData[1][2],
    };
    for (size_t i = 0; i < 8u; ++i)
    {
        const auto selector = pointers[i];
        const std::uint64_t count = d.dynEntClientWordCount[i % 2u];
        const auto stride = i < 2u ? cells * 4u : std::uint64_t{32u};
        if (selector && stride && count > 0x7FFFFFFFu / stride)
            Reject("dynamic visibility buffer extent");
        LoadRuntime(dynamic.runtime[i], selector, count * stride, i < 2u ? 4u : 16u);
    }
    LoadBuffer(world.heroLights, world.record.heroOnlyLights, std::uint64_t(world.record.heroOnlyLightCount) * 68u, 4u);
}

void Loader_GfxWorld::LoadPlanes(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint32_t count)
{
    buffer = {};
    if (!selector)
        return;
    if (count > 0x7FFFFFFFu / 20u)
        Reject("world plane count");
    auto* pools = &m_context;
    if (selector == 0xFFFFFFFFu)
    {
        LoadBuffer(buffer, selector, std::uint64_t(count) * 20u, 4u);
        auto* planes = reinterpret_cast<PhysicsPlane*>(buffer.data);
        pools->m_physics_plane_extents[planes] = count;
        for (size_t i = 0; i < count; ++i)
        {
            m_stream.AddPointerLookup(planes + i, planes + i);
            pools->m_physics_plane_extents[planes + i] = count - i;
        }
    }
    else
    {
        auto* planes = static_cast<PhysicsPlane*>(m_stream.ConvertOffsetToPointerLookup(Pointer<void>(selector)).Expect());
        if (pools->m_physics_plane_extents.find(planes) == pools->m_physics_plane_extents.end())
            Reject("unknown world plane alias");
        const auto address = reinterpret_cast<std::uintptr_t>(planes);
        for (size_t i = 0; i < count; ++i)
        {
            const auto offset = i * 20u;
            if (address > std::numeric_limits<std::uintptr_t>::max() - offset)
                Reject("world plane alias overflow");
            const auto found = pools->m_physics_plane_extents.find(reinterpret_cast<PhysicsPlane*>(address + offset));
            if (found == pools->m_physics_plane_extents.end() || found->second == 0u)
                Reject("world plane alias extent");
        }
        buffer.data = reinterpret_cast<std::uint8_t*>(planes);
        buffer.bytes = static_cast<size_t>(count) * 20u;
    }
}

void Loader_GfxWorld::LoadModelIndices(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint16_t count)
{
    buffer = {};
    if (!selector)
        return;
    auto* pools = &m_context;
    if (selector == 0xFFFFFFFFu)
    {
        LoadBuffer(buffer, selector, std::uint64_t(count) * 2u, 2u);
        pools->m_gfx_world_index_extents[reinterpret_cast<std::uintptr_t>(buffer.data)] = buffer.bytes;
    }
    else
    {
        auto* data = static_cast<std::uint8_t*>(m_stream.ConvertOffsetToPointerNative(Pointer<void>(selector)));
        const auto address = reinterpret_cast<std::uintptr_t>(data);
        const auto bytes = static_cast<size_t>(count) * 2u;
        auto found = pools->m_gfx_world_index_extents.upper_bound(address);
        if (found == pools->m_gfx_world_index_extents.begin())
            Reject("unknown AABB model-index alias");
        --found;
        const auto offset = address - found->first;
        if (offset % 2u || offset > found->second || bytes > found->second - offset)
            Reject("AABB model-index alias extent");
        buffer.data = data;
        buffer.bytes = bytes;
    }
}

void Loader_GfxWorld::LoadGeometry(GfxWorld& world)
{
    const auto& s = world.record;
    const std::uint32_t skyCount = s.skyCount;
    const auto* skies = LoadArray(world.skies, s.skies, skyCount, 4u);
    if (skies)
        for (size_t i = 0; i < skyCount; ++i)
        {
            auto& sky = world.skies.data[i];
            const auto* wire = skies + i * sizeof(GfxSkyRecord);
            m_stream.AddPointerLookup(&sky.surfaceIndices.data, wire + offsetof(GfxSkyRecord, skyStartSurfs));
            LoadBuffer(sky.surfaceIndices, sky.record.skyStartSurfs, std::uint64_t(sky.record.skySurfCount) * 4u, 4u);
            LoadImage(sky.image, sky.record.skyImage, wire + offsetof(GfxSkyRecord, skyImage));
        }
    LoadPlanes(world.planes, s.planes, s.planeCount);
    LoadBuffer(world.nodes, s.nodes, std::uint64_t(s.nodeCount) * 2u, 2u);
    const std::uint32_t cellCount = s.cellCount;
    LoadRuntime(world.runtimeSceneBits, s.sceneEntCellBits, std::uint64_t(cellCount) * 2048u, 4u);
    LoadBuffer(world.cellTreeCounts, s.aabbTreeCounts, std::uint64_t(cellCount) * 4u, 4u);
    const auto* cells = LoadArray(world.cellTrees, s.aabbTrees, cellCount, 128u);
    if (cells)
        for (size_t i = 0; i < cellCount; ++i)
        {
            auto& cell = world.cellTrees.data[i];
            const std::uint32_t selector = cell.record.aabbTree;
            m_stream.AddPointerLookup(&cell.trees.data, cells + i * sizeof(GfxCellTreeRecord));
            if (!selector)
                continue;
            if (!world.cellTreeCounts.data || world.cellTreeCounts.bytes < (i + 1u) * 4u)
                Reject("missing cell tree count");
            const auto count = U32(world.cellTreeCounts.data + i * 4u);
            const auto* trees = LoadArray(cell.trees, selector, count, 4u);
            for (size_t j = 0; j < count; ++j)
            {
                auto& tree = cell.trees.data[j];
                const auto* wire = trees + j * sizeof(GfxAabbTreeRecord);
                m_stream.AddPointerLookup(&tree.modelIndices.data, wire + offsetof(GfxAabbTreeRecord, smodelIndexes));
                LoadModelIndices(tree.modelIndices, tree.record.smodelIndexes, tree.record.smodelIndexCount);
            }
        }
    const auto* cellRoots = LoadArray(world.cells, s.cells, cellCount, 4u);
    if (cellRoots)
        for (size_t i = 0; i < cellCount; ++i)
        {
            auto& cell = world.cells.data[i];
            const auto* wire = cellRoots + i * sizeof(GfxCellRecord);
            m_stream.AddPointerLookup(&cell.portals.data, wire + offsetof(GfxCellRecord, portals));
            const std::uint32_t count = cell.record.portalCount;
            const auto* portals = LoadArray(cell.portals, cell.record.portals, count, 4u);
            if (portals)
                for (size_t j = 0; j < count; ++j)
                {
                    auto& portal = cell.portals.data[j];
                    const auto* p = portals + j * sizeof(GfxPortalRecord);
                    m_stream.AddPointerLookup(&portal.vertices.data, p + offsetof(GfxPortalRecord, vertices));
                    LoadBuffer(portal.vertices, portal.record.vertices, std::uint64_t(portal.record.vertexCount) * 12u, 4u);
                }
            m_stream.AddPointerLookup(&cell.probeIndices[0].data, wire + offsetof(GfxCellRecord, reflectionProbes));
            LoadBuffer(cell.probeIndices[0], cell.record.reflectionProbes, cell.record.reflectionProbeCount, 1u);
            m_stream.AddPointerLookup(&cell.probeIndices[1].data, wire + offsetof(GfxCellRecord, reflectionProbeReferences));
            LoadBuffer(cell.probeIndices[1], cell.record.reflectionProbeReferences, cell.record.reflectionProbeReferenceCount, 1u);
        }
}

GfxWorld* Loader_GfxWorld::LoadInline()
{
    auto* world = m_stream.AllocOutOfBlock<GfxWorld>(4u);
    *world = {};
    const auto root = m_stream.LoadWithFill(sizeof(GfxWorldRecord));
    std::memcpy(&world->record, root.BlockBuffer(0u), sizeof(GfxWorldRecord));
    world->name = Pointer<const char>(world->record.name);
    world->baseName = Pointer<const char>(world->record.baseName);
    if (!world->name || !world->baseName)
        Reject("GfxWorld name");
    world->draw.record = world->record.draw;
    world->lightGrid.record = world->record.lightGrid;
    world->staticVisibility.record = world->record.dpvs;
    world->dynamicVisibility.record = world->record.dpvsDyn;
    // All of these wire fields belong to the TEMP root, including embedded structs.
    const auto bind = [&](void* field, size_t offset)
    {
        m_stream.AddPointerLookup(field, root.BlockBuffer(offset));
    };
    bind(&world->name, 0u);
    bind(&world->baseName, 4u);
    bind(&world->skies.data, 0x18u);
    bind(&world->planes.data, 0x38u);
    bind(&world->nodes.data, 0x3Cu);
    bind(&world->runtimeSceneBits.data, 0x40u);
    bind(&world->cellTreeCounts.data, 0x44u);
    bind(&world->cellTrees.data, 0x48u);
    bind(&world->cells.data, 0x4Cu);
    auto& draw = world->draw;
    bind(&draw.reflectionImages.data, 0x54u);
    bind(&draw.reflectionOrigins.data, 0x58u);
    bind(&draw.runtimeTextures[0].data, 0x5Cu);
    bind(&draw.probeReferenceOrigins.data, 0x64u);
    bind(&draw.probeReferences.data, 0x68u);
    bind(&draw.lightmaps.data, 0x70u);
    bind(&draw.runtimeTextures[1].data, 0x74u);
    bind(&draw.runtimeTextures[2].data, 0x78u);
    bind(&draw.additionalImages[0], 0x7Cu);
    bind(&draw.additionalImages[1], 0x80u);
    bind(&draw.vertices.data, 0x88u);
    bind(&draw.vertexLayers.data, 0xB0u);
    bind(&draw.indices.data, 0xD8u);
    bind(&world->lightGrid.rowStarts.data, 0x118u);
    bind(&world->lightGrid.rawRows.data, 0x120u);
    bind(&world->lightGrid.entries.data, 0x128u);
    bind(&world->lightGrid.colors.data, 0x130u);
    bind(&world->brushModels.data, 0x138u);
    bind(&world->materialMemory.data, 0x15Cu);
    bind(&world->sunMaterials[0], 0x164u);
    bind(&world->sunMaterials[1], 0x168u);
    bind(&world->outdoorImage, 0x200u);
    for (size_t i = 0; i < 8u; ++i)
        bind(&world->runtimeLighting[i].data, 0x204u + i * 4u);
    bind(&world->shadows.data, 0x224u);
    bind(&world->lightRegions.data, 0x228u);
    auto& stat = world->staticVisibility;
    for (size_t i = 0; i < 6u; ++i)
        bind(&stat.runtimeVisibility[i].data, 0x25Cu + i * 4u);
    bind(&stat.sortedSurfaceIndices.data, 0x274u);
    bind(&stat.modelInstances.data, 0x278u);
    bind(&stat.surfaces.data, 0x27Cu);
    bind(&stat.surfaceBounds.data, 0x280u);
    bind(&stat.models.data, 0x284u);
    bind(&stat.runtimeSurfaceMaterials.data, 0x288u);
    bind(&stat.runtimeSurfaceBits.data, 0x28Cu);
    const unsigned dynamicOffsets[8] = {0x10u, 0x14u, 0x18u, 0x24u, 0x1Cu, 0x28u, 0x20u, 0x2Cu};
    for (size_t i = 0; i < 8u; ++i)
        bind(&world->dynamicVisibility.runtime[i].data, 0x294u + dynamicOffsets[i]);
    bind(&world->heroLights.data, 0x2CCu);
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &world->name;
    LoadXString(false);
    varXString = &world->baseName;
    LoadXString(false);
    LoadGeometry(*world);
    LoadDraw(world->draw);
    LoadLighting(*world);
    LoadVisibility(*world);
    m_stream.PopBlock();
    return world;
}
