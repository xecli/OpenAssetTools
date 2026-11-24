#include "XModelSurfsDumperIW5Xenon.h"

#include "Game/IW5Xenon/ConsoleFile/ConsoleFileWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModel/XModelFileIW5Xenon.h"

#include <array>
#include <format>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <optional>

using namespace IW5Xenon;
using namespace IW5Xenon::xmodel_file;

namespace
{
    // The three surface buffers that a fastfile may share between surfaces: blends, vertices and triangles.
    std::array<std::pair<const std::uint8_t*, std::size_t>, 3> SurfaceBuffers(const XSurface& surface)
    {
        const auto vertexBytes = static_cast<std::size_t>(surface.vertexCount) * surface.vertexStride;
        const auto triangleBytes = static_cast<std::size_t>(surface.triangleCount) * 6u;
        return {
            std::pair<const std::uint8_t*, std::size_t>{surface.blends,    BlendWordCount(surface.blendCounts) * 2u},
            std::pair<const std::uint8_t*, std::size_t>{surface.vertices,  vertexBytes                             },
            std::pair<const std::uint8_t*, std::size_t>{surface.triangles, triangleBytes                           },
        };
    }

    // The range that holds the pointer and the offset of the pointer in it.
    struct Found
    {
        const xmodel_surfs::DumperIW5Xenon::Range* range;
        std::size_t offset;
    };

    std::optional<Found> Find(const std::map<std::uintptr_t, xmodel_surfs::DumperIW5Xenon::Range>& ranges, const void* pointer)
    {
        const auto address = reinterpret_cast<std::uintptr_t>(pointer);
        auto found = ranges.upper_bound(address);
        if (found == ranges.begin())
            return std::nullopt;
        --found;
        if (address - found->first >= found->second.bytes)
            return std::nullopt;
        return Found{.range = &found->second, .offset = address - found->first};
    }

    bool Before(const xmodel_surfs::DumperIW5Xenon::Owner& owner, const std::size_t order, const std::size_t surface)
    {
        return owner.order < order || (owner.order == order && owner.surface < surface);
    }

    void WriteOwner(ConsoleFileWriter& out, const xmodel_surfs::DumperIW5Xenon::Owner& owner, const std::size_t order)
    {
        out.String(owner.order == order ? "" : owner.name);
        out.U16(static_cast<std::uint16_t>(owner.surface));
    }
} // namespace

