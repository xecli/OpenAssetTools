#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/gfxworld/gfxworld_load_db.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
using namespace IW5Xenon;

namespace
{
    class WorldInput final : public ILoadingStream
    {
    public:
        explicit WorldInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* destination, size_t count) override
        {
            count = std::min({count, size_t{3u}, data.size() - position});
            if (count)
                std::memcpy(destination, data.data() + position, count);
            position += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(position);
        }

        std::vector<std::uint8_t> data;
        size_t position = 0;
    };

    struct Context
    {
        explicit Context(std::vector<std::uint8_t> bytes)
            : zone("surfaces", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                auto block = std::make_unique<XBlock>("surface",
                                                      i,
                                                      i == 0   ? XBlockType::BLOCK_TYPE_TEMP
                                                      : i == 2 ? XBlockType::BLOCK_TYPE_RUNTIME
                                                               : XBlockType::BLOCK_TYPE_NORMAL);
                block->Alloc(std::max(size_t{16384u}, input.data.size() * 2u + 4096u));
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, input, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        WorldInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Word(std::vector<std::uint8_t>& b, size_t p, std::uint32_t v)
    {
        for (size_t i = 0; i < 4; ++i)
            b[p + i] = static_cast<std::uint8_t>(v >> (24u - 8u * i));
    }

    GfxWorld* Following()
    {
        return reinterpret_cast<GfxWorld*>(std::uintptr_t{0xFFFFFFFFu});
    }

    std::vector<std::uint8_t> Fixture(std::uint32_t selector)
    {
        std::vector<std::uint8_t> b{
            255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0,   2,   0,   0,   0,   3,   0, 0, 0, 0, 0,   0,   0,   1,   0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 1, 255, 255, 255, 255, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1,
            0,   0,   0,   1,   0,   0,   0,   1,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 2, 0,   0,   0,   0,   0,   4,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 2,
            0,   0,   0,   1,   0,   0,   0,   2,   0, 0, 0,   1,   0,   0,   0,   1,   0, 0, 0, 1, 0,   0,   0,   1,   0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   1,   0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
            0,   0,   0,   0,   119, 0,   98,  0,   0, 0, 0,   2,   0,   0,   0,   1,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 1, 0,   0,   0,   1,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 2, 255, 255, 255, 255, 0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   1,   0,   0,   0, 1, 1, 0, 0,   0,   0,   0,   0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 1, 0, 0, 3, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   255, 255, 255, 255, 0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            109, 0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0,   0,   0,   0,   0,   0,   0,   0,   0, 0, 0,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        };
        for (const size_t p : {24u, 60u, 64u, 68u, 72u, 76u, 280u, 288u, 296u, 304u, 312u, 348u, 716u, 732u, 802u, 878u, 886u, 894u, 926u})
            Word(b, p, selector);
        return b;
    }
} // namespace

TEST_CASE("IW5 Xenon GfxWorld material memory aliases resolve through the material field", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> bytes(724u, 0u);
    Word(bytes, 0u, 0xFFFFFFFFu);
    Word(bytes, 4u, 0xFFFFFFFFu);
    Word(bytes, 0x158u, 1u);
    Word(bytes, 0x15Cu, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'w', 0, 'b', 0});
    bytes.insert(bytes.end(), {0xFFu, 0xFFu, 0xFFu, 0xFFu, 0, 0, 0, 0});
    const auto materialRoot = bytes.size();
    bytes.resize(bytes.size() + 0x58u, 0u);
    Word(bytes, materialRoot, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'m', 0});

    Context probe(bytes);
    Loader_GfxWorld probeLoader(probe.zone, *probe.stream, probe.load);
    auto* probeAsset = Following();
    REQUIRE(probeLoader.Load(&probeAsset) != nullptr);
    REQUIRE(probeAsset->materialMemory.data != nullptr);
    const auto* virtualBase = probe.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get();
    const auto virtualSize = probe.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer_size;
    const std::uint8_t* materialName = nullptr;
    for (size_t offset = 1u; offset + 1u < virtualSize; ++offset)
    {
        if (virtualBase[offset] == static_cast<std::uint8_t>('m') && virtualBase[offset + 1u] == 0u)
        {
            materialName = virtualBase + offset;
            break;
        }
    }
    REQUIRE(materialName != nullptr);
    const auto* materialMemoryWire = materialName - 8u;
    const auto virtualOffset = static_cast<std::uintptr_t>(materialMemoryWire - virtualBase);
    const auto materialRootSelector = static_cast<std::uint32_t>((XFILE_BLOCK_VIRTUAL << (32u - XENON_OFFSET_BLOCK_BIT_COUNT)) | virtualOffset) + 1u;

    Word(bytes, 0x10u, 1u);
    Word(bytes, 0x27Cu, 0xFFFFFFFFu);
    const auto surfaceRoot = bytes.size();
    bytes.resize(bytes.size() + 24u, 0u);
    Word(bytes, surfaceRoot + 0x10u, materialRootSelector);

    Context context(std::move(bytes));
    Loader_GfxWorld loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->staticVisibility.surfaces.count == 1u);
    REQUIRE(asset->staticVisibility.surfaces.data[0].material == asset->materialMemory.data[0].material);
    REQUIRE(context.input.position == context.input.data.size());
}

