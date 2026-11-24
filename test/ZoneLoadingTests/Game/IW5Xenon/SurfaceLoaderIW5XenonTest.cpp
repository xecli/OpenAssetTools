#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/xmodelsurfs/xmodelsurfs_load_db.h"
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
    class SurfaceInput final : public ILoadingStream
    {
    public:
        explicit SurfaceInput(std::vector<std::uint8_t> bytes)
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
        SurfaceInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Word(std::vector<std::uint8_t>& b, size_t p, std::uint32_t v)
    {
        for (size_t i = 0; i < 4; ++i)
            b[p + i] = static_cast<std::uint8_t>(v >> (24u - 8u * i));
    }

    void Short(std::vector<std::uint8_t>& b, size_t p, std::uint16_t v)
    {
        b[p] = static_cast<std::uint8_t>(v >> 8u);
        b[p + 1u] = static_cast<std::uint8_t>(v);
    }

    XModelSurfs* Following()
    {
        return reinterpret_cast<XModelSurfs*>(std::uintptr_t{0xFFFFFFFFu});
    }

    void Pattern(std::vector<std::uint8_t>& bytes, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
            bytes.push_back(static_cast<std::uint8_t>(i));
    }

    std::vector<std::uint8_t> Fixture(std::uint8_t flags, unsigned triangles = 1)
    {
        std::vector<std::uint8_t> b(166u, 0u);
        Word(b, 0u, 0xFFFFFFFFu);
        Word(b, 4u, 0xFFFFFFFFu);
        Short(b, 8u, 1u);
        b[36] = 's';
        const size_t root = 38u;
        b[root + 1u] = flags;
        Short(b, root + 2u, 2u);
        Short(b, root + 4u, static_cast<std::uint16_t>(triangles));
        for (size_t i = 0; i < 4; ++i)
            Short(b, root + 0x10u + 2u * i, 1u);
        for (auto offset : {0xCu, 0x18u, 0x1Cu, 0x44u})
            Word(b, root + offset, 0xFFFFFFFFu);
        Word(b, root + 0x40u, 1u);
        Pattern(b, 32u);
        const auto stride = flags == 0u ? 32u : flags == 0x20u ? 24u : 20u;
        Pattern(b, stride * 2u);
        auto at = b.size();
        b.resize(at + 12u);
        Word(b, at + 8u, 0xFFFFFFFFu);
        at = b.size();
        b.resize(at + 40u);
        Word(b, at + 0x18u, 2u);
        Word(b, at + 0x1Cu, 1u);
        Word(b, at + 0x20u, 3u);
        Word(b, at + 0x24u, 0xFFFFFFFEu);
        Pattern(b, 32u);
        Pattern(b, 6u);
        Pattern(b, triangles * 6u);
        return b;
    }

    std::vector<std::uint8_t> AliasBody()
    {
        auto b = Fixture(0x30u);
        b.resize(166u);
        Word(b, 38u + 0x18u, 0x30000085u);
        Word(b, 38u + 0x1Cu, 0x300000A5u);
        Word(b, 38u + 0x44u, 0x300000CDu);
        Word(b, 38u + 0xCu, 0x30000131u);
        return b;
    }

    void VerifyBytes(const XModelSurfs& value, const std::vector<std::uint8_t>& bytes)
    {
        size_t p = 0;
        const auto check = [&](const void* actual, size_t size)
        {
            REQUIRE(p <= bytes.size());
            REQUIRE(size <= bytes.size() - p);
            if (size)
            {
                REQUIRE(actual != nullptr);
                REQUIRE(std::memcmp(actual, bytes.data() + p, size) == 0);
            }
            p += size;
        };
        check(value.source, 36u);
        check(value.name, std::strlen(value.name) + 1u);
        if (value.surfaces)
        {
            for (size_t i = 0; i < value.count; ++i)
                check(value.surfaces[i].source, 128u);
            for (size_t i = 0; i < value.count; ++i)
            {
                const auto& s = value.surfaces[i];
                size_t blend = 0;
                for (size_t j = 0; j < 4u; ++j)
                    blend += size_t(s.blendCounts[j]) * (2u * j + 1u);
                if (s.blends)
                    check(s.blends, blend * 2u);
                if (s.vertices)
                    check(s.vertices, size_t(s.vertexCount) * s.vertexStride);
                if (s.rigidLists)
                {
                    for (size_t j = 0; j < s.rigidCount; ++j)
                        check(s.rigidLists[j].source, 12u);
                    for (size_t j = 0; j < s.rigidCount; ++j)
                    {
                        const auto* tree = s.rigidLists[j].tree;
                        if (!tree)
                            continue;
                        check(tree->source, 40u);
                        if (tree->nodes)
                            check(tree->nodes, size_t(tree->nodeCount) * 16u);
                        if (tree->leaves)
                            check(tree->leaves, size_t(tree->leafCount) * 2u);
                    }
                }
                if (s.triangles)
                    check(s.triangles, size_t(s.triangleCount) * 6u);
            }
        }
        REQUIRE(p == bytes.size());
    }
} // namespace

