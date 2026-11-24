#include "pathdata_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <limits>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::size_t PATHDATA_ROOT_WIRE_SIZE = 44u;
    constexpr std::size_t PATHNODE_WIRE_SIZE = 136u;
    constexpr std::size_t PATHLINK_WIRE_SIZE = 12u;
    constexpr std::size_t PATHBASENODE_WIRE_SIZE = 16u;
    constexpr std::size_t PATHNODE_TREE_WIRE_SIZE = 16u;
    // Path trees are serialized recursively.  A deliberately finite limit keeps
    // hostile following-pointers from turning into an unbounded walk while still
    // leaving considerably more room than a shipping map requires.
    constexpr std::size_t PATHDATA_MAX_TREE_RECORDS = 1u << 20u;
    // Keep recursive traversal well below the range where a malformed tree can
    // exhaust the loader's call stack. Shipping trees are substantially shallower.
    constexpr std::size_t PATHDATA_MAX_TREE_DEPTH = 256u;

    std::uint32_t U32(const std::uint8_t* value)
    {
        return (std::uint32_t(value[0]) << 24u) | (std::uint32_t(value[1]) << 16u) | (std::uint32_t(value[2]) << 8u) | value[3];
    }

    std::uint16_t U16(const std::uint8_t* value)
    {
        return static_cast<std::uint16_t>((std::uint16_t(value[0]) << 8u) | value[1]);
    }

    std::int32_t S32(const std::uint8_t* value)
    {
        return static_cast<std::int32_t>(U32(value));
    }

    std::int16_t S16(const std::uint8_t* value)
    {
        return static_cast<std::int16_t>(U16(value));
    }

    float F32(const std::uint8_t* value)
    {
        const auto bits = U32(value);
        float result;
        std::memcpy(&result, &bits, sizeof(result));
        return result;
    }

    template<typename T> T* Pointer(const std::uint32_t value)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(value));
    }

    [[noreturn]] void Reject(const char* message, const std::int64_t value = -1)
    {
        const auto reportedValue =
            value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max() ? -1 : static_cast<std::int32_t>(value);
        throw InvalidAssetLengthException(ASSET_TYPE_PATHDATA, message, reportedValue);
    }

    std::size_t Count(const std::uint32_t count, const std::size_t stride, const std::size_t destinationStride = 0u)
    {
        if (count > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
            Reject("PathData count is too large", count);
        const auto value = static_cast<std::size_t>(count);
        if (stride != 0u && value > std::numeric_limits<std::size_t>::max() / stride)
            Reject("PathData array byte count overflow", count);
        if (destinationStride != 0u && value > std::numeric_limits<std::size_t>::max() / destinationStride)
            Reject("PathData destination byte count overflow", count);
        return value;
    }

    std::size_t SignedCount(const std::int32_t count, const std::size_t stride, const std::size_t destinationStride = 0u)
    {
        if (count < 0)
            Reject("PathData signed count is negative", count);
        return Count(static_cast<std::uint32_t>(count), stride, destinationStride);
    }

    bool InlineSelector(const std::uint32_t selector)
    {
        return selector == 0xFFFFFFFFu;
    }

    void RejectNestedInsert(const std::uint32_t selector)
    {
        if (selector == 0xFFFFFFFEu)
            Reject("PathData nested INSERT pointer");
    }

    void AddLookup(ZoneInputStream& stream, void* destination, const void* source)
    {
        stream.AddPointerLookup(destination, source);
    }
} // namespace

Loader_PathData::Loader_PathData(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_PATHDATA, zone, stream, context)
{
}

