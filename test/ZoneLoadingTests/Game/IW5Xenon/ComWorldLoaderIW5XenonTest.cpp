#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/comworld/comworld_load_db.h"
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
                auto block = std::make_unique<XBlock>("surface", i, i == 0 ? XBlockType::BLOCK_TYPE_TEMP : XBlockType::BLOCK_TYPE_NORMAL);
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

    ComWorld* Following()
    {
        return reinterpret_cast<ComWorld*>(std::uintptr_t{0xFFFFFFFFu});
    }

    std::vector<std::uint8_t> Fixture(std::uint32_t selector = 0xFFFFFFFFu)
    {
        std::vector<std::uint8_t> b(178u, 0);
        Word(b, 0, 0xFFFFFFFFu);
        Word(b, 4, 0x12345678u);
        Word(b, 8, 2);
        Word(b, 12, selector);
        b[16] = 'w';
        b[18] = 0x5A;
        b[98] = 0xA5;
        Word(b, 18 + 76, 0xFFFFFFFFu);
        Word(b, 98 + 76, 0x300000A5u);
        b.insert(b.end(), {'s', 'u', 'n', 0});
        return b;
    }
} // namespace

TEST_CASE("IW5 Xenon ComWorld preserves light roots and shared definition names", "[iw5][xbox][parser]")
{
    for (auto selector : {1u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x30000001u})
    {
        auto b = Fixture(selector);
        Context c(b);
        Loader_ComWorld loader(c.zone, *c.stream, c.load);
        auto* world = Following();
        REQUIRE(loader.Load(&world) != nullptr);
        REQUIRE(world->inUse == 0x12345678u);
        REQUIRE(world->primaryLightCount == 2u);
        REQUIRE(std::memcmp(world->source, b.data(), 16u) == 0);
        for (size_t i = 0; i < 2; ++i)
            REQUIRE(std::memcmp(world->primaryLights[i].source, b.data() + 18u + i * 80u, 80u) == 0);
        REQUIRE(std::string(world->name) == "w");
        REQUIRE(std::string(world->primaryLights[0].definitionName) == "sun");
        REQUIRE(world->primaryLights[0].definitionName == world->primaryLights[1].definitionName);
        REQUIRE(static_cast<const void*>(world->primaryLights[0].definitionName) == c.blocks[3]->m_buffer.get() + 164u);
        REQUIRE(c.input.position == b.size());
        for (size_t cut = 0; cut < b.size(); ++cut)
        {
            Context shortInput(std::vector<std::uint8_t>(b.begin(), b.begin() + cut));
            Loader_ComWorld reader(shortInput.zone, *shortInput.stream, shortInput.load);
            auto* asset = Following();
            REQUIRE_THROWS(reader.Load(&asset));
            REQUIRE(shortInput.zone.m_pools.GetTotalAssetCount() == 0u);
        }
    }
}

TEST_CASE("IW5 Xenon ComWorld checks root bounds and nullable arrays", "[iw5][xbox][parser]")
{
    Context empty({});
    Loader_ComWorld reader(empty.zone, *empty.stream, empty.load);
    ComWorld* world = nullptr;
    REQUIRE(reader.Load(&world) == nullptr);
    for (unsigned kind = 0; kind < 3; ++kind)
    {
        auto b = Fixture();
        if (kind == 0)
            Word(b, 0, 0);
        else
            Word(b, 8, kind == 1 ? 0xFFFFFFFFu : 0x40000000u);
        Context c(b);
        Loader_ComWorld loader(c.zone, *c.stream, c.load);
        world = Following();
        REQUIRE_THROWS(loader.Load(&world));
        REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    for (bool hasArray : {false, true})
    {
        auto b = Fixture();
        b.resize(18);
        Word(b, 8, 0);
        Word(b, 12, hasArray ? 1u : 0u);
        Context c(b);
        Loader_ComWorld loader(c.zone, *c.stream, c.load);
        world = Following();
        REQUIRE(loader.Load(&world) != nullptr);
        REQUIRE((world->primaryLights != nullptr) == hasArray);
        REQUIRE(world->primaryLightCount == 0u);
        REQUIRE(c.input.position == b.size());
    }
}

TEST_CASE("IW5 Xenon ComWorld INSERT retains exact duplicate-name metadata", "[iw5][xbox][parser]")
{
    auto b = Fixture();
    b.resize(18);
    Word(b, 8, 0);
    Word(b, 12, 0);
    const auto second = b;
    b.insert(b.end(), second.begin(), second.end());
    Context c(b);
    Loader_ComWorld loader(c.zone, *c.stream, c.load);
    auto* first = reinterpret_cast<ComWorld*>(std::uintptr_t{0xFFFFFFFEu});
    auto* info = loader.Load(&first);
    REQUIRE(info != nullptr);
    auto* next = Following();
    REQUIRE(loader.Load(&next) != nullptr);
    REQUIRE(next != first);
    auto* alias = reinterpret_cast<ComWorld*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == info);
    REQUIRE(alias == first);
    REQUIRE(c.input.position == b.size());
}
