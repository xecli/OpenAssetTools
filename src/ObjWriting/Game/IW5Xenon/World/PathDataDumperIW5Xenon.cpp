#include "PathDataDumperIW5Xenon.h"

#include "WorldDumpIW5Xenon.h"

#include <unordered_map>
#include <vector>

using namespace IW5Xenon;

namespace
{
    nlohmann::ordered_json Floats(const float* values, const size_t count)
    {
        auto j = nlohmann::ordered_json::array();
        for (size_t i = 0u; i < count; i++)
            j.push_back(WorldFloatToJson(values[i]));
        return j;
    }

    // A script string of the asset's zone as text; null for the null string.
    nlohmann::ordered_json ScriptString(const Zone* zone, const IW5::ScriptString value)
    {
        if (!zone || value >= zone->m_script_strings.Count())
            return nullptr;
        const auto* text = zone->m_script_strings.CValue(value);
        return text ? nlohmann::ordered_json(text) : nlohmann::ordered_json();
    }

    template<typename T> nlohmann::ordered_json Numbers(const T* values, const size_t count)
    {
        auto j = nlohmann::ordered_json::array();
        for (size_t i = 0u; i < count; i++)
            j.push_back(values[i]);
        return j;
    }

    // The tree records: the root array, then each child that is not one of its elements, in the order the fastfile stores
    // them (depth first from each root).
    class TreePool
    {
    public:
        TreePool(const IW5::pathnode_tree_t* roots, const size_t count)
        {
            for (size_t i = 0u; i < count; i++)
                Add(&roots[i]);
            for (size_t i = 0u; i < count; i++)
                Visit(roots[i]);
        }

        [[nodiscard]] const std::vector<const IW5::pathnode_tree_t*>& Trees() const
        {
            return m_trees;
        }

        [[nodiscard]] size_t Index(const IW5::pathnode_tree_t* tree) const
        {
            return m_index.at(tree);
        }

    private:
        bool Add(const IW5::pathnode_tree_t* tree)
        {
            if (!m_index.emplace(tree, m_trees.size()).second)
                return false;
            m_trees.push_back(tree);
            return true;
        }

        void Visit(const IW5::pathnode_tree_t& tree)
        {
            if (tree.axis < 0)
                return;
            for (const auto* child : tree.u.child)
            {
                if (child && Add(child))
                    Visit(*child);
            }
        }

        std::vector<const IW5::pathnode_tree_t*> m_trees;
        std::unordered_map<const IW5::pathnode_tree_t*, size_t> m_index;
    };
} // namespace

namespace path_data
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetPathData::Type>& asset)
    {
        const auto& data = *asset.Asset();
        // Script strings are those of the asset's zone (the zone being dumped for an asset without one).
        const auto* zone = asset.m_zone ? asset.m_zone : &context.m_zone;
        WorldBlobWriter blobs;
        auto j = WorldJsonHeader("pathdata");

        j["nodeCount"] = data.nodeCount;
        if (data.nodes)
        {
            auto& jNodes = j["nodes"] = nlohmann::ordered_json::array();
            for (size_t i = 0u; i < data.nodeCount; i++)
            {
                const auto& c = data.nodes[i].constant;
                nlohmann::ordered_json jNode;
                jNode["type"] = static_cast<int>(c.type);
                jNode["spawnflags"] = c.spawnflags;
                jNode["targetname"] = ScriptString(zone, c.targetname);
                jNode["script_linkName"] = ScriptString(zone, c.script_linkName);
                jNode["script_noteworthy"] = ScriptString(zone, c.script_noteworthy);
                jNode["target"] = ScriptString(zone, c.target);
                jNode["animscript"] = ScriptString(zone, c.animscript);
                jNode["animscriptfunc"] = c.animscriptfunc;
                jNode["vOrigin"] = Floats(c.vOrigin, 3u);
                jNode["fAngle"] = WorldFloatToJson(c.fAngle);
                jNode["forward"] = Floats(c.forward, 2u);
                jNode["minUseDistSq"] = WorldFloatToJson(c.minUseDistSq);
                jNode["error"] = static_cast<int>(c.error);
                jNode["wOverlapNode"] = Numbers(c.wOverlapNode, 2u);
                jNode["totalLinkCount"] = c.totalLinkCount;
                if (c.Links)
                {
                    auto& jLinks = jNode["Links"] = nlohmann::ordered_json::array();
                    for (size_t k = 0u; k < c.totalLinkCount; k++)
                    {
                        const auto& link = c.Links[k];
                        nlohmann::ordered_json jLink;
                        jLink["fDist"] = WorldFloatToJson(link.fDist);
                        jLink["nodeNum"] = link.nodeNum;
                        jLink["disconnectCount"] = link.disconnectCount;
                        jLink["negotiationLink"] = link.negotiationLink;
                        jLink["flags"] = link.flags;
                        jLink["ubBadPlaceCount"] = Numbers(link.ubBadPlaceCount, 3u);
                        jLinks.push_back(std::move(jLink));
                    }
                }
                else
                    jNode["Links"] = nullptr;
                jNodes.push_back(std::move(jNode));
            }
        }
        else
            j["nodes"] = nullptr;

        // Base nodes are a runtime buffer: only whether the asset has one.
        j["basenodes"] = data.basenodes != nullptr;
        j["chainNodeCount"] = data.chainNodeCount;
        j["chainNodeForNode"] = data.chainNodeForNode ? Numbers(data.chainNodeForNode, data.nodeCount) : nlohmann::ordered_json();
        j["nodeForChainNode"] = data.nodeForChainNode ? Numbers(data.nodeForChainNode, data.nodeCount) : nlohmann::ordered_json();
        j["visBytes"] = data.visBytes;
        j["pathVis"] = data.pathVis ? blobs.Add(data.pathVis, static_cast<size_t>(std::max(data.visBytes, 0))) : nlohmann::ordered_json();

        j["nodeTreeCount"] = data.nodeTreeCount;
        if (data.nodeTree)
        {
            const TreePool pool(data.nodeTree, static_cast<size_t>(std::max(data.nodeTreeCount, 0)));
            auto& jTrees = j["nodeTree"] = nlohmann::ordered_json::array();
            for (const auto* tree : pool.Trees())
            {
                nlohmann::ordered_json jTree;
                jTree["axis"] = tree->axis;
                jTree["dist"] = WorldFloatToJson(tree->dist);
                if (tree->axis >= 0)
                {
                    auto children = nlohmann::ordered_json::array();
                    for (const auto* child : tree->u.child)
                        children.push_back(child ? nlohmann::ordered_json(pool.Index(child)) : nlohmann::ordered_json());
                    jTree["child"] = std::move(children);
                }
                else
                {
                    jTree["nodeCount"] = tree->u.s.nodeCount;
                    jTree["nodes"] =
                        tree->u.s.nodes ? Numbers(tree->u.s.nodes, static_cast<size_t>(std::max(tree->u.s.nodeCount, 0))) : nlohmann::ordered_json();
                }
                jTrees.push_back(std::move(jTree));
            }
        }
        else
            j["nodeTree"] = nullptr;

        WriteWorldFiles(context, PATHDATA_FOLDER, asset.m_name, j, blobs);
    }
} // namespace path_data