XAssetInfo<IW5::PathData>* Loader_PathData::Load(IW5::PathData** asset)
{
    assert(asset);
    XAssetInfo<IW5::PathData>* result = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* loaded = LoadInline();
            auto* copy = m_memory.Alloc<IW5::PathData>();
            std::memcpy(copy, loaded, sizeof(*copy));

            // Each node names its target name, link name, noteworthy, target and anim script by script string.
            std::vector<scr_string_t> scriptStrings;
            const auto use = [&scriptStrings](const scr_string_t value)
            {
                if (std::ranges::find(scriptStrings, value) == scriptStrings.end())
                    scriptStrings.push_back(value);
            };
            for (size_t index = 0u; copy->nodes && index < copy->nodeCount; ++index)
            {
                const auto& node = copy->nodes[index].constant;
                for (const auto value : {node.targetname, node.script_linkName, node.script_noteworthy, node.target, node.animscript})
                    use(value);
            }

            result = static_cast<XAssetInfo<IW5::PathData>*>(LinkAsset(copy->name, copy, {}, std::move(scriptStrings), {}));
            *asset = result->Asset();
            if (inserted)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            result = FindAssetInfoByPointer(m_zone, ASSET_TYPE_PATHDATA, *asset);
        }
    }

    m_stream.PopBlock();
    return result;
}

