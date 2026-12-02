#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/fxworld/fxworld_load_db.h"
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

    FxWorld* Following()
    {
        return reinterpret_cast<FxWorld*>(std::uintptr_t{0xFFFFFFFFu});
    }

    std::vector<std::uint8_t> Fixture(std::uint32_t selector)
    {
        std::vector<std::uint8_t> b(162u, 0);
        Word(b, 0, 0xFFFFFFFFu);
        b[116] = 'w';
        Word(b, 12, 1);
        Word(b, 16, 5);
        Word(b, 20, 1);
        Word(b, 24, 1);
        Word(b, 28, 2);
        Word(b, 40, 3);
        Word(b, 48, 1);
        for (size_t at = 52; at <= 100; at += 4)
            Word(b, at, selector);
        // One 44-byte definition with null dependencies, followed by all initial payloads.
        b[118] = 0xA5;
        for (size_t i = 0; i < 58; ++i)
            b.push_back(static_cast<std::uint8_t>(i + 1));
        return b;
    }
} // namespace

TEST_CASE("IW5 Xenon FxWorld runtime buffers reserve without reading source", "[iw5][xbox][parser]")
{
    const size_t lengths[9] = {160, 160, 180, 12, 4, 8, 16, 60, 32};
    for (auto selector : {1u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x30000001u})
    {
        auto b = Fixture(selector);
        Context c(b);
        Loader_FxWorld loader(c.zone, *c.stream, c.load);
        auto* world = Following();
        REQUIRE(loader.Load(&world) != nullptr);
        REQUIRE(c.input.position == b.size());
        REQUIRE(std::memcmp(StoredBytes(world->source), b.data(), 116u) == 0);
        REQUIRE(world->definitionCount == 1u);
        REQUIRE(std::memcmp(StoredBytes(world->definitions[0].source), b.data() + 118u, 44u) == 0);
        REQUIRE(world->definitions[0].physics == nullptr);
        REQUIRE(world->definitions[0].material == nullptr);
        size_t offset = 0;
        for (size_t i = 0; i < 9; ++i)
        {
            const size_t alignment = i == 6 || i == 8 ? 16u : 4u;
            offset = (offset + alignment - 1u) & ~(alignment - 1u);
            REQUIRE(world->runtime[i].size == lengths[i]);
            REQUIRE(world->runtime[i].data == c.blocks[2]->m_buffer.get() + offset);
            REQUIRE(std::all_of(world->runtime[i].data,
                                world->runtime[i].data + lengths[i],
                                [](auto byte)
                                {
                                    return byte == 0;
                                }));
            offset += lengths[i];
        }
        size_t source = 162;
        for (size_t i = 0; i < 3; ++i)
        {
            const size_t length = i == 0 ? 2u : i == 1 ? 52u : 4u;
            REQUIRE(world->initial[i].size == length);
            REQUIRE(std::memcmp(world->initial[i].data, b.data() + source, length) == 0);
            source += length;
        }
        for (size_t cut = 0; cut < b.size(); ++cut)
        {
            Context shortInput(std::vector<std::uint8_t>(b.begin(), b.begin() + cut));
            Loader_FxWorld reader(shortInput.zone, *shortInput.stream, shortInput.load);
            auto* asset = Following();
            REQUIRE_THROWS(reader.Load(&asset));
            REQUIRE(shortInput.zone.m_pools.GetTotalAssetCount() == 0u);
        }
    }
}

