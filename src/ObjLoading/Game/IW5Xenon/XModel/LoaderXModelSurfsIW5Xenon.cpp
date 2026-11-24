#include "LoaderXModelSurfsIW5Xenon.h"

#include "Game/IW5Xenon/ConsoleFile/ConsoleFileReaderIW5Xenon.h"
#include "Game/IW5Xenon/XModel/XModelFileIW5Xenon.h"
#include "Utils/Logging/Log.h"

#pragma warning(push, 0)
#include <nlohmann/json.hpp>
#pragma warning(pop)

#include <algorithm>
#include <format>
#include <optional>
#include <string>

using namespace IW5Xenon;
using namespace IW5Xenon::xmodel_file;

namespace
{
    std::uint16_t Be16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>(p[0] << 8u | p[1]);
    }

    std::uint32_t Be32(const std::uint8_t* p)
    {
        return static_cast<std::uint32_t>(Be16(p)) << 16u | Be16(p + 2u);
    }

    enum class SurfaceBuffer
    {
        BLENDS,
        VERTICES,
        TRIANGLES
    };

    std::uint8_t* const& Field(const XSurface& surface, const SurfaceBuffer buffer)
    {
        switch (buffer)
        {
        case SurfaceBuffer::BLENDS:
            return surface.blends;
        case SurfaceBuffer::VERTICES:
            return surface.vertices;
        default:
            return surface.triangles;
        }
    }

    std::size_t Bytes(const XSurface& surface, const SurfaceBuffer buffer)
    {
        switch (buffer)
        {
        case SurfaceBuffer::BLENDS:
            return BlendWordCount(surface.blendCounts) * 2u;
        case SurfaceBuffer::VERTICES:
            return static_cast<std::size_t>(surface.vertexCount) * surface.vertexStride;
        default:
            return static_cast<std::size_t>(surface.triangleCount) * 6u;
        }
    }

    std::size_t Stride(const XSurface& surface, const SurfaceBuffer buffer)
    {
        switch (buffer)
        {
        case SurfaceBuffer::BLENDS:
            return 2u;
        case SurfaceBuffer::VERTICES:
            return surface.vertexStride;
        default:
            return 2u;
        }
    }

    // Reads an IW5 Xbox 360 XModelSurfs from its console surfaces file (see XModelFileIW5Xenon.h). The counts of a
    // surface come from its record as the fastfile loader takes them.
    class SurfsReader
    {
    public:
        SurfsReader(
            ConsoleFileReader& in, MemoryManager& memory, AssetCreationContext& context, AssetRegistration<AssetXModelSurfs>& registration, XModelSurfs& surfs)
            : m_in(in),
              m_memory(memory),
              m_context(context),
              m_registration(registration),
              m_surfs(surfs)
        {
        }

        void Read()
        {
            m_in.Magic(XMODEL_SURFS_MAGIC, VERSION);
            m_in.Bytes(m_surfs.source, XMODEL_SURFS_RECORD_SIZE);
            m_surfs.count = Be16(m_surfs.source + 8u);
            if (m_in.U8() != 0u)
            {
                m_surfs.surfaces = m_memory.Alloc<XSurface>(std::max<std::size_t>(m_surfs.count, 1u));
                for (auto i = 0uz; i < m_surfs.count; i++)
                    ReadSurfaceRecord(m_surfs.surfaces[i]);
                for (auto i = 0uz; i < m_surfs.count; i++)
                    ReadSurfaceChildren(m_surfs.surfaces[i]);
            }
            m_in.End();
        }

    private:
        void ReadSurfaceRecord(XSurface& surface)
        {
            m_in.Bytes(surface.source, XSURFACE_RECORD_SIZE);
            surface.flags = surface.source[1];
            surface.vertexCount = Be16(surface.source + 2u);
            surface.triangleCount = Be16(surface.source + 4u);
            for (auto i = 0u; i < 4u; i++)
            {
                surface.blendCounts[i] = static_cast<std::int16_t>(Be16(surface.source + 0x10u + i * 2u));
                if (surface.blendCounts[i] < 0)
                    throw ConsoleFileError("a surface has a negative blend count");
            }
            surface.vertexStride = (surface.flags & 0x20u) ? ((surface.flags & 0x18u) ? 20u : 24u) : 32u;
            surface.rigidCount = Be32(surface.source + 0x40u);
        }

        void ReadSurfaceChildren(XSurface& surface)
        {
            surface.blends = ReadBuffer(surface, SurfaceBuffer::BLENDS);
            surface.vertices = ReadBuffer(surface, SurfaceBuffer::VERTICES);
            surface.rigidLists = ReadRigidLists(surface);
            surface.triangles = ReadBuffer(surface, SurfaceBuffer::TRIANGLES);
        }

        // The surface of an alias: of this asset (no name) or of an earlier one.
        const XSurface& AliasOwner(std::size_t& index)
        {
            const auto name = m_in.String();
            index = m_in.U16();
            const XModelSurfs* owner = &m_surfs;
            if (name && !name->empty())
            {
                auto* info = m_context.LoadDependency<AssetXModelSurfs>(*name);
                if (!info || info->IsReference() || !info->Asset()->surfaces)
                    throw ConsoleFileError(std::format("the surfaces \"{}\" it points into are not loaded", *name));
                m_registration.AddDependency(info);
                owner = info->Asset();
            }
            if (index >= owner->count || !owner->surfaces)
                throw ConsoleFileError("an alias names a surface that does not exist");
            return owner->surfaces[index];
        }

        std::uint8_t* ReadBuffer(const XSurface& surface, const SurfaceBuffer buffer)
        {
            const auto bytes = Bytes(surface, buffer);
            const auto kind = static_cast<Kind>(m_in.U8());
            if (kind == Kind::NONE)
                return nullptr;
            if (kind == Kind::ALIAS)
            {
                std::size_t index;
                const auto& owner = AliasOwner(index);
                const auto offset = static_cast<std::size_t>(m_in.U32());
                const auto* ownerData = Field(owner, buffer);
                const auto ownerBytes = Bytes(owner, buffer);
                if (!ownerData || Stride(owner, buffer) != Stride(surface, buffer) || offset % Stride(surface, buffer) != 0u || offset > ownerBytes
                    || bytes > ownerBytes - offset)
                    throw ConsoleFileError("a surface buffer alias is outside the buffer it points into");
                return const_cast<std::uint8_t*>(ownerData) + offset;
            }
            if (kind != Kind::DATA || m_in.U32() != bytes)
                throw ConsoleFileError("a surface buffer does not have the size of its count");
            auto* data = static_cast<std::uint8_t*>(m_memory.AllocRaw(std::max<std::size_t>(bytes, 1u)));
            m_in.Bytes(data, bytes);
            return data;
        }

        std::uint8_t* ReadTreeData(const std::size_t bytes)
        {
            const auto kind = static_cast<Kind>(m_in.U8());
            if (kind == Kind::NONE)
                return nullptr;
            if (kind != Kind::DATA || m_in.U32() != bytes)
                throw ConsoleFileError("a collision tree buffer does not have the size of its count");
            auto* data = static_cast<std::uint8_t*>(m_memory.AllocRaw(std::max<std::size_t>(bytes, 1u)));
            m_in.Bytes(data, bytes);
            return data;
        }

        SurfaceRigidList* ReadRigidLists(const XSurface& surface)
        {
            const auto kind = static_cast<Kind>(m_in.U8());
            if (kind == Kind::NONE)
                return nullptr;
            if (kind == Kind::ALIAS)
            {
                std::size_t index;
                const auto& owner = AliasOwner(index);
                const auto list = static_cast<std::size_t>(m_in.U32());
                if (!owner.rigidLists || list > owner.rigidCount || surface.rigidCount > owner.rigidCount - list)
                    throw ConsoleFileError("a rigid list alias is outside the lists it points into");
                return owner.rigidLists + list;
            }
            if (kind != Kind::DATA)
                throw ConsoleFileError("unknown rigid list kind");

            auto* lists = m_memory.Alloc<SurfaceRigidList>(std::max<std::size_t>(surface.rigidCount, 1u));
            for (auto i = 0uz; i < surface.rigidCount; i++)
            {
                m_in.Bytes(lists[i].source, RIGID_LIST_RECORD_SIZE);
                lists[i].tree = ReadTree();
            }
            return lists;
        }

        SurfaceCollisionTree* ReadTree()
        {
            const auto kind = static_cast<Kind>(m_in.U8());
            if (kind == Kind::NONE)
                return nullptr;
            if (kind == Kind::ALIAS)
            {
                std::size_t index;
                const auto& owner = AliasOwner(index);
                const auto list = static_cast<std::size_t>(m_in.U32());
                if (!owner.rigidLists || list >= owner.rigidCount || !owner.rigidLists[list].tree)
                    throw ConsoleFileError("a collision tree alias names a tree that does not exist");
                return owner.rigidLists[list].tree;
            }
            if (kind != Kind::DATA)
                throw ConsoleFileError("unknown collision tree kind");

            auto* tree = m_memory.Alloc<SurfaceCollisionTree>();
            m_in.Bytes(tree->source, COLLISION_TREE_RECORD_SIZE);
            tree->nodeCount = Be32(tree->source + 0x18u);
            tree->leafCount = Be32(tree->source + 0x20u);
            tree->nodes = ReadTreeData(static_cast<std::size_t>(tree->nodeCount) * TREE_NODE_SIZE);
            tree->leaves = ReadTreeData(static_cast<std::size_t>(tree->leafCount) * TREE_LEAF_SIZE);
            return tree;
        }

        ConsoleFileReader& m_in;
        MemoryManager& m_memory;
        AssetCreationContext& m_context;
        AssetRegistration<AssetXModelSurfs>& m_registration;
        XModelSurfs& m_surfs;
    };

    class XModelSurfsLoader final : public AssetCreator<AssetXModelSurfs>
    {
    public:
        XModelSurfsLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(GetXModelSurfsFileName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* surfs = m_memory.Alloc<XModelSurfs>();
            surfs->name = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetXModelSurfs> registration(assetName, surfs);
            try
            {
                ConsoleFileReader in(*file.m_stream);
                SurfsReader(in, m_memory, context, registration, *surfs).Read();
            }
            catch (const ConsoleFileError& e)
            {
                con::error("Failed to load xmodelsurfs \"{}\" from its console file: {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };

    class XModelSurfsJsonLoader final : public AssetCreator<AssetXModelSurfs>
    {
    public:
        XModelSurfsJsonLoader(ISearchPath& searchPath, Zone& zone)
            : m_search_path(searchPath),
              m_zone(zone)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(std::format("xmodelsurfs/{}.json", assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            std::string modelName;
            try
            {
                const auto jRoot = nlohmann::json::parse(*file.m_stream);
                if (jRoot.at("_type").get<std::string>() != "xmodelsurfs" || jRoot.at("_version").get<unsigned>() != 1u)
                {
                    con::error("Tried to load xmodelsurfs \"{}\" but did not find expected type xmodelsurfs of version 1", assetName);
                    return AssetCreationResult::Failure();
                }
                jRoot.at("model").get_to(modelName);
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("Failed to parse json of xmodelsurfs \"{}\": {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            const auto* model = context.LoadDependency<AssetXModel>(modelName);
            auto* surfs = m_zone.m_pools.GetAsset<AssetXModelSurfs>(assetName);
            if (!model || model->IsReference() || !surfs || !surfs->Asset()->surfaces)
            {
                con::error("Model \"{}\" does not build the surfaces \"{}\"", modelName, assetName);
                return AssetCreationResult::Failure();
            }
            return AssetCreationResult::Success(surfs);
        }

    private:
        ISearchPath& m_search_path;
        Zone& m_zone;
    };
} // namespace

namespace xmodel_surfs
{
    std::unique_ptr<AssetCreator<AssetXModelSurfs>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<XModelSurfsLoader>(memory, searchPath);
    }

    std::unique_ptr<AssetCreator<AssetXModelSurfs>> CreateJsonLoaderIW5Xenon(ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<XModelSurfsJsonLoader>(searchPath, zone);
    }
} // namespace xmodel_surfs
