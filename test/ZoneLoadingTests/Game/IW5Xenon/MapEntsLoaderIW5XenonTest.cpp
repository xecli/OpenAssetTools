#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/mapents/mapents_load_db.h"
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
        size_t position = 0u;
    };

    struct Context
    {
        explicit Context(std::vector<std::uint8_t> bytes)
            : zone("mapents", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned index = 0u; index < MAX_XFILE_COUNT; ++index)
            {
                const auto type = index == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : index == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                                 : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("mapents", index, type);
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

    void AppendHalf(std::vector<std::uint8_t>& bytes, const std::uint16_t value)
    {
        bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        bytes.push_back(static_cast<std::uint8_t>(value));
    }

    void AppendFloat(std::vector<std::uint8_t>& bytes, const std::uint32_t value)
    {
        AppendWord(bytes, value);
    }

    IW5::MapEnts* Following()
    {
        return reinterpret_cast<IW5::MapEnts*>(std::uintptr_t{0xFFFFFFFFu});
    }

    std::vector<std::uint8_t> Fixture()
    {
        std::vector<std::uint8_t> bytes(0x60u, 0u);
        Word(bytes, 0u, 0xFFFFFFFFu);
        Word(bytes, 4u, 0xFFFFFFFFu);
        Word(bytes, 8u, 5u);
        bytes.insert(bytes.end(), {'m', 'a', 'p', 0});
        bytes.insert(bytes.end(), {'{', 'x', '}', '\n', 0});
        return bytes;
    }

    std::vector<std::uint8_t> NonzeroFixture()
    {
        std::vector<std::uint8_t> bytes(0x60u, 0u);
        Word(bytes, 0u, 0xFFFFFFFFu);
        Word(bytes, 4u, 0xFFFFFFFFu);
        Word(bytes, 8u, 5u);

        Word(bytes, 0x0Cu, 1u);
        Word(bytes, 0x10u, 0xFFFFFFFFu);
        Word(bytes, 0x14u, 1u);
        Word(bytes, 0x18u, 0xFFFFFFFFu);
        Word(bytes, 0x1Cu, 1u);
        Word(bytes, 0x20u, 0xFFFFFFFFu);

        Word(bytes, 0x24u, 1u);
        Word(bytes, 0x28u, 0xFFFFFFFFu);
        Word(bytes, 0x2Cu, 1u);
        Word(bytes, 0x30u, 0xFFFFFFFFu);
        Word(bytes, 0x34u, 1u);
        Word(bytes, 0x38u, 0xFFFFFFFFu);
        Half(bytes, 0x3Cu, 1u);
        Word(bytes, 0x40u, 0xFFFFFFFFu);
        Word(bytes, 0x44u, 3u);
        Word(bytes, 0x48u, 0xFFFFFFFFu);
        Word(bytes, 0x4Cu, 0xFFFFFFFFu);
        Word(bytes, 0x50u, 0xFFFFFFFFu);
        Word(bytes, 0x54u, 0xFFFFFFFFu);
        Word(bytes, 0x58u, 0xFFFFFFFFu);
        Word(bytes, 0x5Cu, 0xFFFFFFFFu);

        // The two-byte name plus five-byte entity body make the first
        // four-byte-aligned record start at an intentionally unaligned source
        // offset. Stream allocation alignment must not consume source padding.
        bytes.insert(bytes.end(), {'m', 0});
        bytes.insert(bytes.end(), {'{', 'x', '}', '\n', 0});

        AppendWord(bytes, 0x01020304u);
        AppendHalf(bytes, 0x1122u);
        AppendHalf(bytes, 0x3344u);
        for (const auto value : {0x3F800000u, 0x40000000u, 0x40400000u, 0x40800000u, 0x40A00000u, 0x40C00000u})
            AppendFloat(bytes, value);
        AppendWord(bytes, 0x10203040u);
        AppendHalf(bytes, 0x5566u);
        AppendHalf(bytes, 0x7788u);
        for (const auto value : {0x40E00000u, 0x41000000u, 0x41100000u, 0x41200000u, 0x41300000u})
            AppendFloat(bytes, value);

        AppendWord(bytes, 0x21222324u);
        AppendHalf(bytes, 0x2526u);
        AppendHalf(bytes, 0x2728u);
        for (const auto value : {0x41400000u, 0x41500000u, 0x41600000u, 0x41700000u, 0x41800000u, 0x41880000u})
            AppendFloat(bytes, value);
        AppendWord(bytes, 0x31323334u);
        AppendHalf(bytes, 0x3536u);
        AppendHalf(bytes, 0x3738u);
        for (const auto value : {0x41900000u, 0x41980000u, 0x41A00000u, 0x41A80000u, 0x41B00000u})
            AppendFloat(bytes, value);

        for (const auto value : {0x41B80000u, 0x41C00000u, 0x41C80000u, 0x41D00000u, 0x41D80000u, 0x41E00000u})
            AppendFloat(bytes, value);
        AppendHalf(bytes, 0x1234u);
        AppendHalf(bytes, 0x5678u);
        bytes.insert(bytes.end(), {'a', 'b', 0});
        AppendHalf(bytes, 0x9ABCu);
        bytes.push_back(0xDEu);
        for (const auto value : {0x41E80000u, 0x41F00000u, 0x41F80000u})
            AppendFloat(bytes, value);
        AppendFloat(bytes, 0x42000000u);
        AppendHalf(bytes, 0xFEDCu);
        return bytes;
    }

} // namespace

TEST_CASE("IW5 Xenon MapEnts consumes a nonempty FOLLOWING entity body", "[iw5][xbox][parser]")
{
    const auto bytes = Fixture();
    Context context(bytes);
    Loader_MapEnts loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    const auto* info = loader.Load(&asset);
    REQUIRE(info != nullptr);
    REQUIRE(info->Asset() == asset);
    REQUIRE(std::string(asset->name) == "map");
    REQUIRE(std::string(asset->entityString) == "{x}\n");
    REQUIRE(asset->numEntityChars == 5);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_MAP_ENTS, "map") == info);
}