TEST_CASE("IW5 Xenon surfaces preserve all vertex strides and collision payloads", "[iw5][xbox][parser]")
{
    for (const auto flags : {0u, 0x20u, 0x30u})
    {
        const auto bytes = Fixture(static_cast<std::uint8_t>(flags));
        Context c(bytes);
        Loader_XModelSurfs loader(c.zone, *c.stream, c.load);
        auto* asset = Following();
        REQUIRE(loader.Load(&asset) != nullptr);
        REQUIRE(c.input.position == bytes.size());
        VerifyBytes(*asset, bytes);
        const auto expected = flags == 0u ? 352u : flags == 0x20u ? 320u : 304u;
        REQUIRE(asset->surfaces[0].triangles == c.blocks[3]->m_buffer.get() + expected);
        for (size_t cut = 0; cut < bytes.size(); ++cut)
        {
            Context shortInput(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
            Loader_XModelSurfs reader(shortInput.zone, *shortInput.stream, shortInput.load);
            auto* value = Following();
            REQUIRE_THROWS(reader.Load(&value));
            REQUIRE(shortInput.zone.m_pools.GetTotalAssetCount() == 0u);
        }
    }
}

TEST_CASE("IW5 Xenon surface aliases preserve shared arrays and buffer suffixes", "[iw5][xbox][parser]")
{
    auto bytes = Fixture(0x30u, 2u);
    auto second = AliasBody();
    Short(second, 40u, 1u);
    Word(second, 38u + 0x1Cu, 0x300000B9u);
    Word(second, 38u + 0xCu, 0x30000137u);
    bytes.insert(bytes.end(), second.begin(), second.end());
    Context c(bytes);
    Loader_XModelSurfs loader(c.zone, *c.stream, c.load);
    auto* first = Following();
    REQUIRE(loader.Load(&first) != nullptr);
    auto* value = Following();
    REQUIRE(loader.Load(&value) != nullptr);
    REQUIRE(value->surfaces[0].vertices == first->surfaces[0].vertices + 20u);
    REQUIRE(value->surfaces[0].triangles == first->surfaces[0].triangles + 6u);
    REQUIRE(value->surfaces[0].rigidLists == first->surfaces[0].rigidLists);
    REQUIRE(c.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon surface aliases reject incompatible buffer ranges", "[iw5][xbox][parser]")
{
    for (const auto selector : {0x30000085u, 0x300000B9u, 0x300000A6u})
    {
        auto bytes = Fixture(0x30u);
        auto second = AliasBody();
        Word(second, 38u + 0x1Cu, selector);
        bytes.insert(bytes.end(), second.begin(), second.end());
        Context c(bytes);
        Loader_XModelSurfs loader(c.zone, *c.stream, c.load);
        auto* first = Following();
        REQUIRE(loader.Load(&first) != nullptr);
        auto* value = Following();
        REQUIRE_THROWS(loader.Load(&value));
        REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 1u);
    }
}

TEST_CASE("IW5 Xenon surfaces retain shared collision trees", "[iw5][xbox][parser]")
{
    auto bytes = Fixture(0x30u);
    auto second = AliasBody();
    Word(second, 38u + 0x44u, 0xFFFFFFFFu);
    second.resize(178u);
    Word(second, 174u, 0x300000D9u);
    bytes.insert(bytes.end(), second.begin(), second.end());
    Context c(bytes);
    Loader_XModelSurfs loader(c.zone, *c.stream, c.load);
    auto* first = Following();
    REQUIRE(loader.Load(&first) != nullptr);
    auto* next = Following();
    REQUIRE(loader.Load(&next) != nullptr);
    REQUIRE(next->surfaces[0].rigidLists != first->surfaces[0].rigidLists);
    REQUIRE(next->surfaces[0].rigidLists[0].tree == first->surfaces[0].rigidLists[0].tree);
    REQUIRE(c.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon surfaces handle null zero-count and malformed roots", "[iw5][xbox][parser]")
{
    Context empty({});
    Loader_XModelSurfs emptyLoader(empty.zone, *empty.stream, empty.load);
    XModelSurfs* value = nullptr;
    REQUIRE(emptyLoader.Load(&value) == nullptr);
    auto bytes = Fixture(0x30u);
    bytes.resize(38u);
    Short(bytes, 8u, 0u);
    Context zero(bytes);
    Loader_XModelSurfs zeroLoader(zero.zone, *zero.stream, zero.load);
    value = Following();
    REQUIRE(zeroLoader.Load(&value) != nullptr);
    REQUIRE(value->count == 0u);
    REQUIRE(value->surfaces != nullptr);
    REQUIRE(zero.input.position == bytes.size());
    for (const auto at : {0u, 38u + 0x10u, 38u + 0x40u})
    {
        bytes = Fixture(0x30u);
        Word(bytes, at, at == 0u ? 0u : 0xFFFFFFFFu);
        Context c(bytes);
        Loader_XModelSurfs loader(c.zone, *c.stream, c.load);
        value = Following();
        REQUIRE_THROWS(loader.Load(&value));
        REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon surfaces keep INSERT metadata across duplicate names", "[iw5][xbox][parser]")
{
    auto bytes = Fixture(0x30u);
    const auto next = bytes;
    bytes.insert(bytes.end(), next.begin(), next.end());
    Context c(bytes);
    Loader_XModelSurfs loader(c.zone, *c.stream, c.load);
    auto* first = reinterpret_cast<XModelSurfs*>(std::uintptr_t{0xFFFFFFFEu});
    auto* info = loader.Load(&first);
    REQUIRE(info != nullptr);
    auto* second = Following();
    REQUIRE(loader.Load(&second) != nullptr);
    REQUIRE(first != second);
    auto* alias = reinterpret_cast<XModelSurfs*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == info);
    REQUIRE(alias == first);
    REQUIRE(c.input.position == bytes.size());
}
