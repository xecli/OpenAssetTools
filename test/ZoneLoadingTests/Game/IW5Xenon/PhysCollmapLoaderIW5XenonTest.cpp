#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/physcollmap/physcollmap_load_db.h"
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
    class PhysicsInput final : public ILoadingStream
    {
    public:
        explicit PhysicsInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* dst, size_t count) override
        {
            count = std::min({count, size_t{3u}, data.size() - position});
            if (count)
                std::memcpy(dst, data.data() + position, count);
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
        explicit Context(std::vector<std::uint8_t> bytes, std::uint32_t externalName = 0u)
            : zone("physics", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                auto block = std::make_unique<XBlock>("physics", i, i == 0 ? XBlockType::BLOCK_TYPE_TEMP : XBlockType::BLOCK_TYPE_NORMAL);
                auto size = std::max(size_t{16384u}, input.data.size() * 2u + 4096u);
                if (externalName && i == 3u)
                    size = std::max(size, size_t((externalName - 1u) & 0x0FFFFFFFu) + 64u);
                block->Alloc(size);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, input, zone.Memory(), std::nullopt);
            if (externalName)
            {
                REQUIRE(((externalName - 1u) >> 28u) == 3u);
                const auto offset = (externalName - 1u) & 0x0FFFFFFFu;
                REQUIRE(offset > input.data.size() * 2u + 64u);
                std::memcpy(blocks[3]->m_buffer.get() + offset, "external_test_name", 19u);
            }
        }

        Zone zone;
        LoadContext load;
        PhysicsInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Word(std::vector<std::uint8_t>& bytes, size_t at, std::uint32_t value)
    {
        for (size_t i = 0; i < 4; ++i)
            bytes[at + i] = static_cast<std::uint8_t>(value >> (24u - i * 8u));
    }

    PhysCollmap* Following()
    {
        return reinterpret_cast<PhysCollmap*>(std::uintptr_t{0xFFFFFFFFu});
    }

    std::vector<std::uint8_t> Fixture(bool shared = false, std::uint32_t selector = 0xFFFFFFFFu)
    {
        std::vector<std::uint8_t> bytes(226u, 0u);
        Word(bytes, 0u, 0xFFFFFFFFu);
        Word(bytes, 4u, 1u);
        Word(bytes, 8u, selector);
        bytes[72] = 'p';
        Word(bytes, 74u, selector);
        bytes[142u + 0x19u] = 2u;
        Word(bytes, 142u + 0x1Cu, selector);
        Word(bytes, 142u + 0x20u, selector);
        Word(bytes, 142u + 0x3Cu, 3u);
        Word(bytes, 142u + 0x40u, 0xFFFFFFFFu);
        Word(bytes, 210u, 0xFFFFFFFFu);
        Word(bytes, 218u, shared ? 0x3000009Du : 0xFFFFFFFFu);
        for (unsigned i = 0; i < (shared ? 20u : 40u); ++i)
            bytes.push_back(static_cast<std::uint8_t>(i));
        bytes.insert(bytes.end(), {'a', 'b', 'c'});
        for (unsigned i = 0; i < 40u; ++i)
            bytes.push_back(static_cast<std::uint8_t>(100u + i));
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Xenon physics reads all brush children and retains wire bytes", "[iw5][xbox][parser]")
{
    for (auto selector : {1u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x30000001u})
    {
        auto bytes = Fixture(false, selector);
        Context c(bytes);
        Loader_PhysCollmap loader(c.zone, *c.stream, c.load);
        auto* value = Following();
        const auto* info = loader.Load(&value);
        REQUIRE(info != nullptr);
        REQUIRE(c.input.position == bytes.size());
        REQUIRE(value->count == 1u);
        REQUIRE(std::string(value->name) == "p");
        REQUIRE(info->m_dependencies.empty());
        REQUIRE(std::memcmp(StoredBytes(value->source), bytes.data(), 72u) == 0);
        const auto* brush = value->geoms[0].brush;
        REQUIRE(std::memcmp(StoredBytes(value->geoms[0].source), bytes.data() + 74u, 68u) == 0);
        REQUIRE(std::memcmp(StoredBytes(brush->source), bytes.data() + 142u, 68u) == 0);
        REQUIRE(brush->sideCount == 2u);
        REQUIRE(brush->adjacencyByteCount == 3u);
        REQUIRE(std::memcmp(StoredBytes(brush->sides[0].plane->source), bytes.data() + 226u, 20u) == 0);
        REQUIRE(std::memcmp(StoredBytes(brush->sides[1].plane->source), bytes.data() + 246u, 20u) == 0);
        REQUIRE(std::memcmp(brush->planes, bytes.data() + 269u, 40u) == 0);
        REQUIRE(std::memcmp(brush->adjacency, "abc", 3u) == 0);
        REQUIRE(reinterpret_cast<const void*>(brush->planes) == c.blocks[3]->m_buffer.get() + 200u);
    }
}

TEST_CASE("IW5 Xenon physics preserves shared planes and rejects truncated bodies", "[iw5][xbox][parser]")
{
    auto bytes = Fixture(true);
    Context c(bytes);
    Loader_PhysCollmap loader(c.zone, *c.stream, c.load);
    auto* value = Following();
    REQUIRE(loader.Load(&value) != nullptr);
    REQUIRE(c.input.position == bytes.size());
    REQUIRE(value->geoms[0].brush->sides[0].plane == value->geoms[0].brush->sides[1].plane);
    for (size_t cut = 0; cut < bytes.size(); ++cut)
    {
        Context truncated(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
        Loader_PhysCollmap reader(truncated.zone, *truncated.stream, truncated.load);
        auto* asset = Following();
        REQUIRE_THROWS(reader.Load(&asset));
        REQUIRE(truncated.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon physics rejects invalid names counts and plane aliases", "[iw5][xbox][parser]")
{
    for (const auto offset : {0u, 4u, 218u})
    {
        auto bytes = Fixture();
        Word(bytes, offset, offset == 0 ? 0u : offset == 4 ? 0xFFFFFFFFu : 0x30000005u);
        Context c(bytes);
        Loader_PhysCollmap loader(c.zone, *c.stream, c.load);
        auto* value = Following();
        REQUIRE_THROWS(loader.Load(&value));
        REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    Context c({});
    Loader_PhysCollmap loader(c.zone, *c.stream, c.load);
    PhysCollmap* value = nullptr;
    REQUIRE(loader.Load(&value) == nullptr);
    REQUIRE(c.input.position == 0u);
}

TEST_CASE("IW5 Xenon physics retains INSERT identity across duplicate asset names", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    const auto one = bytes;
    bytes.insert(bytes.end(), one.begin(), one.end());
    Context c(bytes);
    Loader_PhysCollmap loader(c.zone, *c.stream, c.load);
    auto* first = reinterpret_cast<PhysCollmap*>(std::uintptr_t{0xFFFFFFFEu});
    auto* firstInfo = loader.Load(&first);
    REQUIRE(firstInfo != nullptr);
    auto* second = Following();
    REQUIRE(loader.Load(&second) != nullptr);
    REQUIRE(first != second);
    auto* alias = reinterpret_cast<PhysCollmap*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == firstInfo);
    REQUIRE(alias == first);
    REQUIRE(c.input.position == bytes.size());
    REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 2u);
}

TEST_CASE("IW5 Xenon physics checks shared plane extents and zero-count arrays", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    bytes.resize(bytes.size() - 40u);
    Word(bytes, 142u + 0x40u, 0x3000009Du);
    Context adjacent(bytes);
    Loader_PhysCollmap adjacentLoader(adjacent.zone, *adjacent.stream, adjacent.load);
    auto* combined = Following();
    REQUIRE(adjacentLoader.Load(&combined) != nullptr);
    const auto* brush = combined->geoms[0].brush;
    REQUIRE(brush->planes == brush->sides[0].plane);
    REQUIRE(brush->planes + 1u == brush->sides[1].plane);
    REQUIRE(std::memcmp(brush->planes, bytes.data() + 226u, 40u) == 0);
    REQUIRE(adjacent.input.position == bytes.size());
    // Two sides sharing one plane cannot supply a two-plane array: the
    // next bytes are adjacency data, not a second registered plane.
    bytes = Fixture(true);
    Word(bytes, 142u + 0x40u, 0x3000009Du);
    Context invalid(bytes);
    Loader_PhysCollmap loader(invalid.zone, *invalid.stream, invalid.load);
    auto* value = Following();
    REQUIRE_THROWS(loader.Load(&value));
    REQUIRE(invalid.zone.m_pools.GetTotalAssetCount() == 0u);
    bytes = Fixture();
    bytes.resize(74u);
    Word(bytes, 4u, 0u);
    Context zero(bytes);
    Loader_PhysCollmap zeroLoader(zero.zone, *zero.stream, zero.load);
    value = Following();
    REQUIRE(zeroLoader.Load(&value) != nullptr);
    REQUIRE(value->geoms != nullptr);
    REQUIRE(value->count == 0u);
    REQUIRE(zero.input.position == 74u);
}