TEST_CASE("IW5 Xenon GfxWorld consumes nested geometry and lighting", "[iw5][xbox][parser]")
{
    for (auto selector : {1u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x30000001u})
    {
        auto b = Fixture(selector);
        Context c(b);
        Loader_GfxWorld loader(c.zone, *c.stream, c.load);
        auto* world = Following();
        REQUIRE(loader.Load(&world) != nullptr);
        REQUIRE(c.input.position == b.size());
        REQUIRE(std::memcmp(&world->record, b.data(), sizeof(GfxWorldRecord)) == 0);
        REQUIRE(std::string(world->name) == "w");
        REQUIRE(std::string(world->baseName) == "b");
        REQUIRE(world->planes.bytes == 40u);
        REQUIRE(world->nodes.bytes == 6u);
        REQUIRE(world->runtimeSceneBits.bytes == 2048u);
        REQUIRE(world->runtimeSceneBits.data == c.blocks[2]->m_buffer.get());
        REQUIRE(std::all_of(world->runtimeSceneBits.data,
                            world->runtimeSceneBits.data + 2048u,
                            [](auto x)
                            {
                                return x == 0;
                            }));
        REQUIRE(world->cellTrees.count == 1u);
        REQUIRE(world->cellTrees.data[0].trees.count == 1u);
        REQUIRE(world->cells.count == 1u);
        REQUIRE(world->cells.data[0].portals.count == 1u);
        REQUIRE(world->cells.data[0].portals.data[0].vertices.bytes == 36u);
        REQUIRE(world->lightGrid.rowStarts.bytes == 6u);
        REQUIRE(world->lightGrid.colors.bytes == 168u);
        REQUIRE(world->materialMemory.count == 1u);
        REQUIRE(std::string(world->materialMemory.data[0].material->name) == "m");
        REQUIRE(world->heroLights.bytes == 68u);
        for (size_t cut = 0; cut < b.size(); ++cut)
        {
            Context t(std::vector<std::uint8_t>(b.begin(), b.begin() + cut));
            Loader_GfxWorld reader(t.zone, *t.stream, t.load);
            auto* asset = Following();
            REQUIRE_THROWS(reader.Load(&asset));
            REQUIRE(t.zone.m_pools.GetAsset(ASSET_TYPE_GFXWORLD, "w") == nullptr);
        }
    }
}

TEST_CASE("IW5 Xenon GfxWorld validates root and light grid bounds", "[iw5][xbox][parser]")
{
    for (const auto field : {0u, 4u, 0x110u, 0x134u})
    {
        auto b = Fixture(1u);
        Word(b, field, field < 8u ? 0u : 0xFFFFFFFFu);
        Context c(b);
        Loader_GfxWorld reader(c.zone, *c.stream, c.load);
        auto* asset = Following();
        REQUIRE_THROWS(reader.Load(&asset));
    }
    Context c({});
    Loader_GfxWorld reader(c.zone, *c.stream, c.load);
    GfxWorld* asset = nullptr;
    REQUIRE(reader.Load(&asset) == nullptr);
}

namespace
{
    void HalfWord(std::vector<std::uint8_t>& bytes, const size_t position, const std::uint16_t value)
    {
        bytes[position] = static_cast<std::uint8_t>(value >> 8u);
        bytes[position + 1u] = static_cast<std::uint8_t>(value);
    }

    size_t UniqueSequenceOffset(const std::vector<std::uint8_t>& bytes, const std::vector<std::uint8_t>& sequence)
    {
        REQUIRE(!sequence.empty());
        const auto first = std::search(bytes.begin(), bytes.end(), sequence.begin(), sequence.end());
        REQUIRE(first != bytes.end());
        const auto second = std::search(std::next(first), bytes.end(), sequence.begin(), sequence.end());
        REQUIRE(second == bytes.end());
        return static_cast<size_t>(std::distance(bytes.begin(), first));
    }

    struct AabbAliasFixture
    {
        std::vector<std::uint8_t> bytes;
        size_t selectorOffset;
        size_t countOffset;
        std::uint32_t firstSelector;
        std::uint32_t unknownSelector;
    };

