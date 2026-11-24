#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/clipmap/clipmap_load_db.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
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
            : zone("clipmap", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("clipmap", i, type);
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

    void Word(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint32_t value)
    {
        bytes[offset] = static_cast<std::uint8_t>(value >> 24u);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 16u);
        bytes[offset + 2u] = static_cast<std::uint8_t>(value >> 8u);
        bytes[offset + 3u] = static_cast<std::uint8_t>(value);
    }

    void Half(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint16_t value)
    {
        bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value);
    }

    void AppendWord(std::vector<std::uint8_t>& bytes, const std::uint32_t value)
    {
        bytes.push_back(static_cast<std::uint8_t>(value >> 24u));
        bytes.push_back(static_cast<std::uint8_t>(value >> 16u));
        bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        bytes.push_back(static_cast<std::uint8_t>(value));
    }

    ClipMap* Following()
    {
        return reinterpret_cast<ClipMap*>(std::uintptr_t{0xFFFFFFFFu});
    }

    std::vector<std::uint8_t> Fixture()
    {
        std::vector<std::uint8_t> bytes(CLIPMAP_ROOT_WIRE_SIZE, 0u);
        Word(bytes, 0u, 0xFFFFFFFFu);
        Word(bytes, CLIPMAP_MAP_ENTS_OFFSET, 0xFFFFFFFFu);

        bytes.insert(bytes.end(), {'m', 'a', 'p', 0});

        const auto mapRoot = bytes.size();
        bytes.resize(mapRoot + 0x60u, 0u);
        Word(bytes, mapRoot, 0xFFFFFFFFu);
        Word(bytes, mapRoot + 4u, 0xFFFFFFFFu);
        Word(bytes, mapRoot + 8u, 5u);

        bytes.insert(bytes.end(), {'m', 'a', 'p', 0});
        bytes.insert(bytes.end(), {'{', 'x', '}', '\n', 0});
        return bytes;
    }

    std::vector<std::uint8_t> NonzeroFixture()
    {
        auto bytes = std::vector<std::uint8_t>(CLIPMAP_ROOT_WIRE_SIZE, 0u);
        Word(bytes, 0u, 0xFFFFFFFFu);
        Word(bytes, 0x50u, 0xFFFFFFFFu);
        Word(bytes, 0x54u, 1u);
        Word(bytes, 0x58u, 0xFFFFFFFFu);
        Word(bytes, 0x5Cu, 1u);
        Word(bytes, 0x60u, 0xFFFFFFFFu);
        Word(bytes, 0x64u, 1u);
        Word(bytes, 0x68u, 0xFFFFFFFFu);
        Word(bytes, 0x6Cu, 1u);
        Word(bytes, 0x70u, 0xFFFFFFFFu);
        Word(bytes, 0x74u, 0xFFFFFFFFu);
        Word(bytes, 0x78u, 1u);
        Word(bytes, 0x7Cu, 0xFFFFFFFFu);
        Word(bytes, 0x80u, 1u);
        Word(bytes, 0x84u, 0xFFFFFFFFu);
        Word(bytes, 0x88u, 1u);
        Word(bytes, 0x8Cu, 0xFFFFFFFFu);
        Word(bytes, 0x98u, 0xFFFFFFFFu);
        Half(bytes, 0xBCu, 1u);
        Word(bytes, 0xC0u, 0xFFFFFFFFu);

        bytes.insert(bytes.end(), {'m', 'a', 'p', 0});
        bytes.insert(bytes.end(), 8u, 0u);
        const auto leaf = bytes.size();
        bytes.resize(leaf + 40u, 0u);
        Half(bytes, leaf, 0x1234u);
        Half(bytes, leaf + 2u, 2u);
        Word(bytes, leaf + 4u, 0x01020304u);
        Word(bytes, leaf + 8u, 0x05060708u);
        for (std::size_t i = 0; i < 6u; ++i)
            Word(bytes, leaf + 12u + i * 4u, i < 3u ? 0x3F800000u : 0x40000000u);
        Word(bytes, leaf + 36u, 0xAABBCCDDu);
        for (std::size_t i = 0; i < 3u; ++i)
            AppendWord(bytes, 0x3F800000u);
        bytes.push_back(0x12u);
        bytes.push_back(0x34u);
        bytes.insert(bytes.end(), 4u, 0u);
        bytes.insert(bytes.end(), 4u, 0xA5u);
        for (std::size_t i = 0; i < 7u; ++i)
            AppendWord(bytes, 0x3F800000u);
        bytes.push_back(2u);
        bytes.push_back(1u);
        bytes.push_back(3u);
        bytes.push_back(0u);
        AppendWord(bytes, 0x01020304u);
        AppendWord(bytes, 0u);
        for (std::size_t i = 0; i < 3u; ++i)
            AppendWord(bytes, 0x3F800000u);
        const auto aabbMeta = bytes.size();
        bytes.resize(aabbMeta + 4u, 0u);
        Half(bytes, aabbMeta, 7u);
        Half(bytes, aabbMeta + 2u, 2u);
        AppendWord(bytes, 0x3F800000u);
        AppendWord(bytes, 0x40000000u);
        AppendWord(bytes, 0x40400000u);
        AppendWord(bytes, 0x090A0B0Cu);

        for (std::size_t i = 0; i < 6u; ++i)
            AppendWord(bytes, 0x3F800000u);
        const auto smodelMeta = bytes.size();
        bytes.resize(smodelMeta + 4u, 0u);
        Half(bytes, smodelMeta, 7u);
        Half(bytes, smodelMeta + 2u, 2u);

        const auto mapRoot = bytes.size();
        bytes.resize(mapRoot + 0x60u, 0u);
        Word(bytes, mapRoot, 0xFFFFFFFFu);
        Word(bytes, mapRoot + 4u, 0xFFFFFFFFu);
        Word(bytes, mapRoot + 8u, 5u);
        bytes.insert(bytes.end(), {'m', 'a', 'p', 0});
        bytes.insert(bytes.end(), {'{', 'x', '}', '\n', 0});
        return bytes;
    }

    std::vector<std::uint8_t> RuntimeFixture()
    {
        auto bytes = Fixture();
        Half(bytes, 0xC4u, 1u);
        Word(bytes, 0xC8u, 0xFFFFFFFFu);
        Word(bytes, 0xD0u, 0xFFFFFFFFu);
        Word(bytes, 0xD8u, 0xFFFFFFFFu);
        Word(bytes, 0xE0u, 0xFFFFFFFFu);
        const auto def = bytes.size();
        bytes.resize(def + CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, 0u);
        Word(bytes, def + 0x34u, 0xFFFFFFFFu);
        for (std::size_t i = 0; i < 3u; ++i)
            AppendWord(bytes, 0x3F800000u);
        for (std::size_t i = 0; i < 3u; ++i)
            AppendWord(bytes, 0x40000000u);
        bytes.insert(bytes.end(), 4u, 0u);
        AppendWord(bytes, 0x40400000u);
        AppendWord(bytes, 0x40800000u);
        AppendWord(bytes, 0x40A00000u);
        AppendWord(bytes, 0x40C00000u);
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Xenon ClipMap consumes the 0x60-byte MapEnts root and bounded body", "[iw5][xbox][parser]")
{
    const auto bytes = Fixture();
    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->mapEnts != nullptr);
    REQUIRE(asset->mapEnts->numEntityChars == 5);
    REQUIRE(asset->mapEnts->trigger.count == 0u);
    REQUIRE(asset->mapEnts->clientTrigger.numClientTriggerNodes == 0u);
    REQUIRE(std::string(asset->mapEnts->name) == "map");
    REQUIRE(std::string(asset->mapEnts->entityString) == "{x}\n");
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap rejects every truncation before MapEnts body completion", "[iw5][xbox][parser]")
{
    const auto bytes = Fixture();
    for (size_t cut = 0; cut < bytes.size(); ++cut)
    {
        Context context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
        Loader_ClipMap loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon ClipMap preserves INSERT aliases without rereading the source", "[iw5][xbox][parser]")
{
    const auto bytes = Fixture();
    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* first = reinterpret_cast<ClipMap*>(std::uintptr_t{0xFFFFFFFEu});

    const auto* firstInfo = loader.Load(&first);
    REQUIRE(firstInfo != nullptr);

    auto* alias = reinterpret_cast<ClipMap*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == firstInfo);
    REQUIRE(alias == first);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap decodes nonzero geometry records in big endian order", "[iw5][xbox][parser]")
{
    const auto bytes = NonzeroFixture();
    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->nodes[0].children[0] == 0);
    REQUIRE(asset->leafs[0].firstCollAabbIndex == 0x1234u);
    REQUIRE(asset->leafs[0].brushContents == 0x01020304);
    REQUIRE(asset->verts[0][0] == 1.0f);
    REQUIRE(asset->triIndices[0] == 0x1234u);
    REQUIRE(asset->borders[0].zBase == 1.0f);
    REQUIRE(asset->partitions[0].triCount == 2u);
    REQUIRE(asset->partitions[0].firstTri == 0x01020304);
    REQUIRE(asset->aabbTrees[0].materialIndex == 7u);
    REQUIRE(asset->smodelNodes[0].firstChild == 7u);
    REQUIRE(context.input.position == bytes.size());
}

namespace
{
    // The fixture's single border occupies virtual offsets 76..103; a partition without borders may
    // point at offset 104, one past the end of the border array.
    std::vector<std::uint8_t> PartitionBorderSelectorFixture(const std::uint32_t selector)
    {
        auto bytes = NonzeroFixture();
        const std::uint8_t partition[]{2u, 1u, 3u, 0u, 0x01u, 0x02u, 0x03u, 0x04u};
        const auto at = std::search(bytes.begin(), bytes.end(), std::begin(partition), std::end(partition)) - bytes.begin();
        REQUIRE(static_cast<std::size_t>(at) < bytes.size());
        Word(bytes, static_cast<std::size_t>(at) + 8u, selector);
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Xenon ClipMap keeps a partition border pointer at the end of the border array", "[iw5][xbox][parser]")
{
    const auto bytes = PartitionBorderSelectorFixture(0x30000000u | (104u + 1u));
    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->partitions[0].borders == asset->borders + 1);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap rejects a partition border pointer outside the border array", "[iw5][xbox][parser]")
{
    const auto bytes = PartitionBorderSelectorFixture(0x30000000u | (132u + 1u));
    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE_THROWS(loader.Load(&asset));
}

TEST_CASE("IW5 Xenon ClipMap routes hinge bodies and zero-fills runtime arrays without source reads", "[iw5][xbox][parser]")
{
    const auto bytes = RuntimeFixture();
    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->dynEntDefList[0] != nullptr);
    REQUIRE(asset->dynEntDefList[0][0].hinge != nullptr);
    REQUIRE(asset->dynEntDefList[0][0].hinge->axisOrigin[0] == 1.0f);
    REQUIRE(asset->dynEntDefList[0][0].hinge->axisDir[0] == 2.0f);
    REQUIRE(asset->dynEntPoseList[0] != nullptr);
    REQUIRE(asset->dynEntClientList[0] != nullptr);
    REQUIRE(asset->dynEntCollList[0] != nullptr);
    REQUIRE(std::all_of(StoredBytes(asset->dynEntPoseList[0]->source),
                        StoredBytes(asset->dynEntPoseList[0]->source) + sizeof(ClipMapDynEntityPose::source),
                        [](const auto value)
                        {
                            return value == 0u;
                        }));
    REQUIRE(std::all_of(StoredBytes(asset->dynEntClientList[0]->source),
                        StoredBytes(asset->dynEntClientList[0]->source) + sizeof(ClipMapDynEntityClient::source),
                        [](const auto value)
                        {
                            return value == 0u;
                        }));
    REQUIRE(std::all_of(StoredBytes(asset->dynEntCollList[0]->source),
                        StoredBytes(asset->dynEntCollList[0]->source) + sizeof(ClipMapDynEntityColl::source),
                        [](const auto value)
                        {
                            return value == 0u;
                        }));
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap streams every nonzero raw root selector including positive and INSERT values", "[iw5][xbox][parser]")
{
    auto bytes = NonzeroFixture();
    Word(bytes, 0x50u, 0x10203040u);
    Word(bytes, 0x58u, 0xFFFFFFFEu);
    Word(bytes, 0x60u, 0x10203040u);
    Word(bytes, 0x68u, 0xFFFFFFFEu);
    Word(bytes, 0x70u, 0x10203040u);
    Word(bytes, 0x74u, 0xFFFFFFFEu);
    Word(bytes, 0x7Cu, 0x10203040u);
    Word(bytes, 0x84u, 0xFFFFFFFEu);
    Word(bytes, 0x8Cu, 0x10203040u);
    Word(bytes, 0xC0u, 0xFFFFFFFEu);
    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->nodes != nullptr);
    REQUIRE(asset->aabbTrees != nullptr);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap keeps MapEnts ClientTriggers as any-nonzero raw spans", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    constexpr size_t mapRoot = CLIPMAP_ROOT_WIRE_SIZE + 4u;
    constexpr size_t client = mapRoot + 0x24u;
    Word(bytes, client + 0x18u, 1u);
    Word(bytes, client + 0x1Cu, 0x10203040u);

    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->mapEnts->clientTrigger.numClientTriggerNodes == 0u);
}

TEST_CASE("IW5 Xenon ClipMap uses runtime record spans without consuming source bytes", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    Half(bytes, 0xC4u, 2u);
    Word(bytes, 0xC8u, 0x10203040u);
    Word(bytes, 0xD0u, 0xFFFFFFFEu);
    Word(bytes, 0xD8u, 0x10203040u);
    Word(bytes, 0xE0u, 0xFFFFFFFEu);
    const auto def = bytes.size();
    bytes.resize(def + 2u * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, 0u);
    Word(bytes, def + 0x5Cu, 0x12345678u);
    Word(bytes, def + CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE + 0x38u, 0x3F800000u);

    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->dynEntDefList[0][0].contents == 0x12345678);
    REQUIRE(asset->dynEntDefList[0][1].mass.centerOfMass[0] == 1.0f);
    REQUIRE(std::all_of(StoredBytes(asset->dynEntPoseList[0][1].source),
                        StoredBytes(asset->dynEntPoseList[0][1].source) + sizeof(ClipMapDynEntityPose::source),
                        [](const auto value)
                        {
                            return value == 0u;
                        }));
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap allocates zero-count FOLLOWING trigger spans", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    constexpr size_t mapRoot = CLIPMAP_ROOT_WIRE_SIZE + 4u;
    Word(bytes, mapRoot + 0x10u, 0xFFFFFFFFu);
    Word(bytes, mapRoot + 0x18u, 0xFFFFFFFFu);
    Word(bytes, mapRoot + 0x20u, 0xFFFFFFFFu);
    Word(bytes, 0xA8u, 0xFFFFFFFFu);
    Word(bytes, 0xB0u, 0xFFFFFFFFu);
    Word(bytes, 0xB8u, 0xFFFFFFFFu);

    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->mapEnts->trigger.models != nullptr);
    REQUIRE(asset->mapEnts->trigger.hulls != nullptr);
    REQUIRE(asset->mapEnts->trigger.slabs != nullptr);
    REQUIRE(asset->stageTrigger.models != nullptr);
    REQUIRE(asset->stageTrigger.hulls != nullptr);
    REQUIRE(asset->stageTrigger.slabs != nullptr);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap reads the arrays of a ClipInfo that pInfo loads inline", "[iw5][xbox][parser]")
{
    // TU24 reads a pInfo record that is not an offset as its own 64-byte ClipInfo in TEMP, followed by
    // its arrays (here one material and its name), even when the root's inline ClipInfo is empty.
    std::vector<std::uint8_t> bytes(CLIPMAP_ROOT_WIRE_SIZE, 0u);
    Word(bytes, 0u, 0xFFFFFFFFu);
    Word(bytes, CLIPMAP_PINFO_OFFSET, 0xFFFFFFFEu);
    bytes.insert(bytes.end(), {'m', 'a', 'p', 0});

    const auto info = bytes.size();
    bytes.resize(info + CLIPINFO_WIRE_SIZE, 0u);
    Word(bytes, info + 8u, 1u);
    Word(bytes, info + 0xCu, 0xFFFFFFFFu);

    AppendWord(bytes, 0xFFFFFFFFu);
    AppendWord(bytes, 0x11u);
    AppendWord(bytes, 0x22u);
    bytes.insert(bytes.end(), {'m', 'a', 't', 0});

    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->info.numMaterials == 0u);
    REQUIRE(asset->pInfo != nullptr);
    REQUIRE(asset->pInfo != &asset->info);
    REQUIRE(asset->pInfo->numMaterials == 1u);
    REQUIRE(asset->pInfo->materials != nullptr);
    REQUIRE(std::string(asset->pInfo->materials[0].name) == "mat");
    REQUIRE(asset->pInfo->materials[0].surfaceFlags == 0x11);
    REQUIRE(asset->pInfo->materials[0].contents == 0x22);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon ClipMap keeps the arrays of a pInfo ClipInfo when TEMP is reused", "[iw5][xbox][parser]")
{
    // The pInfo record and its arrays live in TEMP; the MapEnts root that follows is loaded at the same TEMP position.
    std::vector<std::uint8_t> bytes(CLIPMAP_ROOT_WIRE_SIZE, 0u);
    Word(bytes, 0u, 0xFFFFFFFFu);
    Word(bytes, CLIPMAP_PINFO_OFFSET, 0xFFFFFFFEu);
    Word(bytes, CLIPMAP_MAP_ENTS_OFFSET, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'m', 'a', 'p', 0});

    const auto info = bytes.size();
    bytes.resize(info + CLIPINFO_WIRE_SIZE, 0u);
    Word(bytes, info + 8u, 1u); // one material
    Word(bytes, info + 0xCu, 0xFFFFFFFFu);
    Word(bytes, info + 0x18u, 4u); // four brush edges
    Word(bytes, info + 0x1Cu, 0xFFFFFFFFu);
    AppendWord(bytes, 0xFFFFFFFFu);
    AppendWord(bytes, 0x11u);
    AppendWord(bytes, 0x22u);
    bytes.insert(bytes.end(), {'m', 'a', 't', 0});
    bytes.insert(bytes.end(), {0xA1u, 0xA2u, 0xA3u, 0xA4u});

    const auto mapRoot = bytes.size();
    bytes.resize(mapRoot + 0x60u, 0u);
    Word(bytes, mapRoot, 0xFFFFFFFFu);
    Word(bytes, mapRoot + 4u, 0xFFFFFFFFu);
    Word(bytes, mapRoot + 8u, 5u);
    bytes.insert(bytes.end(), {'m', 'a', 'p', 0});
    bytes.insert(bytes.end(), {'{', 'x', '}', '\n', 0});

    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(asset->pInfo != nullptr);
    REQUIRE(asset->pInfo->numBrushEdges == 4u);
    REQUIRE(asset->pInfo->brushEdges != nullptr);
    CHECK(asset->pInfo->brushEdges[0] == 0xA1u);
    CHECK(asset->pInfo->brushEdges[3] == 0xA4u);
    REQUIRE(asset->pInfo->materials != nullptr);
    CHECK(std::string(asset->pInfo->materials[0].name) == "mat");
}

TEST_CASE("IW5 Xenon ClipMap treats only -1 as an inline ClipInfo array", "[iw5][xbox][parser]")
{
    // TU24 0x821D9378 converts every other non-null array pointer as a block offset, -2 included.
    std::vector<std::uint8_t> bytes(CLIPMAP_ROOT_WIRE_SIZE, 0u);
    Word(bytes, 0u, 0xFFFFFFFFu);
    Word(bytes, 8u + 0x18u, 4u);
    Word(bytes, 8u + 0x1Cu, 0xFFFFFFFEu);
    bytes.insert(bytes.end(), {'m', 'a', 'p', 0});

    Context context(bytes);
    Loader_ClipMap loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    CHECK_THROWS(loader.Load(&asset));
}
