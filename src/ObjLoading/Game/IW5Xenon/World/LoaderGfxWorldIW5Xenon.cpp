#include "LoaderGfxWorldIW5Xenon.h"

#include "Game/IW5Xenon/World/GfxWorldFileIW5Xenon.h"
#include "WorldLoadIW5Xenon.h"

#include <algorithm>

using namespace IW5Xenon;

namespace
{
    // Reads the arrays every element of a record array points to, in order, from one blob.
    class ChildReader
    {
    public:
        ChildReader(MemoryManager& memory, const std::pair<const std::uint8_t*, size_t>& bytes, const char* what)
            : m_memory(memory),
              m_data(bytes.first),
              m_size(bytes.second),
              m_what(what)
        {
        }

        std::uint8_t* Next(const std::uint64_t size)
        {
            if (size > m_size - m_offset)
                throw WorldFileError(std::format("{} ends before the records' sizes", m_what));
            auto* copy = m_memory.Alloc<std::uint8_t>(static_cast<size_t>(size));
            std::memcpy(copy, m_data + m_offset, static_cast<size_t>(size));
            m_offset += static_cast<size_t>(size);
            return copy;
        }

        void Buffer(GfxWorldBuffer& buffer, const std::uint64_t size)
        {
            buffer = {};
            if (!size)
                return;
            buffer.data = Next(size);
            buffer.bytes = static_cast<size_t>(size);
        }

        void End() const
        {
            if (m_offset != m_size)
                throw WorldFileError(std::format("{} has more bytes than the records give", m_what));
        }

    private:
        MemoryManager& m_memory;
        const std::uint8_t* m_data;
        size_t m_size;
        size_t m_offset = 0u;
        const char* m_what;
    };

    class GfxWorldBuilder
    {
    public:
        GfxWorldBuilder(MemoryManager& memory, WorldFile& file, GfxWorld& world, GenericAssetRegistration& registration, AssetCreationContext& context)
            : m_memory(memory),
              m_file(file),
              m_world(world),
              m_registration(registration),
              m_context(context),
              m_json(file.Json())
        {
        }