TEST_CASE("IW5 Xenon MapEnts rejects a negative big-endian entity length before reading its body", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    Word(bytes, 8u, 0x80000000u);
    Context context(bytes);
    Loader_MapEnts loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE_THROWS(loader.Load(&asset));
    REQUIRE(context.input.position == 0x60u);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon MapEnts decodes nonzero trigger and client-trigger records in source order", "[iw5][xbox][parser]")
{
    const auto bytes = NonzeroFixture();
    Context context(bytes);
    Loader_MapEnts loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(std::string(asset->name) == "m");
    REQUIRE(std::string(asset->entityString) == "{x}\n");
    REQUIRE(asset->numEntityChars == 5);

    REQUIRE(asset->trigger.count == 1u);
    REQUIRE(asset->trigger.models[0].contents == 0x01020304);
    REQUIRE(asset->trigger.models[0].hullCount == 0x1122u);
    REQUIRE(asset->trigger.models[0].firstHull == 0x3344u);
    REQUIRE(asset->trigger.hullCount == 1u);
    REQUIRE(asset->trigger.hulls[0].bounds.midPoint.v[0] == 1.0f);
    REQUIRE(asset->trigger.hulls[0].bounds.halfSize.v[2] == 6.0f);
    REQUIRE(asset->trigger.hulls[0].contents == 0x10203040);
    REQUIRE(asset->trigger.hulls[0].slabCount == 0x5566u);
    REQUIRE(asset->trigger.hulls[0].firstSlab == 0x7788u);
    REQUIRE(asset->trigger.slabCount == 1u);
    REQUIRE(asset->trigger.slabs[0].dir[2] == 9.0f);
    REQUIRE(asset->trigger.slabs[0].midPoint == 10.0f);
    REQUIRE(asset->trigger.slabs[0].halfSize == 11.0f);

    const auto& client = asset->clientTrigger;
    REQUIRE(client.trigger.count == 1u);
    REQUIRE(client.trigger.models[0].contents == 0x21222324);
    REQUIRE(client.trigger.models[0].hullCount == 0x2526u);
    REQUIRE(client.trigger.models[0].firstHull == 0x2728u);
    REQUIRE(client.trigger.hullCount == 1u);
    REQUIRE(client.trigger.hulls[0].bounds.midPoint.v[2] == 14.0f);
    REQUIRE(client.trigger.hulls[0].bounds.halfSize.v[0] == 15.0f);
    REQUIRE(client.trigger.hulls[0].contents == 0x31323334);
    REQUIRE(client.trigger.hulls[0].slabCount == 0x3536u);
    REQUIRE(client.trigger.hulls[0].firstSlab == 0x3738u);
    REQUIRE(client.trigger.slabCount == 1u);
    REQUIRE(client.trigger.slabs[0].dir[0] == 18.0f);
    REQUIRE(client.trigger.slabs[0].halfSize == 22.0f);
    REQUIRE(client.numClientTriggerNodes == 1u);
    REQUIRE(client.clientTriggerAabbTree[0].bounds.midPoint.v[0] == 23.0f);
    REQUIRE(client.clientTriggerAabbTree[0].bounds.halfSize.v[2] == 28.0f);
    REQUIRE(client.clientTriggerAabbTree[0].firstChild == 0x1234u);
    REQUIRE(client.clientTriggerAabbTree[0].childCount == 0x5678u);
    REQUIRE(client.triggerStringLength == 3u);
    REQUIRE(std::string(client.triggerString) == "ab");
    REQUIRE(client.triggerStringOffsets[0] == 0x9ABCu);
    REQUIRE(client.triggerType[0] == 0xDEu);
    REQUIRE(client.origins[0].v[2] == 31.0f);
    REQUIRE(client.scriptDelay[0] == 32.0f);
    REQUIRE(static_cast<std::uint16_t>(client.audioTriggers[0]) == 0xFEDCu);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon MapEnts preserves INSERT aliases without rereading its body", "[iw5][xbox][parser]")
{
    const auto bytes = Fixture();
    Context context(bytes);
    Loader_MapEnts loader(context.zone, *context.stream, context.load);
    auto* first = reinterpret_cast<IW5::MapEnts*>(std::uintptr_t{0xFFFFFFFEu});

    const auto* firstInfo = loader.Load(&first);
    REQUIRE(firstInfo != nullptr);
    auto* alias = reinterpret_cast<IW5::MapEnts*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == firstInfo);
    REQUIRE(alias == first);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon MapEnts rejects every standalone-body truncation", "[iw5][xbox][parser]")
{
    const auto bytes = Fixture();
    for (size_t cut = 0u; cut < bytes.size(); ++cut)
    {
        Context context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
        Loader_MapEnts loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon ContentLoader dispatches standalone MapEnts asset ID 17", "[iw5][xbox][parser]")
{
    auto bytes = std::vector<std::uint8_t>(16u, 0u);
    Word(bytes, 8u, 1u);
    Word(bytes, 12u, 0xFFFFFFFFu);
    AppendWord(bytes, ASSET_TYPE_MAP_ENTS);
    AppendWord(bytes, 0xFFFFFFFFu);
    const auto body = Fixture();
    bytes.insert(bytes.end(), body.begin(), body.end());

    Context context(bytes);
    ContentLoader loader(context.zone, *context.stream, context.load);
    loader.Load();
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_MAP_ENTS, "map") != nullptr);
}