namespace xmodel_surfs
{
    // Every buffer, rigid list and collision tree of the zone's surfaces, with the surface that stores it first: the
    // fastfile stores it there and points later surfaces into it.
    void DumperIW5Xenon::IndexZone(const Zone& zone)
    {
        if (m_indexed_zone == &zone)
            return;
        m_indexed_zone = &zone;
        m_order.clear();
        for (auto& buffers : m_buffers)
            buffers.clear();
        m_rigid_lists.clear();
        m_trees.clear();
        m_models.clear();

        // The first model of the zone that uses the surfaces as a LOD builds them when the zone links from files.
        for (const auto* generic : zone.m_pools)
        {
            if (generic->m_type != AssetXModel::EnumEntry || generic->IsReference())
                continue;
            const auto& model = *static_cast<const XAssetInfo<XModel>*>(generic)->Asset();
            for (const auto& lod : model.lodInfo)
            {
                if (lod.modelSurfs)
                    m_models.emplace(lod.modelSurfs, generic->m_name);
            }
        }

        auto order = 0uz;
        // In the order the zone holds its assets (the pool of one type is not ordered).
        for (const auto* generic : zone.m_pools)
        {
            if (generic->m_type != AssetXModelSurfs::EnumEntry)
                continue;
            const auto* info = static_cast<const XAssetInfo<XModelSurfs>*>(generic);
            const auto& surfs = *info->Asset();
            m_order.emplace(&surfs, order);
            if (!info->IsReference() && surfs.surfaces)
            {
                for (auto surface = 0uz; surface < surfs.count; surface++)
                {
                    const auto& xSurface = surfs.surfaces[surface];
                    const Owner owner{.order = order, .name = info->m_name.c_str(), .surface = surface, .list = 0u};
                    const auto buffers = SurfaceBuffers(xSurface);
                    for (auto kind = 0uz; kind < buffers.size(); kind++)
                    {
                        const auto [data, bytes] = buffers[kind];
                        if (data && bytes > 0u && !Find(m_buffers[kind], data))
                            m_buffers[kind].emplace(reinterpret_cast<std::uintptr_t>(data), Range{.bytes = bytes, .owner = owner});
                    }

                    if (!xSurface.rigidLists || xSurface.rigidCount == 0u || m_rigid_lists.contains(xSurface.rigidLists))
                        continue;
                    for (auto list = 0uz; list < xSurface.rigidCount; list++)
                    {
                        auto listOwner = owner;
                        listOwner.list = list;
                        m_rigid_lists.emplace(&xSurface.rigidLists[list], listOwner);
                        if (const auto* tree = xSurface.rigidLists[list].tree)
                            m_trees.emplace(tree, listOwner);
                    }
                }
            }
            order++;
        }
    }

    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetXModelSurfs::Type>& asset)
    {
        IndexZone(context.m_zone);
        const auto& surfs = *asset.Asset();
        const auto order = m_order.at(&surfs);

        // Without its console file the surfaces are built by the model that uses them (from its JSON and glTF files).
        if (const auto model = m_models.find(&surfs); model != m_models.end())
        {
            if (const auto jsonFile = context.OpenAssetFile(std::format("xmodelsurfs/{}.json", asset.m_name)))
            {
                nlohmann::json jRoot{
                    {"_type",    "xmodelsurfs"},
                    {"_version", 1            },
                    {"_game",    "iw5xenon"   },
                    {"model",    model->second},
                };
                *jsonFile << std::setw(4) << jRoot << "\n";
            }
        }

        const auto file = context.OpenAssetFile(GetXModelSurfsFileName(asset.m_name));
        if (!file)
            return;

        ConsoleFileWriter out(*file);
        out.Bytes(XMODEL_SURFS_MAGIC, sizeof(XMODEL_SURFS_MAGIC));
        out.U32(VERSION);
        out.Record(surfs.source, XMODEL_SURFS_RECORD_SIZE, XMODEL_SURFS_POINTERS);
        out.U8(surfs.surfaces ? 1u : 0u);
        if (!surfs.surfaces)
            return;

        for (auto surface = 0uz; surface < surfs.count; surface++)
            out.Record(surfs.surfaces[surface].source, XSURFACE_RECORD_SIZE, XSURFACE_POINTERS);

        const auto writeBuffer =
            [&out, order](const std::map<std::uintptr_t, Range>& ranges, const std::uint8_t* data, const std::size_t bytes, const std::size_t surface)
        {
            if (!data || bytes == 0u)
            {
                out.U8(static_cast<std::uint8_t>(Kind::NONE));
                return;
            }
            if (const auto found = Find(ranges, data); found && Before(found->range->owner, order, surface))
            {
                out.U8(static_cast<std::uint8_t>(Kind::ALIAS));
                WriteOwner(out, found->range->owner, order);
                out.U32(static_cast<std::uint32_t>(found->offset));
                return;
            }
            out.U8(static_cast<std::uint8_t>(Kind::DATA));
            out.U32(static_cast<std::uint32_t>(bytes));
            out.Bytes(data, bytes);
        };

        for (auto surface = 0uz; surface < surfs.count; surface++)
        {
            const auto& xSurface = surfs.surfaces[surface];
            const auto buffers = SurfaceBuffers(xSurface);
            writeBuffer(m_buffers[0], buffers[0].first, buffers[0].second, surface);
            writeBuffer(m_buffers[1], buffers[1].first, buffers[1].second, surface);

            if (!xSurface.rigidLists || xSurface.rigidCount == 0u)
                out.U8(static_cast<std::uint8_t>(Kind::NONE));
            else if (const auto& listOwner = m_rigid_lists.at(xSurface.rigidLists); Before(listOwner, order, surface))
            {
                out.U8(static_cast<std::uint8_t>(Kind::ALIAS));
                WriteOwner(out, listOwner, order);
                out.U32(static_cast<std::uint32_t>(listOwner.list));
            }
            else
            {
                out.U8(static_cast<std::uint8_t>(Kind::DATA));
                for (auto list = 0uz; list < xSurface.rigidCount; list++)
                {
                    const auto& rigidList = xSurface.rigidLists[list];
                    out.Record(rigidList.source, RIGID_LIST_RECORD_SIZE, RIGID_LIST_POINTERS);
                    const auto* tree = rigidList.tree;
                    if (!tree)
                    {
                        out.U8(static_cast<std::uint8_t>(Kind::NONE));
                        continue;
                    }
                    if (const auto& treeOwner = m_trees.at(tree); Before(treeOwner, order, surface))
                    {
                        out.U8(static_cast<std::uint8_t>(Kind::ALIAS));
                        WriteOwner(out, treeOwner, order);
                        out.U32(static_cast<std::uint32_t>(treeOwner.list));
                        continue;
                    }
                    out.U8(static_cast<std::uint8_t>(Kind::DATA));
                    out.Record(tree->source, COLLISION_TREE_RECORD_SIZE, COLLISION_TREE_POINTERS);
                    const auto writeData = [&out](const std::uint8_t* data, const std::size_t bytes)
                    {
                        const auto present = data && bytes > 0u;
                        out.U8(static_cast<std::uint8_t>(present ? Kind::DATA : Kind::NONE));
                        if (present)
                        {
                            out.U32(static_cast<std::uint32_t>(bytes));
                            out.Bytes(data, bytes);
                        }
                    };
                    writeData(tree->nodes, static_cast<std::size_t>(tree->nodeCount) * TREE_NODE_SIZE);
                    writeData(tree->leaves, static_cast<std::size_t>(tree->leafCount) * TREE_LEAF_SIZE);
                }
            }

            writeBuffer(m_buffers[2], buffers[2].first, buffers[2].second, surface);
        }
    }
} // namespace xmodel_surfs