        void Build()
        {
            auto& w = m_world;
            const auto root = m_file.Get(WorldMember(m_json, "record"), "the root record");
            if (root.second != GFXWORLD_ROOT_SIZE)
                throw WorldFileError(std::format("the root record is not {} bytes", GFXWORLD_ROOT_SIZE));
            std::memcpy(&w.record, root.first, GFXWORLD_ROOT_SIZE);
            WorldZeroWords(StoredBytes(w.record), GFXWORLD_ROOT_POINTERS);
            w.draw.record = w.record.draw;
            w.lightGrid.record = w.record.lightGrid;
            w.staticVisibility.record = w.record.dpvs;
            w.dynamicVisibility.record = w.record.dpvsDyn;
            w.baseName = WorldString(m_memory, m_json, "baseName");
            if (!w.baseName)
                throw WorldFileError("the world has no base name");

            const auto& s = w.record;
            const auto& d = s.draw;
            const auto& g = s.lightGrid;
            const auto& v = s.dpvs;
            const std::uint32_t cells = s.cellCount;
            const std::uint32_t lights = s.primaryLightCount;

            // Geometry, in the order the game loads it (and its assets)
            if (const auto& jSkies = WorldMember(m_json, "skies"); !jSkies.is_null())
            {
                Records(w.skies, jSkies, s.skyCount, GFXWORLD_SKY_POINTERS, "skies");
                ChildReader indices(m_memory, m_file.Get(WorldMember(jSkies, "surfaceIndices"), "the sky surface indices"), "the sky surface indices");
                const auto& jImages = Names(jSkies, "images", w.skies.count);
                for (size_t i = 0u; i < w.skies.count; i++)
                {
                    indices.Buffer(w.skies.data[i].surfaceIndices, std::uint64_t(w.skies.data[i].record.skySurfCount) * 4u);
                    w.skies.data[i].image = Dependency<AssetImage>(jImages[i], "image");
                }
                indices.End();
            }
            Buffer(w.planes, "planes", std::uint64_t(s.planeCount) * 20u);
            Buffer(w.nodes, "nodes", std::uint64_t(s.nodeCount) * 2u);
            Buffer(w.cellTreeCounts, "cellTreeCounts", std::uint64_t(cells) * 4u);
            if (const auto& jTrees = WorldMember(m_json, "cellTrees"); !jTrees.is_null())
                CellTrees(jTrees, cells);
            if (const auto& jCells = WorldMember(m_json, "cells"); !jCells.is_null())
                Cells(jCells, cells);

            // Draw
            auto& draw = w.draw;
            if (const auto& jImages = WorldMember(m_json, "reflectionImages"); !jImages.is_null())
            {
                Records(draw.reflectionImages, jImages, d.reflectionProbeCount, GFXWORLD_REFLECTION_IMAGE_POINTERS, "reflection images");
                const auto& jNames = Names(jImages, "images", draw.reflectionImages.count);
                for (size_t i = 0u; i < draw.reflectionImages.count; i++)
                    draw.reflectionImages.data[i].image = Dependency<AssetImage>(jNames[i], "image");
            }
            Buffer(draw.reflectionOrigins, "reflectionOrigins", std::uint64_t(d.reflectionProbeCount) * 12u);
            Buffer(draw.probeReferenceOrigins, "probeReferenceOrigins", std::uint64_t(d.reflectionProbeReferenceCount) * 12u);
            Buffer(draw.probeReferences, "probeReferences", d.reflectionProbeReferenceCount);
            if (const auto& jMaps = WorldMember(m_json, "lightmaps"); !jMaps.is_null())
            {
                Records(draw.lightmaps, jMaps, d.lightmapCount, GFXWORLD_LIGHTMAP_POINTERS, "lightmaps");
                const auto& jNames = Names(jMaps, "images", draw.lightmaps.count);
                for (size_t i = 0u; i < draw.lightmaps.count; i++)
                {
                    if (!jNames[i].is_array() || jNames[i].size() != 2u)
                        throw WorldFileError("a lightmap does not name two images");
                    for (size_t k = 0u; k < 2u; k++)
                        draw.lightmaps.data[i].images[k] = Dependency<AssetImage>(jNames[i][k], "image");
                }
            }
            if (const auto& jImages = WorldMember(m_json, "additionalImages"); !jImages.is_null())
            {
                if (!jImages.is_array() || jImages.size() != 2u)
                    throw WorldFileError("\"additionalImages\" does not name two images");
                for (size_t k = 0u; k < 2u; k++)
                    draw.additionalImages[k] = Dependency<AssetImage>(jImages[k], "image");
            }
            Buffer(draw.vertices, "vertices", std::uint64_t(d.vertexCount) * 44u);
            Buffer(draw.vertexLayers, "vertexLayers", d.vertexLayerDataSize);
            Buffer(draw.indices, "indices", std::uint64_t(d.indexCount) * 2u);

            // Lighting
            Buffer(w.lightGrid.rowStarts, "lightGridRowStarts", GfxWorldLightGridRows(s) * 2u);
            Buffer(w.lightGrid.rawRows, "lightGridRawRows", g.rawRowDataSize);
            Buffer(w.lightGrid.entries, "lightGridEntries", std::uint64_t(g.entryCount) * 4u);
            Buffer(w.lightGrid.colors, "lightGridColors", std::uint64_t(g.colorCount) * 168u);
            Buffer(w.brushModels, "brushModels", std::uint64_t(s.modelCount) * 56u);
            if (const auto& jMemory = WorldMember(m_json, "materialMemory"); !jMemory.is_null())
            {
                Records(w.materialMemory, jMemory, s.materialMemoryCount, GFXWORLD_MATERIAL_MEMORY_POINTERS, "material memory");
                const auto& jNames = Names(jMemory, "materials", w.materialMemory.count);
                for (size_t i = 0u; i < w.materialMemory.count; i++)
                    w.materialMemory.data[i].material = Dependency<AssetMaterial>(jNames[i], "material");
            }
            if (const auto& jSun = WorldMember(m_json, "sunMaterials"); !jSun.is_null())
            {
                if (!jSun.is_array() || jSun.size() != 2u)
                    throw WorldFileError("\"sunMaterials\" does not name two materials");
                for (size_t k = 0u; k < 2u; k++)
                    w.sunMaterials[k] = Dependency<AssetMaterial>(jSun[k], "material");
            }
            w.outdoorImage = Dependency<AssetImage>(WorldMember(m_json, "outdoorImage"), "image");
            if (const auto& jShadows = WorldMember(m_json, "shadows"); !jShadows.is_null())
            {
                Records(w.shadows, jShadows, lights, GFXWORLD_SHADOW_POINTERS, "shadows");
                ChildReader indices(m_memory, m_file.Get(WorldMember(jShadows, "indices"), "the shadow indices"), "the shadow indices");
                for (size_t i = 0u; i < w.shadows.count; i++)
                    for (size_t k = 0u; k < 2u; k++)
                    {
                        const auto& shadow = w.shadows.data[i].record;
                        indices.Buffer(w.shadows.data[i].indices[k], std::uint64_t(k ? shadow.smodelCount : shadow.surfaceCount) * 2u);
                    }
                indices.End();
            }
            if (const auto& jRegions = WorldMember(m_json, "lightRegions"); !jRegions.is_null())
                LightRegions(jRegions, lights);

            // Visibility
            auto& stat = w.staticVisibility;
            const std::uint32_t surfaces = s.surfaceCount, models = v.smodelCount;
            Buffer(stat.sortedSurfaceIndices, "sortedSurfaceIndices", std::uint64_t(v.staticSurfaceCount) * 2u);
            Buffer(stat.modelInstances, "modelInstances", std::uint64_t(models) * 36u);
            if (const auto& jSurfaces = WorldMember(m_json, "surfaces"); !jSurfaces.is_null())
            {
                Records(stat.surfaces, jSurfaces, surfaces, GFXWORLD_SURFACE_POINTERS, "surfaces");
                const auto& jNames = Names(jSurfaces, "materials", stat.surfaces.count);
                for (size_t i = 0u; i < stat.surfaces.count; i++)
                    stat.surfaces.data[i].material = Dependency<AssetMaterial>(jNames[i], "material");
            }
            Buffer(stat.surfaceBounds, "surfaceBounds", std::uint64_t(surfaces) * 32u);
            if (const auto& jModels = WorldMember(m_json, "models"); !jModels.is_null())
            {
                Records(stat.models, jModels, models, GFXWORLD_MODEL_POINTERS, "models");
                const auto& jNames = Names(jModels, "models", stat.models.count);
                for (size_t i = 0u; i < stat.models.count; i++)
                    stat.models.data[i].model = Dependency<AssetXModel>(jNames[i], "model");
            }
            Buffer(w.heroLights, "heroLights", std::uint64_t(s.heroOnlyLightCount) * 68u);

            // Runtime buffers hold no data: only their presence and size are written.
            const auto& jAbsent = WorldArray(m_json, "absentRuntime");
            const auto runtime = GetGfxWorldRuntimeBuffers(s);
            for (size_t i = 0u; i < runtime.size(); i++)
            {
                const auto absent = jAbsent.is_array() && std::ranges::find(jAbsent, nlohmann::json(runtime[i].name)) != jAbsent.end();
                if (absent || !runtime[i].size)
                    continue;
                if (runtime[i].size > 0x7FFFFFFFu)
                    throw WorldFileError(std::format("runtime buffer {} is too large", runtime[i].name));
                auto& buffer = GfxWorldRuntimeBufferOf(w, i);
                buffer.bytes = static_cast<size_t>(runtime[i].size);
                buffer.data = m_memory.Alloc<std::uint8_t>(buffer.bytes);
            }
        }