IW5::PathData* Loader_PathData::LoadInline()
{
    m_tree_aliases.clear();
    m_stream.Alloc(4u);
    const auto root = m_stream.LoadWithFill(PATHDATA_ROOT_WIRE_SIZE);
    const auto* wire = static_cast<const std::uint8_t*>(root.BlockBuffer(0u));
    auto* data = m_stream.AllocOutOfBlock<IW5::PathData>(4u);
    *data = {};

    data->name = Pointer<const char>(U32(wire));
    data->nodeCount = U32(wire + 4u);
    data->nodes = Pointer<IW5::pathnode_t>(U32(wire + 8u));
    data->basenodes = Pointer<IW5::pathbasenode_t>(U32(wire + 12u));
    data->chainNodeCount = U32(wire + 16u);
    data->chainNodeForNode = Pointer<std::uint16_t>(U32(wire + 20u));
    data->nodeForChainNode = Pointer<std::uint16_t>(U32(wire + 24u));
    data->visBytes = S32(wire + 28u);
    data->pathVis = Pointer<std::uint8_t>(U32(wire + 32u));
    data->nodeTreeCount = S32(wire + 36u);
    data->nodeTree = Pointer<IW5::pathnode_tree_t>(U32(wire + 40u));

    const auto nodeCount = Count(data->nodeCount, PATHNODE_WIRE_SIZE, sizeof(IW5::pathnode_t));
    // The generated IW5 loader serializes both chain arrays with nodeCount.
    // chainNodeCount is metadata in the root object and does not size either
    // serialized array.
    const auto chainCount = Count(data->nodeCount, sizeof(std::uint16_t));
    const auto visCount = SignedCount(data->visBytes, sizeof(std::uint8_t));
    const auto treeCount = SignedCount(data->nodeTreeCount, PATHNODE_TREE_WIRE_SIZE, sizeof(IW5::pathnode_tree_t));
    if (!data->name)
        Reject("PathData name pointer");

    AddLookup(m_stream, &data->name, root.BlockBuffer(0u));
    AddLookup(m_stream, &data->nodes, root.BlockBuffer(8u));
    AddLookup(m_stream, &data->basenodes, root.BlockBuffer(12u));
    AddLookup(m_stream, &data->chainNodeForNode, root.BlockBuffer(20u));
    AddLookup(m_stream, &data->nodeForChainNode, root.BlockBuffer(24u));
    AddLookup(m_stream, &data->pathVis, root.BlockBuffer(32u));
    AddLookup(m_stream, &data->nodeTree, root.BlockBuffer(40u));

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &data->name;
    LoadXString(false);

    RejectNestedInsert(U32(wire + 8u));
    if (data->nodes && InlineSelector(U32(wire + 8u)))
    {
        m_stream.Alloc(4u);
        const auto nodes = m_stream.LoadWithFill(nodeCount * PATHNODE_WIRE_SIZE);
        data->nodes = m_memory.Alloc<IW5::pathnode_t>(nodeCount ? nodeCount : 1u);
        // An empty array holds no data at its address, which the next array of the zone (for example a clipmap's) starts
        // at: a lookup there would take that array's aliases.
        if (nodeCount)
            AddLookup(m_stream, data->nodes, static_cast<const std::uint8_t*>(nodes.BlockBuffer(0u)));
        const auto* nodeWire = static_cast<const std::uint8_t*>(nodes.BlockBuffer(0u));
        for (std::size_t index = 0u; index < nodeCount; ++index)
        {
            AddLookup(m_stream, &data->nodes[index], nodeWire + index * PATHNODE_WIRE_SIZE);
            LoadNode(data->nodes[index], nodeWire + index * PATHNODE_WIRE_SIZE);
        }
    }
    else if (data->nodes)
    {
        data->nodes = static_cast<IW5::pathnode_t*>(m_stream.ConvertOffsetToPointerLookup(data->nodes).Expect());
    }

    m_stream.PushBlock(XFILE_BLOCK_RUNTIME);
    if (data->basenodes)
    {
        RejectNestedInsert(U32(wire + 12u));
        if (InlineSelector(U32(wire + 12u)))
        {
            Count(data->nodeCount, PATHBASENODE_WIRE_SIZE, sizeof(IW5::pathbasenode_t));
            data->basenodes = m_stream.Alloc<IW5::pathbasenode_t>(16u);
            m_stream.LoadPartial(data->basenodes, nodeCount * PATHBASENODE_WIRE_SIZE);
            auto* bytes = reinterpret_cast<std::uint8_t*>(data->basenodes);
            for (std::size_t index = 0u; index < nodeCount; ++index)
            {
                auto* record = bytes + index * PATHBASENODE_WIRE_SIZE;
                const auto origin = std::array<float, 3>{F32(record), F32(record + 4u), F32(record + 8u)};
                const auto type = U32(record + 12u);
                std::memcpy(record, origin.data(), sizeof(origin));
                std::memcpy(record + 12u, &type, sizeof(type));
            }
            AddLookup(m_stream, data->basenodes, data->basenodes);
        }
        else
        {
            data->basenodes = static_cast<IW5::pathbasenode_t*>(m_stream.ConvertOffsetToPointerLookup(data->basenodes).Expect());
        }
    }
    m_stream.PopBlock();

    LoadU16Array(data->chainNodeForNode, U32(wire + 20u), chainCount);
    LoadU16Array(data->nodeForChainNode, U32(wire + 24u), chainCount);
    LoadPathVis(*data, U32(wire + 32u));

    RejectNestedInsert(U32(wire + 40u));
    if (data->nodeTree && InlineSelector(U32(wire + 40u)))
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(treeCount * PATHNODE_TREE_WIRE_SIZE);
        data->nodeTree = m_memory.Alloc<IW5::pathnode_tree_t>(treeCount ? treeCount : 1u);
        const auto* treeWire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        if (treeCount)
            AddLookup(m_stream, data->nodeTree, treeWire);
        for (std::size_t index = 0u; index < treeCount; ++index)
        {
            AddLookup(m_stream, &data->nodeTree[index], treeWire + index * PATHNODE_TREE_WIRE_SIZE);
            m_tree_aliases.emplace(treeWire + index * PATHNODE_TREE_WIRE_SIZE, &data->nodeTree[index]);
        }
        LoadTreeArray(data->nodeTree, treeWire, treeCount);
    }
    else if (data->nodeTree)
    {
        data->nodeTree = static_cast<IW5::pathnode_tree_t*>(m_stream.ConvertOffsetToPointerLookup(data->nodeTree).Expect());
    }

    m_stream.PopBlock();
    return data;
}

