#include "Cryptography.h"
#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/lightdef/lightdef_load_db.h"
#include "Loading/Exception/BlockOverflowException.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class LightInput final : public ILoadingStream
    {
    public:
        explicit LightInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* dst, size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("LightDef fixture exhausted");
            std::memcpy(dst, data.data() + position, count);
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

    struct LightContext
    {
        explicit LightContext(std::vector<std::uint8_t> bytes, size_t tempSize = 1024u)
            : zone("light_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("light", i, type);
                block->Alloc(i == XFILE_BLOCK_TEMP ? tempSize : 16384u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        LightInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Be32(std::vector<std::uint8_t>& data, size_t offset, std::uint32_t value)
    {
        for (size_t i = 0u; i < 4u; ++i)
            data[offset + i] = static_cast<std::uint8_t>(value >> (24u - i * 8u));
    }

    std::vector<std::uint8_t> Root(std::uint32_t attenuation = 0u, std::uint32_t cucoloris = 0u)
    {
        std::vector<std::uint8_t> bytes(24u, 0u);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        Be32(bytes, 4u, attenuation);
        Be32(bytes, 8u, 0x01020304u);
        Be32(bytes, 12u, cucoloris);
        Be32(bytes, 16u, 0xA1B2C3D4u);
        Be32(bytes, 20u, 0xFEDCBA98u);
        bytes.insert(bytes.end(), {'s', 'u', 'n', 0});
        return bytes;
    }

    void AppendImage(std::vector<std::uint8_t>& bytes, char name, size_t pixelBytes)
    {
        const auto start = bytes.size();
        bytes.resize(start + 112u, 0u);
        Be32(bytes, start + 0x3Cu, static_cast<std::uint32_t>(pixelBytes));
        Be32(bytes, start + 0x48u, pixelBytes ? 1u : 0u);
        Be32(bytes, start + 0x6Cu, 0xFFFFFFFFu);
        bytes.push_back(static_cast<std::uint8_t>(name));
        bytes.push_back(0u);
        for (size_t i = 0; i < pixelBytes; ++i)
            bytes.push_back(static_cast<std::uint8_t>(i + 0xA0u));
    }

    LightDef* Following()
    {
        return reinterpret_cast<LightDef*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    }
} // namespace

TEST_CASE("IW5 Xenon LightDef reads both Image slots without source alignment padding", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu, 0xFFFFFFFFu);
    AppendImage(bytes, 'a', 5u);
    AppendImage(bytes, 'b', 3u);
    LightContext context(bytes);
    Loader_LightDef loader(context.zone, *context.stream, context.load);
    auto* light = Following();
    const auto* info = loader.Load(&light);
    REQUIRE(info != nullptr);
    REQUIRE(context.source.position == 264u);
    REQUIRE(light->word14 == 0xFEDCBA98u);
    REQUIRE(std::memcmp(light->opaque08, bytes.data() + 8u, 4u) == 0);
    REQUIRE(std::memcmp(light->opaque10, bytes.data() + 16u, 4u) == 0);
    REQUIRE(std::string(light->attenuation->name) == "a");
    REQUIRE(std::string(light->cucoloris->name) == "b");
    REQUIRE(light->attenuation->pixels == context.blocks[XFILE_BLOCK_PHYSICAL]->m_buffer.get());
    REQUIRE(light->cucoloris->pixels == context.blocks[XFILE_BLOCK_PHYSICAL]->m_buffer.get() + 4096u);
    REQUIRE(std::memcmp(light->attenuation->pixels, bytes.data() + 142u, 5u) == 0);
    REQUIRE(std::memcmp(light->cucoloris->pixels, bytes.data() + 261u, 3u) == 0);
    REQUIRE(info->m_dependencies.size() == 2u);
    REQUIRE(info->m_dependencies[0]->m_ptr == light->attenuation);
    REQUIRE(info->m_dependencies[1]->m_ptr == light->cucoloris);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 3u);
}

TEST_CASE("IW5 Xenon LightDef shares Image aliases and deduplicates their dependency", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFEu, 0x30000005u);
    AppendImage(bytes, 'a', 0u);
    LightContext context(bytes);
    Loader_LightDef loader(context.zone, *context.stream, context.load);
    auto* light = Following();
    const auto* info = loader.Load(&light);
    REQUIRE(info != nullptr);
    REQUIRE(light->attenuation == light->cucoloris);
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0]->m_ptr == light->attenuation);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon LightDef preserves exact INSERT alias metadata with duplicate names", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    auto secondBytes = Root();
    Be32(secondBytes, 20u, 3u);
    bytes.insert(bytes.end(), secondBytes.begin(), secondBytes.end());
    LightContext context(bytes);
    Loader_LightDef loader(context.zone, *context.stream, context.load);
    auto* first = reinterpret_cast<LightDef*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    const auto* firstInfo = loader.Load(&first);
    auto* second = Following();
    const auto* secondInfo = loader.Load(&second);
    REQUIRE(firstInfo != secondInfo);
    REQUIRE(first != second);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_LIGHT_DEF, "sun") == secondInfo);
    auto* alias = reinterpret_cast<LightDef*>(static_cast<std::uintptr_t>(0x30000001u));
    const auto* aliasInfo = loader.Load(&alias);
    REQUIRE(alias == first);
    REQUIRE(aliasInfo == firstInfo);
    REQUIRE(alias->word14 == 0xFEDCBA98u);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon LightDef rejects incomplete input and destination overflow", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu);
    AppendImage(bytes, 'a', 5u);
    for (size_t size : {23u, 27u, 139u, 141u, 146u})
    {
        INFO(size);
        LightContext context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + size));
        Loader_LightDef loader(context.zone, *context.stream, context.load);
        auto* light = Following();
        REQUIRE_THROWS_AS(loader.Load(&light), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    LightContext context(Root(), 23u);
    Loader_LightDef loader(context.zone, *context.stream, context.load);
    auto* light = Following();
    REQUIRE_THROWS_AS(loader.Load(&light), BlockOverflowException);
    REQUIRE(context.source.position == 0u);
}

TEST_CASE("IW5 Xenon LightDef null pointers and dispatch retain the asset contract", "[iw5][xbox][parser]")
{
    SECTION("null asset consumes nothing")
    {
        LightContext context({});
        Loader_LightDef loader(context.zone, *context.stream, context.load);
        LightDef* light = nullptr;
        REQUIRE(loader.Load(&light) == nullptr);
        REQUIRE(context.source.position == 0u);
    }
    SECTION("null name is rejected")
    {
        auto bytes = Root();
        Be32(bytes, 0u, 0u);
        LightContext context(bytes);
        Loader_LightDef loader(context.zone, *context.stream, context.load);
        auto* light = Following();
        REQUIRE_THROWS_AS(loader.Load(&light), InvalidAssetLengthException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    SECTION("asset table dispatch handles ID20")
    {
        std::vector<std::uint8_t> bytes(24u, 0u);
        Be32(bytes, 8u, 1u);
        Be32(bytes, 12u, 0xFFFFFFFFu);
        Be32(bytes, 16u, 20u);
        Be32(bytes, 20u, 0xFFFFFFFFu);
        const auto light = Root();
        bytes.insert(bytes.end(), light.begin(), light.end());
        LightContext context(bytes);
        ContentLoader loader(context.zone, *context.stream, context.load);
        REQUIRE_NOTHROW(loader.Load());
        REQUIRE(context.source.position == bytes.size());
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
        REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_LIGHT_DEF, "sun") != nullptr);
    }
}