    private:
        template<typename AssetType> typename AssetType::Type* Dependency(const nlohmann::json& jName, const char* what)
        {
            return WorldDependency<AssetType>(m_context, m_registration, jName, what);
        }

        // A data buffer: its blob, whose size must be the one the counts give.
        void Buffer(GfxWorldBuffer& buffer, const char* name, const std::uint64_t size)
        {
            buffer = {};
            const auto& jRef = WorldMember(m_json, name);
            if (jRef.is_null())
                return;
            buffer.data = m_file.Copy(m_memory, jRef, buffer.bytes, name);
            if (buffer.bytes != size)
                throw WorldFileError(std::format("\"{}\" has {} bytes, the counts give {}", name, buffer.bytes, size));
            if (!buffer.data)
                buffer.data = m_memory.Alloc<std::uint8_t>(1u);
        }

        template<typename T, size_t N>
        void Records(GfxWorldArray<T>& array, const nlohmann::json& jArray, const std::uint64_t count, const size_t (&pointers)[N], const char* what)
        {
            constexpr auto stride = sizeof(T{}.record);
            const auto bytes = m_file.Get(WorldMember(jArray, "records"), what, stride);
            if (bytes.second / stride != count)
                throw WorldFileError(std::format("{} has {} records, the counts give {}", what, bytes.second / stride, count));
            FromBytes(array, bytes.first, static_cast<size_t>(count), pointers);
        }