void Loader_PathData::LoadNode(IW5::pathnode_t& node, const std::uint8_t* wire)
{
    node = {};
    node.constant.type = static_cast<IW5::nodeType>(U32(wire));
    node.constant.spawnflags = U16(wire + 4u);
    node.constant.targetname = U16(wire + 6u);
    node.constant.script_linkName = U16(wire + 8u);
    node.constant.script_noteworthy = U16(wire + 10u);
    node.constant.target = U16(wire + 12u);
    node.constant.animscript = U16(wire + 14u);
    node.constant.animscriptfunc = S32(wire + 16u);
    for (std::size_t index = 0u; index < 3u; ++index)
        node.constant.vOrigin[index] = F32(wire + 20u + index * 4u);
    node.constant.fAngle = F32(wire + 32u);
    node.constant.forward[0] = F32(wire + 36u);
    node.constant.forward[1] = F32(wire + 40u);
    node.constant.minUseDistSq = F32(wire + 44u);
    node.constant.error = static_cast<IW5::PathNodeErrorCode>(S32(wire + 48u));
    node.constant.wOverlapNode[0] = S16(wire + 52u);
    node.constant.wOverlapNode[1] = S16(wire + 54u);
    node.constant.totalLinkCount = U16(wire + 56u);
    node.constant.Links = Pointer<IW5::pathlink_s>(U32(wire + 60u));
    AddLookup(m_stream, &node.constant.Links, wire + 60u);

    RejectNestedInsert(U32(wire + 60u));
    if (node.constant.Links && InlineSelector(U32(wire + 60u)))
    {
        const auto count = Count(node.constant.totalLinkCount, PATHLINK_WIRE_SIZE, sizeof(IW5::pathlink_s));
        node.constant.Links = m_stream.Alloc<IW5::pathlink_s>(4u);
        m_stream.LoadPartial(node.constant.Links, count * PATHLINK_WIRE_SIZE);
        AddLookup(m_stream, &node.constant.Links, node.constant.Links);
        // pathlink_s is a twelve-byte wire/host record, but its scalar fields
        // still need endian conversion on x64 where the generated loader cannot
        // safely load the 32-bit wire object directly.
        for (std::size_t index = 0u; index < count; ++index)
        {
            auto* link = reinterpret_cast<std::uint8_t*>(node.constant.Links) + index * sizeof(IW5::pathlink_s);
            const auto dist = F32(link);
            const auto nodeNum = U16(link + 4u);
            const auto disconnectCount = link[6];
            const auto negotiationLink = link[7];
            const auto flags = link[8];
            std::uint8_t badPlaceCount[3] = {link[9], link[10], link[11]};
            std::memcpy(link, &dist, sizeof(dist));
            std::memcpy(link + 4u, &nodeNum, sizeof(nodeNum));
            link[6] = disconnectCount;
            link[7] = negotiationLink;
            link[8] = flags;
            std::memcpy(link + 9u, badPlaceCount, sizeof(badPlaceCount));
        }
    }
    else if (node.constant.Links)
    {
        node.constant.Links = static_cast<IW5::pathlink_s*>(m_stream.ConvertOffsetToPointerLookup(node.constant.Links).Expect());
    }
}

void Loader_PathData::LoadTreeArray(IW5::pathnode_tree_t* trees, const std::uint8_t* wire, const std::size_t count)
{
    // nodeTreeCount counts the root array. Inline child records are traversed
    // after that array and are not included in the count, so the source block
    // bounds remain the truncation guard for those records.
    auto remaining = PATHDATA_MAX_TREE_RECORDS;
    for (std::size_t index = 0u; index < count; ++index)
        LoadTree(trees[index], wire + index * PATHNODE_TREE_WIRE_SIZE, remaining, 0u);
}

