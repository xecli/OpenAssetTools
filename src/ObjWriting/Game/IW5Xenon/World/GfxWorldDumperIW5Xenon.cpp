#include "GfxWorldDumperIW5Xenon.h"

#include "Game/IW5Xenon/World/GfxWorldFileIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "WorldDumpIW5Xenon.h"

#include <map>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class GfxWorldDumper
    {
    public:
        GfxWorldDumper(const GfxWorld& world, const std::string& name)
            : m_world(world),
              m_name(name)
        {
        }

        nlohmann::ordered_json Dump()
        {
            const auto& w = m_world;
            auto j = WorldJsonHeader("gfxworld");
            j["baseName"] = WorldName(w.baseName);
            j["record"] = Record(StoredBytes(w.record), GFXWORLD_ROOT_SIZE, GFXWORLD_ROOT_POINTERS);

            // Geometry
            if (w.skies.data)
            {
                auto& jSkies = j["skies"];
                jSkies["records"] = Records(w.skies, GFXWORLD_SKY_POINTERS);
                std::vector<std::uint8_t> indices;
                for (size_t i = 0u; i < w.skies.count; i++)
                {
                    const auto& sky = w.skies.data[i];
                    jSkies["images"].push_back(WorldAsset<AssetImage>(sky.image));
                    Child(indices, sky.surfaceIndices, std::uint64_t(sky.record.skySurfCount) * 4u, "sky surface indices");
                }
                jSkies["surfaceIndices"] = m_blobs.Add(indices);
            }
            Buffer(j, "planes", w.planes);
            Buffer(j, "nodes", w.nodes);
            Buffer(j, "cellTreeCounts", w.cellTreeCounts);
            if (w.cellTrees.data)
                j["cellTrees"] = CellTrees();
            if (w.cells.data)
                j["cells"] = Cells();

            // Draw
            const auto& draw = w.draw;
            if (draw.reflectionImages.data)
            {
                auto& jImages = j["reflectionImages"];
                jImages["records"] = Records(draw.reflectionImages, GFXWORLD_REFLECTION_IMAGE_POINTERS);
                jImages["images"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < draw.reflectionImages.count; i++)
                    jImages["images"].push_back(WorldAsset<AssetImage>(draw.reflectionImages.data[i].image));
            }
            Buffer(j, "reflectionOrigins", draw.reflectionOrigins);
            Buffer(j, "probeReferenceOrigins", draw.probeReferenceOrigins);
            Buffer(j, "probeReferences", draw.probeReferences);
            if (draw.lightmaps.data)
            {
                auto& jMaps = j["lightmaps"];
                jMaps["records"] = Records(draw.lightmaps, GFXWORLD_LIGHTMAP_POINTERS);
                jMaps["images"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < draw.lightmaps.count; i++)
                    jMaps["images"].push_back(
                        {WorldAsset<AssetImage>(draw.lightmaps.data[i].images[0]), WorldAsset<AssetImage>(draw.lightmaps.data[i].images[1])});
            }
            j["additionalImages"] = {WorldAsset<AssetImage>(draw.additionalImages[0]), WorldAsset<AssetImage>(draw.additionalImages[1])};
            Buffer(j, "vertices", draw.vertices);
            Buffer(j, "vertexLayers", draw.vertexLayers);
            Buffer(j, "indices", draw.indices);

            // Lighting
            Buffer(j, "lightGridRowStarts", w.lightGrid.rowStarts);
            Buffer(j, "lightGridRawRows", w.lightGrid.rawRows);
            Buffer(j, "lightGridEntries", w.lightGrid.entries);
            Buffer(j, "lightGridColors", w.lightGrid.colors);
            Buffer(j, "brushModels", w.brushModels);
            if (w.materialMemory.data)
            {
                auto& jMemory = j["materialMemory"];
                jMemory["records"] = Records(w.materialMemory, GFXWORLD_MATERIAL_MEMORY_POINTERS);
                jMemory["materials"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < w.materialMemory.count; i++)
                    jMemory["materials"].push_back(WorldAsset<AssetMaterial>(w.materialMemory.data[i].material));
            }
            j["sunMaterials"] = {WorldAsset<AssetMaterial>(w.sunMaterials[0]), WorldAsset<AssetMaterial>(w.sunMaterials[1])};
            j["outdoorImage"] = WorldAsset<AssetImage>(w.outdoorImage);
            if (w.shadows.data)
            {
                auto& jShadows = j["shadows"];
                jShadows["records"] = Records(w.shadows, GFXWORLD_SHADOW_POINTERS);
                std::vector<std::uint8_t> indices;
                for (size_t i = 0u; i < w.shadows.count; i++)
                    for (size_t k = 0u; k < 2u; k++)
                    {
                        const auto& shadow = w.shadows.data[i].record;
                        Child(indices, w.shadows.data[i].indices[k], std::uint64_t(k ? shadow.smodelCount : shadow.surfaceCount) * 2u, "shadow indices");
                    }
                jShadows["indices"] = m_blobs.Add(indices);
            }
            if (w.lightRegions.data)
                j["lightRegions"] = LightRegions();

            // Visibility
            const auto& v = w.staticVisibility;
            Buffer(j, "sortedSurfaceIndices", v.sortedSurfaceIndices);
            Buffer(j, "modelInstances", v.modelInstances);
            if (v.surfaces.data)
            {
                auto& jSurfaces = j["surfaces"];
                jSurfaces["records"] = Records(v.surfaces, GFXWORLD_SURFACE_POINTERS);
                jSurfaces["materials"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < v.surfaces.count; i++)
                    jSurfaces["materials"].push_back(WorldAsset<AssetMaterial>(v.surfaces.data[i].material));
            }
            Buffer(j, "surfaceBounds", v.surfaceBounds);
            if (v.models.data)
            {
                auto& jModels = j["models"];
                jModels["records"] = Records(v.models, GFXWORLD_MODEL_POINTERS);
                jModels["models"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < v.models.count; i++)
                    jModels["models"].push_back(WorldAsset<AssetXModel>(v.models.data[i].model));
            }
            Buffer(j, "heroLights", w.heroLights);

            // A runtime buffer is written when it is present with a non-zero size, which then is the size the game
            // computes; one that is missing although its size is not zero is named.
            auto& world = const_cast<GfxWorld&>(w);
            const auto runtime = GetGfxWorldRuntimeBuffers(w.record);
            for (size_t i = 0u; i < runtime.size(); i++)
            {
                const auto& buffer = GfxWorldRuntimeBufferOf(world, i);
                const auto present = buffer.data && buffer.bytes;
                if (present && buffer.bytes != runtime[i].size)
                    con::warn("GfxWorld \"{}\": runtime buffer {} has {} bytes, not {}", m_name, runtime[i].name, buffer.bytes, runtime[i].size);
                if (!present && runtime[i].size)
                    j["absentRuntime"].push_back(runtime[i].name);
            }
            return j;
        }

        [[nodiscard]] const WorldBlobWriter& Blobs() const
        {
            return m_blobs;
        }

    private:
        template<size_t N> nlohmann::ordered_json Record(const std::uint8_t* source, const size_t size, const size_t (&pointers)[N])
        {
            std::vector<std::uint8_t> record(source, source + size);
            WorldZeroWords(record.data(), pointers);
            return m_blobs.Add(record);
        }

        template<typename T, size_t N> nlohmann::ordered_json Records(const GfxWorldArray<T>& array, const size_t (&pointers)[N])
        {
            constexpr auto stride = sizeof(T{}.record);
            std::vector<std::uint8_t> records(array.count * stride);
            for (size_t i = 0u; i < array.count; i++)
            {
                std::memcpy(&records[i * stride], &array.data[i].record, stride);
                WorldZeroWords(&records[i * stride], pointers);
            }
            return m_blobs.Add(records);
        }

        void Buffer(nlohmann::ordered_json& j, const char* name, const GfxWorldBuffer& buffer)
        {
            if (buffer.data)
                j[name] = m_blobs.Add(buffer.data, buffer.bytes);
        }

        // An array an element of a record array points to: appended to the blob of all of them. It is written when its
        // pointer is set and its size (from its record) is not zero.
        void Child(std::vector<std::uint8_t>& out, const GfxWorldBuffer& buffer, const std::uint64_t size, const char* what) const
        {
            const auto present = buffer.data && buffer.bytes;
            if (present != (size > 0u) || (present && buffer.bytes != size))
                con::warn("GfxWorld \"{}\": {} of {} bytes where the record gives {}", m_name, what, present ? buffer.bytes : 0u, size);
            if (present)
                out.insert(out.end(), buffer.data, buffer.data + buffer.bytes);
        }

        template<typename T> void ChildRecords(std::vector<std::uint8_t>& out, const GfxWorldArray<T>& array, const std::uint64_t count, const char* what) const
        {
            const auto present = array.data && array.count;
            if (present != (count > 0u) || (present && array.count != count))
                con::warn("GfxWorld \"{}\": {} {} where the record gives {}", m_name, present ? array.count : 0u, what, count);
        }

        nlohmann::ordered_json CellTrees()
        {
            const auto& w = m_world;
            nlohmann::ordered_json j;
            j["records"] = Records(w.cellTrees, GFXWORLD_CELL_TREE_POINTERS);
            // Model indices: each tree's own indices are appended to one blob; a tree whose indices are inside indices
            // written before refers to them by byte offset in that blob.
            std::vector<std::uint8_t> trees, indices;
            std::vector<std::int64_t> sources;

            struct Own
            {
                const std::uint8_t* data;
                size_t bytes;
                size_t offset;
            };

            std::map<const std::uint8_t*, Own> written;
            for (size_t i = 0u; i < w.cellTrees.count; i++)
            {
                const auto& cell = w.cellTrees.data[i];
                const std::uint64_t count = w.cellTreeCounts.data && w.cellTreeCounts.bytes >= (i + 1u) * 4u ? GfxWorldU32(w.cellTreeCounts.data, i * 4u) : 0u;
                ChildRecords(trees, cell.trees, count, "trees");
                if (!cell.trees.data || !cell.trees.count)
                    continue;
                for (size_t k = 0u; k < cell.trees.count; k++)
                {
                    const auto& tree = cell.trees.data[k];
                    const auto start = trees.size();
                    trees.insert(trees.end(), StoredBytes(tree.record), StoredBytes(tree.record) + GFXWORLD_AABB_TREE_SIZE);
                    WorldZeroWords(&trees[start], GFXWORLD_AABB_TREE_POINTERS);
                    const auto& buffer = tree.modelIndices;
                    const std::uint64_t size = std::uint64_t(tree.record.smodelIndexCount) * 2u;
                    if (!buffer.data || !buffer.bytes)
                    {
                        if (size)
                            con::warn("GfxWorld \"{}\": a tree without model indices where its record gives {} bytes", m_name, size);
                        sources.push_back(-1);
                        continue;
                    }
                    std::int64_t alias = -2;
                    if (auto found = written.upper_bound(buffer.data); found != written.begin())
                    {
                        const auto& own = (--found)->second;
                        if (buffer.data < own.data + own.bytes)
                            alias = static_cast<std::int64_t>(own.offset + static_cast<size_t>(buffer.data - own.data));
                    }
                    if (alias >= 0)
                    {
                        sources.push_back(alias);
                        continue;
                    }
                    written.emplace(buffer.data, Own{buffer.data, buffer.bytes, indices.size()});
                    sources.push_back(-2);
                    indices.insert(indices.end(), buffer.data, buffer.data + buffer.bytes);
                }
            }
            j["trees"] = m_blobs.Add(trees);
            j["modelIndices"] = m_blobs.Add(indices);
            j["modelIndexSources"] = m_blobs.Add(WorldIndexBytes(sources));
            return j;
        }

        nlohmann::ordered_json Cells()
        {
            const auto& w = m_world;
            nlohmann::ordered_json j;
            j["records"] = Records(w.cells, GFXWORLD_CELL_POINTERS);
            std::vector<std::uint8_t> portals, vertices, probes;
            for (size_t i = 0u; i < w.cells.count; i++)
            {
                const auto& cell = w.cells.data[i];
                ChildRecords(portals, cell.portals, cell.record.portalCount, "portals");
                for (size_t k = 0u; cell.portals.data && k < cell.portals.count; k++)
                {
                    const auto& portal = cell.portals.data[k];
                    const auto start = portals.size();
                    portals.insert(portals.end(), StoredBytes(portal.record), StoredBytes(portal.record) + GFXWORLD_PORTAL_SIZE);
                    WorldZeroWords(&portals[start], GFXWORLD_PORTAL_POINTERS);
                    Child(vertices, portal.vertices, std::uint64_t(portal.record.vertexCount) * 12u, "portal vertices");
                }
                for (size_t k = 0u; k < 2u; k++)
                    Child(probes, cell.probeIndices[k], k ? cell.record.reflectionProbeReferenceCount : cell.record.reflectionProbeCount, "probe indices");
            }
            j["portals"] = m_blobs.Add(portals);
            j["portalVertices"] = m_blobs.Add(vertices);
            j["probeIndices"] = m_blobs.Add(probes);
            return j;
        }

        nlohmann::ordered_json LightRegions()
        {
            const auto& w = m_world;
            nlohmann::ordered_json j;
            j["records"] = Records(w.lightRegions, GFXWORLD_LIGHT_REGION_POINTERS);
            std::vector<std::uint8_t> hulls, axes;
            for (size_t i = 0u; i < w.lightRegions.count; i++)
            {
                const auto& region = w.lightRegions.data[i];
                ChildRecords(hulls, region.hulls, region.record.hullCount, "light hulls");
                for (size_t k = 0u; region.hulls.data && k < region.hulls.count; k++)
                {
                    const auto& hull = region.hulls.data[k];
                    const auto start = hulls.size();
                    hulls.insert(hulls.end(), StoredBytes(hull.record), StoredBytes(hull.record) + GFXWORLD_LIGHT_HULL_SIZE);
                    WorldZeroWords(&hulls[start], GFXWORLD_LIGHT_HULL_POINTERS);
                    Child(axes, hull.axes, std::uint64_t(hull.record.axisCount) * 20u, "light hull axes");
                }
            }
            j["hulls"] = m_blobs.Add(hulls);
            j["axes"] = m_blobs.Add(axes);
            return j;
        }

        const GfxWorld& m_world;
        const std::string& m_name;
        WorldBlobWriter m_blobs;
    };
} // namespace

namespace gfx_world
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetGfxWorld::Type>& asset)
    {
        GfxWorldDumper dumper(*asset.Asset(), asset.m_name);
        const auto j = dumper.Dump();
        WriteWorldFiles(context, GFXWORLD_FOLDER, asset.m_name, j, dumper.Blobs());
    }
} // namespace gfx_world
