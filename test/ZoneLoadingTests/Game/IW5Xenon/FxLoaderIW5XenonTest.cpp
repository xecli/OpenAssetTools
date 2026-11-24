#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/fx/fx_load_db.h"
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
    class FxInput final : public ILoadingStream
    {
    public:
        explicit FxInput(std::vector<std::uint8_t> bytes)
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
        FxInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Word(std::vector<std::uint8_t>& b, size_t p, std::uint32_t v)
    {
        for (size_t i = 0; i < 4; ++i)
            b[p + i] = static_cast<std::uint8_t>(v >> (24u - 8u * i));
    }

    FxEffectDef* Following()
    {
        return reinterpret_cast<FxEffectDef*>(std::uintptr_t{0xFFFFFFFFu});
    }

    void Pattern(std::vector<std::uint8_t>& b, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
            b.push_back(static_cast<std::uint8_t>(i));
    }

    void Named(std::vector<std::uint8_t>& b, size_t size, char name)
    {
        auto at = b.size();
        b.resize(at + size);
        Word(b, at, 0xFFFFFFFFu);
        b.push_back(name);
        b.push_back(0);
    }

    std::vector<std::uint8_t> Fixture(unsigned kind, unsigned count, bool array)
    {
        std::vector<std::uint8_t> b;
        Named(b, 52, 'f');
        Word(b, 0x10, 1);
        Word(b, 0x30, 1);
        const auto root = b.size();
        b.resize(root + 256u);
        b[root + 0xB0] = static_cast<std::uint8_t>(kind);
        b[root + 0xB1] = static_cast<std::uint8_t>(count);
        b[root + 0xB2] = 1;
        b[root + 0xB3] = 1;
        Word(b, root + 0xB4, 1);
        Word(b, root + 0xB8, 0xFFFFFFFEu);
        Word(b, root + 0xF4, 1);
        for (auto offset : {0xD8u, 0xDCu, 0xE0u})
            Word(b, root + offset, 0xFFFFFFFFu);
        Pattern(b, 192);
        Pattern(b, 96);
        const bool inlineVisual = kind != 11u && count <= 1u;
        const auto slots = inlineVisual ? 1u : array ? count * (kind == 11u ? 2u : 1u) : 0u;
        Word(b, root + 0xBC, inlineVisual ? 0xFFFFFFFFu : array ? 1u : 0u);
        if (!inlineVisual && array)
        {
            const auto at = b.size();
            b.resize(at + slots * 4u);
            for (size_t i = 0; i < slots; ++i)
                Word(b, at + i * 4u, 0xFFFFFFFFu);
        }
        for (unsigned i = 0; i < slots; ++i)
        {
            if (kind == 8u)
                continue;
            if (kind == 10u || kind == 12u)
            {
                b.push_back('v');
                b.push_back(0);
            }
            else
                Named(b, kind == 7u ? 292u : kind == 9u ? 24u : 88u, static_cast<char>('a' + i));
        }
        for (unsigned i = 0; i < 3; ++i)
        {
            b.push_back('f');
            b.push_back(0);
        }
        if (kind == 3u)
        {
            const auto at = b.size();
            b.resize(at + 36u);
            Word(b, at + 0x14, 2);
            Word(b, at + 0x18, 1);
            Word(b, at + 0x1C, 3);
            Word(b, at + 0x20, 0xFFFFFFFEu);
            Pattern(b, 40);
            Pattern(b, 6);
        }
        else
            Pattern(b, kind == 6u ? 52u : kind == 9u ? 24u : 1u);
        return b;
    }
} // namespace