        template<typename T, size_t N> void FromBytes(GfxWorldArray<T>& array, const std::uint8_t* bytes, const size_t count, const size_t (&pointers)[N])
        {
            constexpr auto stride = sizeof(T{}.record);
            array.count = static_cast<std::uint32_t>(count);
            array.data = m_memory.Alloc<T>(count ? count : 1u);
            for (size_t i = 0u; i < count; i++)
            {
                std::memcpy(&array.data[i].record, bytes + i * stride, stride);
                WorldZeroWords(StoredBytes(array.data[i].record), pointers);
            }
        }

        static const nlohmann::json& Names(const nlohmann::json& jArray, const char* name, const size_t count)
        {
            const auto& jNames = WorldArray(jArray, name);
            if (count && (!jNames.is_array() || jNames.size() != count))
                throw WorldFileError(std::format("\"{}\" does not name one asset per record", name));
            return jNames;
        }

        void CellTrees(const nlohmann::json& jTrees, const std::uint32_t cells)
        {
            auto& w = m_world;
            Records(w.cellTrees, jTrees, cells, GFXWORLD_CELL_TREE_POINTERS, "cell trees");
            const auto trees = m_file.Get(WorldMember(jTrees, "trees"), "the trees", GFXWORLD_AABB_TREE_SIZE);
            const auto indices = m_file.Get(WorldMember(jTrees, "modelIndices"), "the model indices", 2u);
            const auto sources = m_file.Get(WorldMember(jTrees, "modelIndexSources"), "the model index sources", 4u);
            // The model indices are one block, as the fastfile stores them: a tree that refers to indices of another tree
            // points into it.
            auto* indexData = m_memory.Alloc<std::uint8_t>(indices.second ? indices.second : 1u);
            std::memcpy(indexData, indices.first, indices.second);
            size_t tree = 0u, ownOffset = 0u;
            for (size_t i = 0u; i < cells; i++)
            {
                const std::uint64_t count = w.cellTreeCounts.data && w.cellTreeCounts.bytes >= (i + 1u) * 4u ? GfxWorldU32(w.cellTreeCounts.data, i * 4u) : 0u;
                if (!count)
                    continue;
                if (count > trees.second / GFXWORLD_AABB_TREE_SIZE - tree)
                    throw WorldFileError("the trees end before the cell tree counts");
                auto& cell = w.cellTrees.data[i];
                FromBytes(cell.trees, trees.first + tree * GFXWORLD_AABB_TREE_SIZE, static_cast<size_t>(count), GFXWORLD_AABB_TREE_POINTERS);
                for (size_t k = 0u; k < count; k++, tree++)
                {
                    auto& aabb = cell.trees.data[k];
                    const auto bytes = static_cast<size_t>(aabb.record.smodelIndexCount) * 2u;
                    if (tree >= sources.second / 4u)
                        throw WorldFileError("the model index sources end before the trees");
                    const auto source = WorldIndexAt(sources.first, tree);
                    if (source == -1)
                        continue;
                    size_t offset;
                    if (source == -2)
                    {
                        offset = ownOffset;
                        ownOffset += bytes;
                    }
                    else if (source >= 0)
                        offset = static_cast<size_t>(source);
                    else
                        throw WorldFileError("a model index source is not -1, -2 or an offset");
                    if (offset > indices.second || bytes > indices.second - offset || offset % 2u || (source >= 0 && offset >= ownOffset))
                        throw WorldFileError("a tree's model indices are outside the model indices");
                    aabb.modelIndices.data = indexData + offset;
                    aabb.modelIndices.bytes = bytes;
                }
            }
            if (tree != trees.second / GFXWORLD_AABB_TREE_SIZE || tree != sources.second / 4u || ownOffset != indices.second)
                throw WorldFileError("the trees, model indices or their sources have more entries than the cell tree counts give");
        }