TEST_CASE("IW5 Xenon FxWorld rejects overflowing and out-of-block runtime extents", "[iw5][xbox][parser]")
{
    for (const auto count : {0xFFFFFFFFu, 0x40000000u, 10000u})
    {
        auto b = Fixture(1u);
        Word(b, 16, count);
        Context c(b);
        Loader_FxWorld loader(c.zone, *c.stream, c.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    Context c({});
    Loader_FxWorld loader(c.zone, *c.stream, c.load);
    FxWorld* asset = nullptr;
    REQUIRE(loader.Load(&asset) == nullptr);
    REQUIRE(c.input.position == 0u);
}

TEST_CASE("IW5 Xenon FxWorld resolves ordered glass dependencies", "[iw5][xbox][parser]")
{
    auto b = Fixture(1u);
    b.resize(162u);
    for (const auto field : {0x20u, 0x18u, 0x1Cu})
        Word(b, 118u + field, 0xFFFFFFFFu);
    for (unsigned i = 0; i < 3; ++i)
    {
        const auto at = b.size();
        b.resize(at + (i == 0 ? 68u : 88u), 0);
        Word(b, at, 0xFFFFFFFFu);
        b.push_back(static_cast<std::uint8_t>('a' + i));
        b.push_back(0);
    }
    b.resize(b.size() + 58u, 0);
    Context c(b);
    Loader_FxWorld loader(c.zone, *c.stream, c.load);
    auto* world = Following();
    auto* info = loader.Load(&world);
    REQUIRE(info != nullptr);
    REQUIRE(info->m_dependencies.size() == 3u);
    REQUIRE(c.input.position == b.size());
    REQUIRE(std::string(world->definitions[0].physics->name) == "a");
    REQUIRE(std::string(world->definitions[0].material->name) == "b");
    REQUIRE(std::string(world->definitions[0].shatteredMaterial->name) == "c");
    REQUIRE(info->m_dependencies[0]->m_ptr == world->definitions[0].physics);
    REQUIRE(info->m_dependencies[1]->m_ptr == world->definitions[0].material);
    REQUIRE(info->m_dependencies[2]->m_ptr == world->definitions[0].shatteredMaterial);
    for (size_t cut = 0; cut < b.size(); ++cut)
    {
        Context truncated(std::vector<std::uint8_t>(b.begin(), b.begin() + cut));
        Loader_FxWorld reader(truncated.zone, *truncated.stream, truncated.load);
        auto* asset = Following();
        REQUIRE_THROWS(reader.Load(&asset));
        REQUIRE(truncated.zone.m_pools.GetAsset(ASSET_TYPE_FXWORLD, "w") == nullptr);
    }
}

TEST_CASE("IW5 Xenon FxWorld INSERT preserves duplicate-name identity", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> b(118u, 0);
    Word(b, 0, 0xFFFFFFFFu);
    b[116] = 'w';
    const auto second = b;
    b.insert(b.end(), second.begin(), second.end());
    Context c(b);
    Loader_FxWorld loader(c.zone, *c.stream, c.load);
    auto* first = reinterpret_cast<FxWorld*>(std::uintptr_t{0xFFFFFFFEu});
    auto* info = loader.Load(&first);
    REQUIRE(info != nullptr);
    auto* next = Following();
    REQUIRE(loader.Load(&next) != nullptr);
    REQUIRE(first != next);
    auto* alias = reinterpret_cast<FxWorld*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == info);
    REQUIRE(alias == first);
    REQUIRE(c.input.position == b.size());
    for (const auto& buffer : first->runtime)
    {
        REQUIRE(buffer.data == nullptr);
        REQUIRE(buffer.size == 0u);
    }
    for (const auto& buffer : first->initial)
    {
        REQUIRE(buffer.data == nullptr);
        REQUIRE(buffer.size == 0u);
    }
}

TEST_CASE("IW5 Xenon FxWorld resolves a glass physics alias to an earlier definition on every host", "[iw5][xbox][parser]")
{
    // Two definitions; the second physPreset is an alias of the first one's slot. The definition
    // roots are copied out of the block, so the alias must resolve through the pointer lookup on
    // 32-bit hosts too (the block still holds the wire selector there).
    std::vector<std::uint8_t> b(116u, 0);
    Word(b, 0, 0xFFFFFFFFu);
    Word(b, 12, 2);
    Word(b, 52, 0xFFFFFFFFu);
    b.push_back('w');
    b.push_back(0);
    // VIRTUAL block: "w" at 0, the definition roots aligned to 4, so definition 0 physPreset is at 0x24.
    const auto roots = b.size();
    b.resize(roots + 2u * 44u, 0);
    Word(b, roots + 0x20u, 0xFFFFFFFFu);
    Word(b, roots + 44u + 0x20u, 0x30000024u + 1u);
    const auto preset = b.size();
    b.resize(preset + 68u, 0);
    Word(b, preset, 0xFFFFFFFFu);
    b.push_back('a');
    b.push_back(0);
    Context c(b);
    Loader_FxWorld loader(c.zone, *c.stream, c.load);
    auto* world = Following();
    auto* info = loader.Load(&world);
    REQUIRE(info != nullptr);
    REQUIRE(c.input.position == b.size());
    REQUIRE(world->definitionCount == 2u);
    REQUIRE(world->definitions[0].physics != nullptr);
    REQUIRE(std::string(world->definitions[0].physics->name) == "a");
    REQUIRE(world->definitions[1].physics == world->definitions[0].physics);
    REQUIRE(info->m_dependencies.size() == 1u);
}