    AabbAliasFixture MakeAabbAliasFixture()
    {
        auto bytes = Fixture(0xFFFFFFFFu);
        Context original(bytes);
        Loader_GfxWorld originalLoader(original.zone, *original.stream, original.load);
        auto* originalAsset = Following();
        REQUIRE(originalLoader.Load(&originalAsset) != nullptr);
        const auto& originalTree = originalAsset->cellTrees.data[0].trees.data[0];
        std::vector<std::uint8_t> roots(originalAsset->cellTreeCounts.data, originalAsset->cellTreeCounts.data + 4u);
        roots.insert(roots.end(),
                     StoredBytes(originalAsset->cellTrees.data[0].record),
                     StoredBytes(originalAsset->cellTrees.data[0].record) + sizeof(GfxCellTreeRecord));
        roots.insert(roots.end(), StoredBytes(originalTree.record), StoredBytes(originalTree.record) + sizeof(GfxAabbTreeRecord));
        const auto countOffset = UniqueSequenceOffset(bytes, roots);
        const auto treeOffset = countOffset + 8u;
        REQUIRE(std::memcmp(bytes.data() + treeOffset, &originalTree.record, sizeof(GfxAabbTreeRecord)) == 0);
        REQUIRE(std::memcmp(originalTree.modelIndices.data, bytes.data() + treeOffset + sizeof(GfxAabbTreeRecord), originalTree.modelIndices.bytes) == 0);

        // Extend the serialized tree array structurally: first tree has six inline bytes;
        // the second has four.  The second payload is removed again for alias cases below.
        bytes.insert(bytes.begin() + treeOffset + 40u, 40u, 0u);
        const auto firstPayloadOffset = treeOffset + 80u;
        bytes.insert(bytes.begin() + firstPayloadOffset + 4u, 2u, 0u);
        bytes.insert(bytes.begin() + firstPayloadOffset + 6u, 4u, 0u);
        static constexpr std::array<std::uint8_t, 6> FIRST_PAYLOAD{0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u};
        std::copy(FIRST_PAYLOAD.begin(), FIRST_PAYLOAD.end(), bytes.begin() + firstPayloadOffset);
        Word(bytes, countOffset, 2u);
        HalfWord(bytes, treeOffset + 0x1Eu, 3u);
        HalfWord(bytes, treeOffset + 40u + 0x1Eu, 2u);
        const auto selectorOffset = treeOffset + 40u + 0x20u;
        Word(bytes, selectorOffset, 0xFFFFFFFFu);

        // Let the actual stream allocation establish the packed alias base; never bake a
        // virtual offset into this fixture.
        Context inlineContext(bytes);
        Loader_GfxWorld inlineLoader(inlineContext.zone, *inlineContext.stream, inlineContext.load);
        auto* inlineAsset = Following();
        REQUIRE(inlineLoader.Load(&inlineAsset) != nullptr);
        const auto* first = inlineAsset->cellTrees.data[0].trees.data[0].modelIndices.data;
        const auto* virtualBase = inlineContext.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get();
        REQUIRE(first >= virtualBase);
        const auto firstOffset = static_cast<size_t>(first - virtualBase);
        REQUIRE(firstOffset <= 0x0FFFFFFEu);
        REQUIRE(std::memcmp(first, bytes.data() + firstPayloadOffset, 6u) == 0);

        bytes.erase(bytes.begin() + firstPayloadOffset + 6u, bytes.begin() + firstPayloadOffset + 10u);
        const auto capacity = std::max(size_t{16384u}, bytes.size() * 2u + 4096u);
        return {std::move(bytes),
                selectorOffset,
                treeOffset + 40u + 0x1Eu,
                static_cast<std::uint32_t>(0x30000001u + firstOffset),
                static_cast<std::uint32_t>(0x30000001u + capacity - 2u)};
    }
} // namespace

TEST_CASE("IW5 Xenon GfxWorld preserves a suffix AABB model-index alias", "[iw5][xbox][parser]")
{
    auto fixture = MakeAabbAliasFixture();
    Word(fixture.bytes, fixture.selectorOffset, fixture.firstSelector + 2u);
    Context context(fixture.bytes);
    Loader_GfxWorld loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    const auto& first = asset->cellTrees.data[0].trees.data[0].modelIndices;
    const auto& second = asset->cellTrees.data[0].trees.data[1].modelIndices;
    REQUIRE(first.bytes == 6u);
    REQUIRE(second.bytes == 4u);
    REQUIRE(second.data == first.data + 2u);
    static constexpr std::array<std::uint8_t, 4> EXPECTED_SUFFIX{0x33u, 0x44u, 0x55u, 0x66u};
    REQUIRE(std::memcmp(second.data, EXPECTED_SUFFIX.data(), EXPECTED_SUFFIX.size()) == 0);
    REQUIRE(context.input.position == fixture.bytes.size());
}

TEST_CASE("IW5 Xenon GfxWorld rejects misaligned, overrun, and unknown AABB model-index aliases", "[iw5][xbox][parser]")
{
    auto fixture = MakeAabbAliasFixture();
    for (const auto selector : {fixture.firstSelector + 1u, fixture.firstSelector + 2u, fixture.unknownSelector})
    {
        auto bytes = fixture.bytes;
        if (selector == fixture.firstSelector + 2u)
            HalfWord(bytes, fixture.countOffset, 3u);
        Word(bytes, fixture.selectorOffset, selector);
        Context context(std::move(bytes));
        Loader_GfxWorld loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
    }
}