        void Cells(const nlohmann::json& jCells, const std::uint32_t cells)
        {
            auto& w = m_world;
            Records(w.cells, jCells, cells, GFXWORLD_CELL_POINTERS, "cells");
            const auto portals = m_file.Get(WorldMember(jCells, "portals"), "the portals", GFXWORLD_PORTAL_SIZE);
            ChildReader vertices(m_memory, m_file.Get(WorldMember(jCells, "portalVertices"), "the portal vertices"), "the portal vertices");
            ChildReader probes(m_memory, m_file.Get(WorldMember(jCells, "probeIndices"), "the probe indices"), "the probe indices");
            size_t portal = 0u;
            for (size_t i = 0u; i < cells; i++)
            {
                auto& cell = w.cells.data[i];
                const std::uint32_t count = cell.record.portalCount;
                if (count)
                {
                    if (count > portals.second / GFXWORLD_PORTAL_SIZE - portal)
                        throw WorldFileError("the portals end before the cells' portal counts");
                    FromBytes(cell.portals, portals.first + portal * GFXWORLD_PORTAL_SIZE, count, GFXWORLD_PORTAL_POINTERS);
                    portal += count;
                    for (size_t k = 0u; k < count; k++)
                        vertices.Buffer(cell.portals.data[k].vertices, std::uint64_t(cell.portals.data[k].record.vertexCount) * 12u);
                }
                for (size_t k = 0u; k < 2u; k++)
                    probes.Buffer(cell.probeIndices[k], k ? cell.record.reflectionProbeReferenceCount : cell.record.reflectionProbeCount);
            }
            if (portal != portals.second / GFXWORLD_PORTAL_SIZE)
                throw WorldFileError("the portals have more records than the cells give");
            vertices.End();
            probes.End();
        }

        void LightRegions(const nlohmann::json& jRegions, const std::uint32_t lights)
        {
            auto& w = m_world;
            Records(w.lightRegions, jRegions, lights, GFXWORLD_LIGHT_REGION_POINTERS, "light regions");
            const auto hulls = m_file.Get(WorldMember(jRegions, "hulls"), "the light hulls", GFXWORLD_LIGHT_HULL_SIZE);
            ChildReader axes(m_memory, m_file.Get(WorldMember(jRegions, "axes"), "the light hull axes"), "the light hull axes");
            size_t hull = 0u;
            for (size_t i = 0u; i < lights; i++)
            {
                auto& region = w.lightRegions.data[i];
                const std::uint32_t count = region.record.hullCount;
                if (!count)
                    continue;
                if (count > hulls.second / GFXWORLD_LIGHT_HULL_SIZE - hull)
                    throw WorldFileError("the light hulls end before the regions' hull counts");
                FromBytes(region.hulls, hulls.first + hull * GFXWORLD_LIGHT_HULL_SIZE, count, GFXWORLD_LIGHT_HULL_POINTERS);
                hull += count;
                for (size_t k = 0u; k < count; k++)
                    axes.Buffer(region.hulls.data[k].axes, std::uint64_t(region.hulls.data[k].record.axisCount) * 20u);
            }
            if (hull != hulls.second / GFXWORLD_LIGHT_HULL_SIZE)
                throw WorldFileError("the light hulls have more records than the regions give");
            axes.End();
        }

        MemoryManager& m_memory;
        WorldFile& m_file;
        GfxWorld& m_world;
        GenericAssetRegistration& m_registration;
        AssetCreationContext& m_context;
        const nlohmann::json& m_json;
    };

    class GfxWorldLoader final : public AssetCreator<AssetGfxWorld>
    {
    public:
        GfxWorldLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    GFXWORLD_FOLDER,
                                    "gfxworld",
                                    "GfxWorld",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        auto* world = m_memory.Alloc<GfxWorld>();
                                        world->name = m_memory.Dup(assetName.c_str());
                                        AssetRegistration<AssetGfxWorld> registration(assetName, world);
                                        GfxWorldBuilder(m_memory, file, *world, registration, context).Build();
                                        return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
                                    });
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace gfx_world
{
    std::unique_ptr<AssetCreator<AssetGfxWorld>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<GfxWorldLoader>(memory, searchPath);
    }
} // namespace gfx_world
