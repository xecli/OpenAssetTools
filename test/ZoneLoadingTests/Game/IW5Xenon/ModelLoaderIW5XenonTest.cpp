#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/xmodel/xmodel_load_db.h"
#include "Loading/ILoadingStream.h"
#include "StoredValuesIW5Xenon.h"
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
    class ModelInput final : public ILoadingStream
    {
    public:
        explicit ModelInput(std::vector<std::uint8_t> bytes)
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
        ModelInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Word(std::vector<std::uint8_t>& b, size_t p, std::uint32_t v)
    {
        for (size_t i = 0; i < 4; ++i)
            b[p + i] = static_cast<std::uint8_t>(v >> (24u - 8u * i));
    }

    XModel* Following()
    {
        return reinterpret_cast<XModel*>(std::uintptr_t{0xFFFFFFFFu});
    }

    void Pattern(std::vector<std::uint8_t>& b, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
            b.push_back(static_cast<std::uint8_t>(i));
    }

    void Named(std::vector<std::uint8_t>& b, size_t rootSize, char name)
    {
        auto p = b.size();
        b.resize(p + rootSize);
        Word(b, p, 0xFFFFFFFFu);
        b.push_back(name);
        b.push_back(0);
    }

    std::vector<std::uint8_t> Fixture()
    {
        std::vector<std::uint8_t> b(292u, 0u);
        Word(b, 0, 0xFFFFFFFFu);
        b[4] = 2;
        b[5] = 1;
        b[6] = 1;
        for (size_t o = 0x24; o <= 0x3C; o += 4)
            Word(b, o, 0xFFFFFFFFu);
        for (size_t i = 0; i < 4; ++i)
            Word(b, 0x48 + i * 40, 0xFFFFFFFFu);
        for (auto o : {0xE4u, 0xF0u, 0x110u, 0x118u, 0x11Cu})
            Word(b, o, 0xFFFFFFFFu);
        Word(b, 0xE8, 1);
        b.push_back('m');
        b.push_back(0);
        b.insert(b.end(), {0x12, 0x34, 0x56, 0x78});
        for (auto n : {1u, 8u, 12u, 2u, 64u})
            Pattern(b, n);
        auto p = b.size();
        b.resize(p + 4);
        Word(b, p, 0xFFFFFFFFu);
        Named(b, 88, 'a');
        for (unsigned i = 0; i < 4; ++i)
            Named(b, 36, static_cast<char>('b' + i));
        Pattern(b, 36);
        Pattern(b, 56);
        Pattern(b, 2);
        Named(b, 68, 'p');
        Named(b, 72, 'c');
        return b;
    }
} // namespace

TEST_CASE("IW5 Xenon model connects all inline dependencies and retains source data", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    REQUIRE(bytes.size() == 869u);
    Context c(bytes);
    Loader_XModel loader(c.zone, *c.stream, c.load);
    auto* model = Following();
    auto* info = loader.Load(&model);
    REQUIRE(info != nullptr);
    REQUIRE(c.input.position == bytes.size());
    REQUIRE(stored_values::XModelMatchesStored(*model, bytes.data()));
    REQUIRE(model->boneCount == 2u);
    REQUIRE(model->rootBoneCount == 1u);
    REQUIRE(model->BoneName(0) == 0x1234u);
    REQUIRE(model->BoneName(1) == 0x5678u);
    size_t at = 294u;
    const size_t sizes[] = {4, 1, 8, 12, 2, 64};
    for (size_t i = 0; i < 6; ++i)
    {
        REQUIRE(std::memcmp(model->boneData[i], bytes.data() + at, sizes[i]) == 0);
        at += sizes[i];
    }
    REQUIRE(std::string(model->materials[0]->name) == "a");
    for (size_t i = 0; i < 4; ++i)
        REQUIRE(std::string(model->lodInfo[i].modelSurfs->name) == std::string(1, static_cast<char>('b' + i)));
    REQUIRE(std::memcmp(model->collisionSurfaces, bytes.data() + 631u, 36u) == 0);
    REQUIRE(std::memcmp(model->boneInfo, bytes.data() + 667u, 56u) == 0);
    REQUIRE(std::memcmp(model->surfaceInfo, bytes.data() + 723u, 2u) == 0);
    REQUIRE(std::string(model->physPreset->name) == "p");
    REQUIRE(std::string(model->physCollmap->name) == "c");
    REQUIRE(c.zone.m_pools.GetTotalAssetCount() == 8u);
    REQUIRE(info->m_dependencies.size() == 7u);
    REQUIRE(info->m_used_script_strings.size() == 2u);
}