TEST_CASE("IW5 Xenon FX covers visual dispatch names and extended branches", "[iw5][xbox][parser]")
{
    for (unsigned kind = 0; kind < 13; ++kind)
        for (unsigned count = 0; count < 3; ++count)
            for (bool array : {false, true})
            {
                INFO(kind);
                INFO(count);
                INFO(array);
                const auto bytes = Fixture(kind, count, array);
                Context c(bytes);
                Loader_FxEffectDef loader(c.zone, *c.stream, c.load);
                auto* asset = Following();
                auto* info = loader.Load(&asset);
                REQUIRE(info != nullptr);
                REQUIRE(c.input.position == bytes.size());
                REQUIRE(asset->elementCount == 1u);
                REQUIRE(std::memcmp(StoredBytes(asset->source), bytes.data(), 52u) == 0);
                const auto& e = asset->elements[0];
                REQUIRE(std::memcmp(StoredBytes(e.source), bytes.data() + 54u, 256u) == 0);
                REQUIRE(std::memcmp(e.velocity, bytes.data() + 310u, 192u) == 0);
                REQUIRE(std::memcmp(e.states, bytes.data() + 502u, 96u) == 0);
                REQUIRE(e.visualSlots == (kind != 11u && count <= 1u ? 1u : array ? count * (kind == 11u ? 2u : 1u) : 0u));
                for (size_t i = 0; i < e.visualSlots; ++i)
                {
                    const auto& v = e.visuals[i];
                    if (kind == 7u)
                        REQUIRE(v.model != nullptr);
                    else if (kind == 9u)
                        REQUIRE(v.light != nullptr);
                    else if (kind == 10u || kind == 12u)
                        REQUIRE(std::string(v.name) == "v");
                    else if (kind != 8u)
                        REQUIRE(v.material != nullptr);
                }
                for (const auto* name : e.effectNames)
                    REQUIRE(std::string(name) == "f");
                REQUIRE(info->m_indirect_asset_references.size() == ((kind == 10u || kind == 12u) && e.visualSlots ? 2u : 1u));
                if (kind == 3u)
                {
                    REQUIRE(e.trail != nullptr);
                    REQUIRE(e.trail->vertexCount == 2u);
                    REQUIRE(e.trail->indexCount == 3u);
                    REQUIRE(std::memcmp(e.trail->indices, bytes.data() + bytes.size() - 6u, 6u) == 0);
                }
                else
                {
                    REQUIRE(e.extendedSize == (kind == 6u ? 52u : kind == 9u ? 24u : 1u));
                    REQUIRE(std::memcmp(e.extended, bytes.data() + bytes.size() - e.extendedSize, e.extendedSize) == 0);
                }
            }
}

TEST_CASE("IW5 Xenon FX rejects every truncated branch graph", "[iw5][xbox][parser]")
{
    for (unsigned kind = 0; kind < 13; ++kind)
    {
        const auto bytes = Fixture(kind, 2, true);
        for (size_t cut = 0; cut < bytes.size(); ++cut)
        {
            INFO(kind);
            INFO(cut);
            Context c(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
            Loader_FxEffectDef loader(c.zone, *c.stream, c.load);
            auto* asset = Following();
            REQUIRE_THROWS(loader.Load(&asset));
            REQUIRE(c.zone.m_pools.GetAsset(ASSET_TYPE_FX, "f") == nullptr);
        }
    }
}

TEST_CASE("IW5 Xenon FX rejects invalid roots and retains empty and INSERT identities", "[iw5][xbox][parser]")
{
    Context empty({});
    Loader_FxEffectDef emptyLoader(empty.zone, *empty.stream, empty.load);
    FxEffectDef* asset = nullptr;
    REQUIRE(emptyLoader.Load(&asset) == nullptr);
    for (unsigned kind = 0; kind < 3; ++kind)
    {
        auto b = Fixture(0, 1, true);
        if (kind == 0)
            Word(b, 0, 0);
        else if (kind == 1)
            Word(b, 0x10, 0xFFFFFFFFu);
        else
        {
            Word(b, 0x10, 0x7FFFFFFFu);
            Word(b, 0x14, 1);
        }
        Context c(b);
        Loader_FxEffectDef loader(c.zone, *c.stream, c.load);
        asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    std::vector<std::uint8_t> b;
    Named(b, 52, 'z');
    Word(b, 0x30, 1);
    auto second = b;
    b.insert(b.end(), second.begin(), second.end());
    Context c(b);
    Loader_FxEffectDef loader(c.zone, *c.stream, c.load);
    asset = reinterpret_cast<FxEffectDef*>(std::uintptr_t{0xFFFFFFFEu});
    auto* info = loader.Load(&asset);
    REQUIRE(info != nullptr);
    REQUIRE(asset->elementCount == 0u);
    REQUIRE(asset->elements != nullptr);
    auto* next = Following();
    REQUIRE(loader.Load(&next) != nullptr);
    REQUIRE(next != asset);
    auto* alias = reinterpret_cast<FxEffectDef*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == info);
    REQUIRE(alias == asset);
    REQUIRE(c.input.position == b.size());
}
