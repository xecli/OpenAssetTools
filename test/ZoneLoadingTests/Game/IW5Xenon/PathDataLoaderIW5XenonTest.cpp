#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/pathdata/pathdata_load_db.h"
#include "Loading/Exception/LoadingException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::uint32_t FOLLOWING = 0xFFFFFFFFu;
    constexpr std::uint32_t INSERT = 0xFFFFFFFEu;

    class FixtureInput final : public ILoadingStream
    {
    public:
        explicit FixtureInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* destination, size_t count) override
        {
            if (position >= data.size())
                return 0u;
            count = std::min(count, data.size() - position);
            std::memcpy(destination, data.data() + position, count);
            position += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(position);
        }

        std::vector<std::uint8_t> data;
        size_t position = 0u;
    };

    struct Context
    {
        explicit Context(std::vector<std::uint8_t> bytes)
            : zone("pathdata", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("pathdata", i, type);
                block->Alloc(std::max<size_t>(16384u, input.data.size() * 2u + 4096u));
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, input, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        FixtureInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Word(std::vector<std::uint8_t>& bytes, const size_t at, const std::uint32_t value)
    {
        bytes[at] = static_cast<std::uint8_t>(value >> 24u);
        bytes[at + 1u] = static_cast<std::uint8_t>(value >> 16u);
        bytes[at + 2u] = static_cast<std::uint8_t>(value >> 8u);
        bytes[at + 3u] = static_cast<std::uint8_t>(value);
    }

    void Half(std::vector<std::uint8_t>& bytes, const size_t at, const std::uint16_t value)
    {
        bytes[at] = static_cast<std::uint8_t>(value >> 8u);
        bytes[at + 1u] = static_cast<std::uint8_t>(value);
    }

    void AppendWord(std::vector<std::uint8_t>& bytes, const std::uint32_t value)
    {
        bytes.push_back(static_cast<std::uint8_t>(value >> 24u));
        bytes.push_back(static_cast<std::uint8_t>(value >> 16u));
        bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        bytes.push_back(static_cast<std::uint8_t>(value));
    }

    void AppendHalf(std::vector<std::uint8_t>& bytes, const std::uint16_t value)
    {
        bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        bytes.push_back(static_cast<std::uint8_t>(value));
    }

    IW5::PathData* Following()
    {
        return reinterpret_cast<IW5::PathData*>(static_cast<std::uintptr_t>(FOLLOWING));
    }

    std::vector<std::uint8_t> CompleteFixture()
    {
        std::vector<std::uint8_t> bytes(44u, 0u);
        Word(bytes, 0u, FOLLOWING);
        Word(bytes, 4u, 1u);
        Word(bytes, 8u, FOLLOWING);
        Word(bytes, 12u, FOLLOWING);
        Word(bytes, 16u, 1u);
        Word(bytes, 20u, FOLLOWING);
        Word(bytes, 24u, FOLLOWING);
        Word(bytes, 28u, 2u);
        Word(bytes, 32u, FOLLOWING);
        Word(bytes, 36u, 1u);
        Word(bytes, 40u, FOLLOWING);
        bytes.insert(bytes.end(), {'p', 'd', 0});
        const auto node = bytes.size();
        bytes.resize(node + 136u, 0u);
        bytes.reserve(node + 256u);
        Word(bytes, node, 5u);
        Half(bytes, node + 4u, 0x1234u);
        Half(bytes, node + 56u, 1u);
        Word(bytes, node + 60u, FOLLOWING);
        AppendWord(bytes, 0x3F800000u);
        AppendHalf(bytes, 0xBEEFu);
        bytes.push_back(3u);
        bytes.push_back(4u);
        bytes.push_back(5u);
        bytes.push_back(6u);
        bytes.push_back(7u);
        bytes.push_back(8u);
        AppendHalf(bytes, 0x1122u);
        AppendHalf(bytes, 0x3344u);
        bytes.push_back(0xAAu);
        bytes.push_back(0xBBu);
        const auto tree = bytes.size();
        bytes.resize(tree + 16u, 0u);
        Word(bytes, tree, 0xFFFFFFFFu);
        Word(bytes, tree + 8u, 1u);
        Word(bytes, tree + 12u, FOLLOWING);
        AppendHalf(bytes, 0xCAFEu);
        return bytes;
    }

    std::vector<std::uint8_t> PackedTreeAliasFixture(const std::uint32_t childSelector = 0x30000005u)
    {
        std::vector<std::uint8_t> bytes(44u, 0u);
        Word(bytes, 0u, FOLLOWING);
        Word(bytes, 36u, 2u);
        Word(bytes, 40u, FOLLOWING);
        bytes.insert(bytes.end(), {'a', 0});
        // XFILE_BLOCK_VIRTUAL starts at offset zero. After the two-byte name,
        // tree allocation aligns to four, so 0x30000005 aliases root zero.
        const auto trees = bytes.size();
        bytes.resize(trees + 32u, 0u);
        Word(bytes, trees, 0xFFFFFFFFu);
        Word(bytes, trees + 16u, 0u);
        Word(bytes, trees + 24u, childSelector);
        return bytes;
    }

    std::vector<std::uint8_t> ChainCountMismatchFixture()
    {
        auto bytes = CompleteFixture();
        // The generated loader uses nodeCount for both serialized chain arrays;
        // this deliberately differs from the metadata field.
        Word(bytes, 16u, 2u);
        return bytes;
    }

    std::vector<std::uint8_t> DeepTreeFixture(const std::size_t childDepth)
    {
        std::vector<std::uint8_t> bytes(44u, 0u);
        Word(bytes, 0u, FOLLOWING);
        Word(bytes, 36u, 1u);
        Word(bytes, 40u, FOLLOWING);
        bytes.insert(bytes.end(), {'d', 0});

        // childDepth counts recursive child edges below the root.  Keeping
        // that distinction explicit makes the depth-limit boundary testable:
        // the root is depth zero, and its final leaf is at childDepth.
        for (std::size_t index = 0u; index <= childDepth; ++index)
        {
            const auto tree = bytes.size();
            bytes.resize(tree + 16u, 0u);
            if (index == childDepth)
            {
                Word(bytes, tree, 0xFFFFFFFFu);
                Word(bytes, tree + 8u, 0u);
            }
            else
            {
                Word(bytes, tree, 0u);
                Word(bytes, tree + 8u, FOLLOWING);
            }
        }
        return bytes;
    }
} // namespace

namespace
{
    // One root whose first child is an inline node with two inline leaf children. The leaves'
    // axis and dist must survive the parent's second child pointer being stored.
    std::vector<std::uint8_t> TwoChildTreeFixture()
    {
        std::vector<std::uint8_t> bytes(44u, 0u);
        Word(bytes, 0u, FOLLOWING);
        Word(bytes, 36u, 1u);
        Word(bytes, 40u, FOLLOWING);
        bytes.insert(bytes.end(), {'t', 0});
        const auto record = [&bytes](const std::uint32_t axis, const std::uint32_t dist, const std::uint32_t left, const std::uint32_t right)
        {
            const auto at = bytes.size();
            bytes.resize(at + 16u, 0u);
            Word(bytes, at, axis);
            Word(bytes, at + 4u, dist);
            Word(bytes, at + 8u, left);
            Word(bytes, at + 12u, right);
        };
        record(0u, 0x3F800000u, FOLLOWING, 0u);        // root: axis 0, dist 1
        record(1u, 0x40000000u, FOLLOWING, FOLLOWING); // node: axis 1, dist 2
        record(0xFFFFFFFFu, 0x40A00000u, 0u, 0u);      // leaf: dist 5
        record(0xFFFFFFFFu, 0x40C00000u, 0u, 0u);      // leaf: dist 6
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Xenon PathData keeps sibling tree records intact when a node has two inline children", "[iw5][xbox][parser]")
{
    const auto bytes = TwoChildTreeFixture();
    Context context(bytes);
    Loader_PathData loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    const auto* node = asset->nodeTree[0].u.child[0];
    REQUIRE(node != nullptr);
    REQUIRE(node->axis == 1);
    REQUIRE(node->dist == 2.0f);
    REQUIRE(node->u.child[0] != nullptr);
    REQUIRE(node->u.child[1] != nullptr);
    REQUIRE(node->u.child[0]->axis == -1);
    REQUIRE(node->u.child[0]->dist == 5.0f);
    REQUIRE(node->u.child[1]->axis == -1);
    REQUIRE(node->u.child[1]->dist == 6.0f);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon PathData consumes a complete compact record and zero-fills runtime fields", "[iw5][xbox][parser]")
{
    const auto bytes = CompleteFixture();
    Context context(bytes);
    Loader_PathData loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    try
    {
        REQUIRE(loader.Load(&asset) != nullptr);
    }
    catch (LoadingException& exception)
    {
        FAIL(exception.DetailedMessage());
    }
    REQUIRE(std::string(asset->name) == "pd");
    REQUIRE(asset->nodeCount == 1u);
    REQUIRE(asset->chainNodeCount == 1u);
    REQUIRE(asset->nodes[0].constant.type == static_cast<IW5::nodeType>(5));
    REQUIRE(asset->nodes[0].constant.Links[0].nodeNum == 0xBEEFu);
    REQUIRE(asset->basenodes[0].vOrigin[0] == 0.0f);
    REQUIRE(asset->basenodes[0].type == 0u);
    REQUIRE(asset->chainNodeForNode[0] == 0x1122u);
    REQUIRE(asset->nodeForChainNode[0] == 0x3344u);
    REQUIRE(asset->pathVis[1] == 0xBBu);
    REQUIRE(asset->nodeTree[0].u.s.nodes[0] == 0xCAFEu);
    REQUIRE(std::memcmp(&asset->nodes[0].dynamic, "\0\0\0\0", 4u) == 0);
    REQUIRE(asset->nodes[0].transient.pParent == nullptr);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon PathData rejects truncation, negative counts, and nested INSERT selectors", "[iw5][xbox][parser]")
{
    const auto bytes = CompleteFixture();
    for (size_t cut = 0u; cut < bytes.size(); ++cut)
    {
        Context context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
        Loader_PathData loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    for (const auto field : {28u, 36u})
    {
        auto malformed = bytes;
        Word(malformed, field, 0xFFFFFFFFu);
        Context context(malformed);
        Loader_PathData loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
    }
    for (const auto field : {8u, 12u, 20u, 24u, 32u, 40u})
    {
        auto malformed = bytes;
        Word(malformed, field, INSERT);
        Context context(malformed);
        Loader_PathData loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
    }
}

TEST_CASE("IW5 Xenon PathData resolves an intra-asset packed tree alias", "[iw5][xbox][parser]")
{
    const auto bytes = PackedTreeAliasFixture();
    Context context(bytes);
    Loader_PathData loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    try
    {
        REQUIRE(loader.Load(&asset) != nullptr);
    }
    catch (LoadingException& exception)
    {
        FAIL(exception.DetailedMessage());
    }
    REQUIRE(asset->nodeTree[1].u.child[0] == &asset->nodeTree[0]);
    REQUIRE(context.input.position == bytes.size());

    Context malformed(PackedTreeAliasFixture(INSERT));
    Loader_PathData malformedLoader(malformed.zone, *malformed.stream, malformed.load);
    asset = Following();
    REQUIRE_THROWS(malformedLoader.Load(&asset));
}

TEST_CASE("IW5 Xenon PathData sizes both chain arrays from nodeCount", "[iw5][xbox][parser]")
{
    const auto bytes = ChainCountMismatchFixture();
    Context context(bytes);
    Loader_PathData loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    try
    {
        REQUIRE(loader.Load(&asset) != nullptr);
    }
    catch (LoadingException& exception)
    {
        FAIL(exception.DetailedMessage());
    }
    REQUIRE(asset->chainNodeCount == 2u);
    REQUIRE(asset->chainNodeForNode[0] == 0x1122u);
    REQUIRE(asset->nodeForChainNode[0] == 0x3344u);
    REQUIRE(asset->pathVis[0] == 0xAAu);
    REQUIRE(asset->pathVis[1] == 0xBBu);
    REQUIRE(asset->nodeTree[0].u.s.nodes[0] == 0xCAFEu);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon PathData rejects excessively deep following tree records", "[iw5][xbox][parser]")
{
    constexpr std::size_t TOO_DEEP = 256u;
    const auto bytes = DeepTreeFixture(TOO_DEEP);
    Context context(bytes);
    Loader_PathData loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE_THROWS(loader.Load(&asset));
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon PathData accepts the recursive tree depth boundary", "[iw5][xbox][parser]")
{
    constexpr std::size_t MAX_VALID_CHILD_DEPTH = 255u;
    const auto bytes = DeepTreeFixture(MAX_VALID_CHILD_DEPTH);
    Context context(bytes);
    Loader_PathData loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    try
    {
        REQUIRE(loader.Load(&asset) != nullptr);
    }
    catch (LoadingException& exception)
    {
        FAIL(exception.DetailedMessage());
    }
    REQUIRE(asset->nodeTree[0].axis == 0);
    REQUIRE(asset->nodeTree[0].u.child[0] != nullptr);
    REQUIRE(context.input.position == bytes.size());
}