TEST_CASE("IW5 Xenon model rejects every incomplete dependency graph", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    for (size_t cut = 0; cut < bytes.size(); ++cut)
    {
        INFO(cut);
        Context c(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
        Loader_XModel loader(c.zone, *c.stream, c.load);
        auto* model = Following();
        REQUIRE_THROWS(loader.Load(&model));
        REQUIRE(c.zone.m_pools.GetAsset(ASSET_TYPE_XMODEL, "m") == nullptr);
    }
}

TEST_CASE("IW5 Xenon model checks bone counts and supports empty roots", "[iw5][xbox][parser]")
{
    Context c({});
    Loader_XModel loader(c.zone, *c.stream, c.load);
    XModel* model = nullptr;
    REQUIRE(loader.Load(&model) == nullptr);
    for (unsigned kind = 0; kind < 3; ++kind)
    {
        auto bytes = Fixture();
        if (kind == 0)
            Word(bytes, 0, 0);
        else if (kind == 1)
            bytes[5] = 3;
        else
            Word(bytes, 0xE8, 0xFFFFFFFFu);
        Context bad(bytes);
        Loader_XModel reader(bad.zone, *bad.stream, bad.load);
        model = Following();
        REQUIRE_THROWS(reader.Load(&model));
        REQUIRE(bad.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    std::vector<std::uint8_t> bytes;
    Named(bytes, 292, 'z');
    Context zero(bytes);
    Loader_XModel reader(zero.zone, *zero.stream, zero.load);
    model = Following();
    REQUIRE(reader.Load(&model) != nullptr);
    REQUIRE(zero.input.position == bytes.size());
    REQUIRE(model->boneCount == 0u);
}

TEST_CASE("IW5 Xenon model shared bone buffers preserve identity and reject bad extents", "[iw5][xbox][parser]")
{
    for (unsigned kind = 0; kind < 3; ++kind)
    {
        auto bytes = Fixture();
        std::vector<std::uint8_t> next;
        Named(next, 292, 'n');
        next[4] = kind == 1 ? 3 : 2;
        Word(next, 0x24, kind == 2 ? 0x30000004u : 0x30000003u);
        bytes.insert(bytes.end(), next.begin(), next.end());
        Context c(bytes);
        Loader_XModel loader(c.zone, *c.stream, c.load);
        auto* first = Following();
        REQUIRE(loader.Load(&first) != nullptr);
        auto* second = Following();
        if (kind)
            REQUIRE_THROWS(loader.Load(&second));
        else
        {
            REQUIRE(loader.Load(&second) != nullptr);
            REQUIRE(first->boneData[0] == second->boneData[0]);
            REQUIRE(second->BoneName(1) == 0x5678u);
            REQUIRE(c.input.position == bytes.size());
        }
    }
}

TEST_CASE("IW5 Xenon model INSERT aliases retain exact metadata with duplicate names", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> bytes;
    Named(bytes, 292, 'z');
    const auto second = bytes;
    bytes.insert(bytes.end(), second.begin(), second.end());
    Context c(bytes);
    Loader_XModel loader(c.zone, *c.stream, c.load);
    auto* first = reinterpret_cast<XModel*>(std::uintptr_t{0xFFFFFFFEu});
    auto* info = loader.Load(&first);
    REQUIRE(info != nullptr);
    auto* next = Following();
    REQUIRE(loader.Load(&next) != nullptr);
    REQUIRE(next != first);
    auto* alias = reinterpret_cast<XModel*>(std::uintptr_t{0x30000001u});
    REQUIRE(loader.Load(&alias) == info);
    REQUIRE(alias == first);
    REQUIRE(c.input.position == bytes.size());
}
