#include "LoaderPathDataIW5Xenon.h"

#include "WorldLoadIW5Xenon.h"

#include <vector>

using namespace IW5Xenon;

namespace
{
    void FloatArray(const nlohmann::json& object, const char* name, float* values, const size_t count)
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return;
        if (!j.is_array() || j.size() != count)
            throw WorldFileError(std::format("\"{}\" is not an array of {} numbers", name, count));
        for (size_t i = 0u; i < count; i++)
        {
            if (!WorldFloatFromJson(j[i], values[i]))
                throw WorldFileError(std::format("\"{}\" is not an array of {} numbers", name, count));
        }
    }

    template<typename T> void IntegerArray(const nlohmann::json& j, const char* name, T* values, const size_t count)
    {
        if (!j.is_array() || j.size() != count)
            throw WorldFileError(std::format("\"{}\" is not an array of {} integers", name, count));
        for (size_t i = 0u; i < count; i++)
        {
            const nlohmann::json element{
                {name, j[i]}
            };
            values[i] = WorldNumber<T>(element, name);
        }
    }

    class PathDataLoader final : public AssetCreator<AssetPathData>
    {
    public:
        PathDataLoader(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            : m_memory(memory),
              m_search_path(searchPath),
              m_zone(zone)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    PATHDATA_FOLDER,
                                    "pathdata",
                                    "PathData",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        AssetRegistration<AssetPathData> registration(assetName);
                                        auto* data = Create(file, assetName, registration);
                                        registration.SetAsset(data);
                                        return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
                                    });
        }

    private:
        IW5::ScriptString ScriptString(const nlohmann::json& object, const char* name, AssetRegistration<AssetPathData>& registration) const
        {
            const auto& j = WorldMember(object, name);
            if (!j.is_null() && !j.is_string())
                throw WorldFileError(std::format("\"{}\" is not a string", name));
            const auto value = j.is_null() ? m_zone.m_script_strings.AddOrGetScriptString(nullptr)
                                           : m_zone.m_script_strings.AddOrGetScriptString(j.get_ref<const std::string&>());
            registration.AddScriptString(value);
            return static_cast<IW5::ScriptString>(value);
        }

        IW5::PathData* Create(WorldFile& file, const std::string& assetName, AssetRegistration<AssetPathData>& registration) const
        {
            const auto& j = file.Json();
            auto* data = m_memory.Alloc<IW5::PathData>();
            data->name = m_memory.Dup(assetName.c_str());

            const auto& jNodes = WorldArray(j, "nodes");
            data->nodeCount = WorldNumber<std::uint32_t>(j, "nodeCount", jNodes.is_null() ? 0u : static_cast<std::uint32_t>(jNodes.size()));
            if (!jNodes.is_null())
            {
                if (jNodes.size() != data->nodeCount)
                    throw WorldFileError("\"nodes\" does not hold \"nodeCount\" nodes");
                data->nodes = m_memory.Alloc<IW5::pathnode_t>(data->nodeCount ? data->nodeCount : 1u);
                for (size_t i = 0u; i < data->nodeCount; i++)
                {
                    const auto& jNode = jNodes[i];
                    if (!jNode.is_object())
                        throw WorldFileError("a node is not an object");
                    auto& c = data->nodes[i].constant;
                    c.type = static_cast<IW5::nodeType>(WorldNumber<std::int32_t>(jNode, "type"));
                    c.spawnflags = WorldNumber<std::uint16_t>(jNode, "spawnflags");
                    c.targetname = ScriptString(jNode, "targetname", registration);
                    c.script_linkName = ScriptString(jNode, "script_linkName", registration);
                    c.script_noteworthy = ScriptString(jNode, "script_noteworthy", registration);
                    c.target = ScriptString(jNode, "target", registration);
                    c.animscript = ScriptString(jNode, "animscript", registration);
                    c.animscriptfunc = WorldNumber<std::int32_t>(jNode, "animscriptfunc");
                    FloatArray(jNode, "vOrigin", c.vOrigin, 3u);
                    c.fAngle = WorldFloat(jNode, "fAngle");
                    FloatArray(jNode, "forward", c.forward, 2u);
                    c.minUseDistSq = WorldFloat(jNode, "minUseDistSq");
                    c.error = static_cast<IW5::PathNodeErrorCode>(WorldNumber<std::int32_t>(jNode, "error"));
                    const auto& jOverlap = WorldMember(jNode, "wOverlapNode");
                    if (!jOverlap.is_null())
                        IntegerArray<std::int16_t>(jOverlap, "wOverlapNode", c.wOverlapNode, 2u);
                    const auto& jLinks = WorldArray(jNode, "Links");
                    c.totalLinkCount =
                        WorldNumber<std::uint16_t>(jNode, "totalLinkCount", jLinks.is_null() ? std::uint16_t{0u} : static_cast<std::uint16_t>(jLinks.size()));
                    if (jLinks.is_null())
                        continue;
                    if (jLinks.size() != c.totalLinkCount)
                        throw WorldFileError("\"Links\" does not hold \"totalLinkCount\" links");
                    c.Links = m_memory.Alloc<IW5::pathlink_s>(c.totalLinkCount ? c.totalLinkCount : 1u);
                    for (size_t k = 0u; k < c.totalLinkCount; k++)
                    {
                        const auto& jLink = jLinks[k];
                        auto& link = c.Links[k];
                        link.fDist = WorldFloat(jLink, "fDist");
                        link.nodeNum = WorldNumber<std::uint16_t>(jLink, "nodeNum");
                        link.disconnectCount = WorldNumber<std::uint8_t>(jLink, "disconnectCount");
                        link.negotiationLink = WorldNumber<std::uint8_t>(jLink, "negotiationLink");
                        link.flags = WorldNumber<std::uint8_t>(jLink, "flags");
                        const auto& jBad = WorldMember(jLink, "ubBadPlaceCount");
                        if (!jBad.is_null())
                            IntegerArray<std::uint8_t>(jBad, "ubBadPlaceCount", link.ubBadPlaceCount, 3u);
                    }
                }
            }

            const auto& jBase = WorldMember(j, "basenodes");
            if (!jBase.is_null() && !jBase.is_boolean())
                throw WorldFileError("\"basenodes\" is not true or false");
            if (jBase.is_boolean() && jBase.get<bool>())
                data->basenodes = m_memory.Alloc<IW5::pathbasenode_t>(data->nodeCount ? data->nodeCount : 1u);

            data->chainNodeCount = WorldNumber<std::uint32_t>(j, "chainNodeCount");
            for (const auto& [name, target] :
                 {std::make_pair("chainNodeForNode", &data->chainNodeForNode), std::make_pair("nodeForChainNode", &data->nodeForChainNode)})
            {
                const auto& jArray = WorldMember(j, name);
                if (jArray.is_null())
                    continue;
                *target = m_memory.Alloc<unsigned short>(data->nodeCount ? data->nodeCount : 1u);
                IntegerArray<std::uint16_t>(jArray, name, *target, data->nodeCount);
            }

            data->visBytes = WorldNumber<std::int32_t>(j, "visBytes");
            const auto& jVis = WorldMember(j, "pathVis");
            if (!jVis.is_null())
            {
                size_t size;
                data->pathVis = file.Copy(m_memory, jVis, size, "\"pathVis\"");
                if (size != static_cast<size_t>(std::max(data->visBytes, 0)))
                    throw WorldFileError("\"pathVis\" does not hold \"visBytes\" bytes");
                if (!data->pathVis)
                    data->pathVis = m_memory.Alloc<unsigned char>(1u);
            }

            data->nodeTreeCount = WorldNumber<std::int32_t>(j, "nodeTreeCount");
            const auto& jTrees = WorldArray(j, "nodeTree");
            if (!jTrees.is_null())
                CreateTrees(*data, jTrees);
            return data;
        }

        // The root array holds the first nodeTreeCount trees; every other tree is a record of its own, as the fastfile stores
        // children that are not elements of the root array.
        void CreateTrees(IW5::PathData& data, const nlohmann::json& jTrees) const
        {
            const auto rootCount = static_cast<size_t>(std::max(data.nodeTreeCount, 0));
            if (jTrees.size() < rootCount)
                throw WorldFileError("\"nodeTree\" holds fewer than \"nodeTreeCount\" trees");
            std::vector<IW5::pathnode_tree_t*> trees(jTrees.size());
            data.nodeTree = m_memory.Alloc<IW5::pathnode_tree_t>(rootCount ? rootCount : 1u);
            for (size_t i = 0u; i < trees.size(); i++)
                trees[i] = i < rootCount ? &data.nodeTree[i] : m_memory.Alloc<IW5::pathnode_tree_t>();
            for (size_t i = 0u; i < trees.size(); i++)
            {
                const auto& jTree = jTrees[i];
                if (!jTree.is_object())
                    throw WorldFileError("a tree is not an object");
                auto& tree = *trees[i];
                tree.axis = WorldNumber<std::int32_t>(jTree, "axis");
                tree.dist = WorldFloat(jTree, "dist");
                if (tree.axis >= 0)
                {
                    const auto& jChildren = WorldArray(jTree, "child");
                    if (jChildren.is_null())
                        continue;
                    if (jChildren.size() != 2u)
                        throw WorldFileError("\"child\" is not two trees");
                    for (size_t k = 0u; k < 2u; k++)
                    {
                        if (jChildren[k].is_null())
                            continue;
                        if (!jChildren[k].is_number_unsigned() || jChildren[k].get<std::uint64_t>() >= trees.size())
                            throw WorldFileError("a tree's \"child\" is not an index of \"nodeTree\"");
                        tree.u.child[k] = trees[jChildren[k].get<size_t>()];
                    }
                }
                else
                {
                    const auto& jNodes = WorldArray(jTree, "nodes");
                    tree.u.s.nodeCount = WorldNumber<std::int32_t>(jTree, "nodeCount", jNodes.is_null() ? 0 : static_cast<std::int32_t>(jNodes.size()));
                    if (jNodes.is_null())
                        continue;
                    const auto count = static_cast<size_t>(std::max(tree.u.s.nodeCount, 0));
                    auto* nodes = m_memory.Alloc<unsigned short>(count ? count : 1u);
                    IntegerArray<std::uint16_t>(jNodes, "nodes", nodes, count);
                    tree.u.s.nodes = nodes;
                }
            }
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        Zone& m_zone;
    };
} // namespace

namespace path_data
{
    std::unique_ptr<AssetCreator<AssetPathData>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<PathDataLoader>(memory, searchPath, zone);
    }
} // namespace path_data