void Loader_PathData::LoadTree(IW5::pathnode_tree_t& tree, const std::uint8_t* wire, std::size_t& remaining, const std::size_t depth)
{
    if (depth >= PATHDATA_MAX_TREE_DEPTH)
        Reject("PathData tree depth limit exceeded");
    if (remaining == 0u)
        Reject("PathData tree record budget exhausted");
    --remaining;

    // Snapshot the 16-byte wire record before decoding; `wire` stays the pointer-lookup source.
    std::array<std::uint8_t, PATHNODE_TREE_WIRE_SIZE> encoded{};
    std::memcpy(encoded.data(), wire, encoded.size());

    tree = {};
    tree.axis = S32(encoded.data());
    tree.dist = F32(encoded.data() + 4u);
    if (tree.axis >= 0)
    {
        for (std::size_t index = 0u; index < 2u; ++index)
        {
            const auto selector = U32(encoded.data() + 8u + index * 4u);
            if (!selector)
                continue;
            RejectNestedInsert(selector);
            if (selector == 0xFFFFFFFFu)
            {
                // The host record is larger than the 16-byte wire record (64-bit child pointers),
                // so it lives outside the block; decoding it in place would overwrite the next record.
                m_stream.Alloc(4u);
                const auto childWire = m_stream.LoadWithFill(PATHNODE_TREE_WIRE_SIZE);
                auto* child = m_memory.Alloc<IW5::pathnode_tree_t>();
                tree.u.child[index] = child;
                AddLookup(m_stream, child, childWire.BlockBuffer(0u));
                const auto* childBytes = static_cast<const std::uint8_t*>(childWire.BlockBuffer(0u));
                m_tree_aliases.emplace(childBytes, child);
                LoadTree(*child, childBytes, remaining, depth + 1u);
            }
            else
            {
                const auto* source = static_cast<const std::uint8_t*>(m_stream.ConvertOffsetToPointerNative(Pointer<void>(selector)));
                const auto found = m_tree_aliases.find(source);
                if (found == m_tree_aliases.end())
                    Reject("PathData tree child alias");
                tree.u.child[index] = found->second;
            }
            AddLookup(m_stream, &tree.u.child[index], wire + 8u + index * 4u);
        }
    }
    else
    {
        const auto nodeCount = SignedCount(S32(encoded.data() + 8u), sizeof(std::uint16_t), sizeof(std::uint16_t));
        tree.u.s.nodeCount = static_cast<std::int32_t>(nodeCount);
        const auto selector = U32(encoded.data() + 12u);
        if (selector)
        {
            RejectNestedInsert(selector);
            if (!InlineSelector(selector))
                Reject("PathData tree leaf nodes must follow their record");
            tree.u.s.nodes = m_stream.Alloc<std::uint16_t>(2u);
            m_stream.LoadPartial(tree.u.s.nodes, nodeCount * sizeof(std::uint16_t));
            for (std::size_t index = 0u; index < nodeCount; ++index)
            {
                auto* encoded = reinterpret_cast<std::uint8_t*>(tree.u.s.nodes) + index * sizeof(std::uint16_t);
                const auto value = U16(encoded);
                std::memcpy(encoded, &value, sizeof(value));
            }
            AddLookup(m_stream, &tree.u.s.nodes, tree.u.s.nodes);
        }
    }
}

void Loader_PathData::LoadU16Array(std::uint16_t*& destination, const std::uint32_t selector, const std::size_t count)
{
    if (!selector)
    {
        destination = nullptr;
        return;
    }
    RejectNestedInsert(selector);
    if (!InlineSelector(selector))
    {
        destination = static_cast<std::uint16_t*>(m_stream.ConvertOffsetToPointerLookup(Pointer<std::uint16_t>(selector)).Expect());
        return;
    }
    destination = m_stream.Alloc<std::uint16_t>(2u);
    m_stream.LoadPartial(destination, count * sizeof(std::uint16_t));
    for (std::size_t index = 0u; index < count; ++index)
    {
        const auto value = U16(reinterpret_cast<const std::uint8_t*>(destination) + index * sizeof(std::uint16_t));
        std::memcpy(destination + index, &value, sizeof(value));
    }
}

void Loader_PathData::LoadPathVis(IW5::PathData& data, const std::uint32_t selector)
{
    if (!selector)
    {
        data.pathVis = nullptr;
        return;
    }
    RejectNestedInsert(selector);
    if (!InlineSelector(selector))
    {
        data.pathVis = static_cast<std::uint8_t*>(m_stream.ConvertOffsetToPointerLookup(Pointer<std::uint8_t>(selector)).Expect());
        return;
    }
    data.pathVis = m_stream.Alloc<std::uint8_t>(1u);
    const auto count = SignedCount(data.visBytes, sizeof(std::uint8_t));
    m_stream.Load(data.pathVis, count);
}
