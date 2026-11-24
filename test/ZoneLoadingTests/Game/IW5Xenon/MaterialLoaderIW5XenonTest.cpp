#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Loading/Exception/BlockOverflowException.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/ILoadingStream.h"
#include "StoredValuesIW5Xenon.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <stdexcept>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class MaterialInput final : public ILoadingStream
    {
    public:
        explicit MaterialInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* dst, size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("material fixture exhausted");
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

    struct MaterialContext
    {
        explicit MaterialContext(std::vector<std::uint8_t> bytes, size_t tempBytes = 65536u)
            : zone("material_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("material", i, type);
                block->Alloc(i == XFILE_BLOCK_TEMP ? tempBytes : 65536u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        MaterialInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Be32(std::vector<std::uint8_t>& bytes, size_t at, std::uint32_t value)
    {
        for (size_t i = 0; i < 4u; ++i)
            bytes[at + i] = static_cast<std::uint8_t>(value >> (24u - i * 8u));
    }

    std::vector<std::uint8_t> Root()
    {
        std::vector<std::uint8_t> bytes(88u, 0u);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        for (size_t i = 4u; i < 0x3Du; ++i)
            bytes[i] = static_cast<std::uint8_t>(i);
        bytes[0x40] = 0xA1u;
        bytes[0x41] = 0xB2u;
        bytes[0x42] = 0xC3u;
        bytes.insert(bytes.end(), {'m', 'a', 't', 0});
        return bytes;
    }

    Material* Load(MaterialContext& context)
    {
        auto* material = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_Material loader(context.zone, *context.stream, context.load);
        REQUIRE(loader.Load(&material) != nullptr);
        return material;
    }

    std::vector<std::uint8_t> WaterBytes()
    {
        auto bytes = Root();
        bytes[0x3D] = 1u;
        Be32(bytes, 0x48u, 0xFFFFFFFFu);
        const auto tex = bytes.size();
        bytes.resize(tex + 12u, 0u);
        bytes[tex + 7u] = 11u;
        Be32(bytes, tex + 8u, 0xFFFFFFFFu);
        const auto water = bytes.size();
        bytes.resize(water + 72u, 0u);
        Be32(bytes, water, 0x12345678u);
        Be32(bytes, water + 4u, 1u);
        Be32(bytes, water + 8u, 0xFFFFFFFFu);
        Be32(bytes, water + 12u, 0x30000077u);
        Be32(bytes, water + 16u, 2u);
        Be32(bytes, water + 20u, 3u);
        for (size_t i = 24u; i < 68u; ++i)
            bytes[water + i] = static_cast<std::uint8_t>(i);
        for (size_t i = 0u; i < 72u; ++i)
            bytes.push_back(static_cast<std::uint8_t>(i + 1u));
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Xenon Material keeps opaque bytes and nonzero counts with null arrays", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    bytes[0x3D] = 3u;
    bytes[0x3E] = 5u;
    bytes[0x3F] = 7u;
    bytes[0x43] = 9u;
    MaterialContext context(bytes);
    const auto* material = Load(context);
    REQUIRE(std::string(material->name) == "mat");
    REQUIRE(std::memcmp(stored_values::FromMaterial(*material).data() + 4u, bytes.data() + 4u, 57u) == 0);
    REQUIRE(std::memcmp(stored_values::FromMaterial(*material).data() + 0x40u, bytes.data() + 0x40u, 3u) == 0);
    REQUIRE(material->textureCount == 3u);
    REQUIRE(material->constantCount == 5u);
    REQUIRE(material->stateBitsCount == 7u);
    REQUIRE(material->subMaterialCount == 9u);
    REQUIRE(material->textures == nullptr);
    REQUIRE(material->constants == nullptr);
    REQUIRE(material->states == nullptr);
    REQUIRE(material->subMaterialNames == nullptr);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon Material submaterial array accepts ordinary nonnull selector and string reuse", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    bytes[0x43] = 3u;
    Be32(bytes, 0x54u, 1u);
    const auto array = bytes.size();
    bytes.resize(array + 12u, 0u);
    Be32(bytes, array, 0xFFFFFFFFu);
    Be32(bytes, array + 4u, 0x30000001u);
    bytes.insert(bytes.end(), {'c', 'h', 'i', 'l', 'd', 0, 0xA5u});
    MaterialContext context(bytes);
    const auto* material = Load(context);
    REQUIRE(context.source.position == bytes.size() - 1u);
    REQUIRE(std::string(material->subMaterialNames[0]) == "child");
    REQUIRE(material->subMaterialNames[1] == material->name);
    REQUIRE(material->subMaterialNames[2] == nullptr);
}

TEST_CASE("IW5 Xenon Material Water consumes each nonnull raster as fresh bytes", "[iw5][xbox][parser]")
{
    const auto bytes = WaterBytes();
    MaterialContext context(bytes);
    const auto* material = Load(context);
    const auto* water = material->textures[0].u.water;
    REQUIRE(water != nullptr);
    REQUIRE(std::bit_cast<std::uint32_t>(water->floatTime) == 0x12345678u);
    REQUIRE(water->M == 2u);
    REQUIRE(water->N == 3u);
    REQUIRE(std::memcmp(stored_values::FromWater(*water).data() + 0x18u, bytes.data() + 128u, 44u) == 0);
    REQUIRE(std::memcmp(water->H0X, bytes.data() + 176u, 24u) == 0);
    REQUIRE(std::memcmp(water->H0Y, bytes.data() + 200u, 24u) == 0);
    REQUIRE(std::memcmp(water->wTerm, bytes.data() + 224u, 24u) == 0);
    REQUIRE(water->H0X == context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + 88u);
    REQUIRE(water->H0Y == water->H0X + 24u);
    REQUIRE(water->wTerm == water->H0Y + 24u);
    REQUIRE(water->image == nullptr);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon Material preserves shared arrays and Image dependency identity", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    bytes[0x3D] = 1u;
    bytes[0x3E] = 1u;
    bytes[0x3F] = 1u;
    for (size_t at : {0x48u, 0x4Cu, 0x50u})
        Be32(bytes, at, 0xFFFFFFFFu);
    const auto tex = bytes.size();
    bytes.resize(tex + 12u, 0u);
    Be32(bytes, tex, 0x12345678u);
    bytes[tex + 7u] = 2u;
    Be32(bytes, tex + 8u, 0xFFFFFFFFu);
    const auto image = bytes.size();
    bytes.resize(image + 112u, 0u);
    Be32(bytes, image + 0x6Cu, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'i', 'm', 'g', 0});
    const auto constants = bytes.size();
    for (size_t i = 0; i < 32u; ++i)
        bytes.push_back(static_cast<std::uint8_t>(i + 1u));
    const auto states = bytes.size();
    bytes.resize(states + 8u);
    Be32(bytes, states, 0x12345678u);
    Be32(bytes, states + 4u, 0x90ABCDEFu);
    auto second = Root();
    second.back() = '2';
    second.push_back(0);
    second[0x3D] = second[0x3E] = second[0x3F] = 1u;
    Be32(second, 0x48u, 0x30000005u);
    Be32(second, 0x4Cu, 0x30000021u);
    Be32(second, 0x50u, 0x30000041u);
    bytes.insert(bytes.end(), second.begin(), second.end());
    MaterialContext context(bytes);
    const auto* first = Load(context);
    const auto* reused = Load(context);
    REQUIRE(reused->textures == first->textures);
    REQUIRE(reused->constants == first->constants);
    REQUIRE(reused->states == first->states);
    REQUIRE(std::memcmp(stored_values::FromConstant(first->constants[0]).data(), bytes.data() + constants, 32u) == 0);
    REQUIRE(std::memcmp(stored_values::FromStateBits(first->states[0]).data(), bytes.data() + states, 8u) == 0);
    REQUIRE(first->states[0].loadBits[0] == 0x12345678u);
    REQUIRE(first->states[0].loadBits[1] == 0x90ABCDEFu);
    REQUIRE(std::string(first->textures[0].u.image->name) == "img");
    const auto* info = context.zone.m_pools.GetAsset(ASSET_TYPE_MATERIAL, "mat2");
    REQUIRE(info != nullptr);
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0]->m_ptr == first->textures[0].u.image);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 3u);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon Material rejects truncated roots and Water payloads before registration", "[iw5][xbox][parser]")
{
    const auto bytes = WaterBytes();
    for (size_t length : {87u, 91u, 103u, 175u, 199u, 223u, 247u})
    {
        INFO(length);
        MaterialContext context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + length));
        auto* material = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_Material loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&material), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    MaterialContext small(Root(), 87u);
    auto* material = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_Material loader(small.zone, *small.stream, small.load);
    REQUIRE_THROWS_AS(loader.Load(&material), BlockOverflowException);
    REQUIRE(small.source.position == 0u);
    REQUIRE(small.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon Material rejects excessive Water dimensions on either host", "[iw5][xbox][parser]")
{
    auto bytes = WaterBytes();
    Be32(bytes, 120u, 0xFFFFFFFFu);
    Be32(bytes, 124u, 0xFFFFFFFFu);
    MaterialContext context(bytes);
    auto* material = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_Material loader(context.zone, *context.stream, context.load);
    REQUIRE_THROWS_AS(loader.Load(&material), InvalidAssetLengthException);
    REQUIRE(context.source.position == 176u);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon Material Water links its Image after the three raster arrays", "[iw5][xbox][parser]")
{
    auto bytes = WaterBytes();
    Be32(bytes, 172u, 0xFFFFFFFFu);
    const auto image = bytes.size();
    bytes.resize(image + 112u, 0u);
    Be32(bytes, image + 0x6Cu, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'w', 'a', 't', 'e', 'r', 0});
    MaterialContext context(bytes);
    const auto* material = Load(context);
    const auto* waterImage = material->textures[0].u.water->image;
    REQUIRE(waterImage != nullptr);
    REQUIRE(std::string(waterImage->name) == "water");
    const auto* info = context.zone.m_pools.GetAsset(ASSET_TYPE_MATERIAL, "mat");
    REQUIRE(info != nullptr);
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0]->m_ptr == waterImage);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon Material Water distinguishes empty rasters from block overflow", "[iw5][xbox][parser]")
{
    SECTION("zero-width nonnull arrays consume no raster bytes")
    {
        auto bytes = WaterBytes();
        Be32(bytes, 120u, 0u);
        MaterialContext context(bytes);
        const auto* material = Load(context);
        const auto* water = material->textures[0].u.water;
        REQUIRE(water->H0X != nullptr);
        REQUIRE(water->H0Y == water->H0X);
        REQUIRE(water->wTerm == water->H0X);
        REQUIRE(context.source.position == 176u);
    }
    SECTION("valid arithmetic exceeding the destination block fails before reading")
    {
        auto bytes = WaterBytes();
        Be32(bytes, 120u, 65536u);
        Be32(bytes, 124u, 1u);
        MaterialContext context(bytes);
        auto* material = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_Material loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&material), BlockOverflowException);
        REQUIRE(context.source.position == 176u);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon Material registers an inline TechniqueSet dependency", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    Be32(bytes, 0x44u, 0xFFFFFFFFu);
    const auto technique = bytes.size();
    bytes.resize(technique + 160u, 0u);
    Be32(bytes, technique, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'t', 'e', 'c', 'h', 0});
    MaterialContext context(bytes);
    const auto* material = Load(context);
    REQUIRE(material->techniqueSet != nullptr);
    REQUIRE(std::string(material->techniqueSet->name) == "tech");
    const auto* info = context.zone.m_pools.GetAsset(ASSET_TYPE_MATERIAL, "mat");
    REQUIRE(info != nullptr);
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0]->m_ptr == material->techniqueSet);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon Material INSERT resolves back to the exact registered object", "[iw5][xbox][parser]")
{
    MaterialContext context(Root());
    auto* material = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    Loader_Material loader(context.zone, *context.stream, context.load);
    const auto* first = loader.Load(&material);
    auto* alias = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0x30000001u));
    const auto* second = loader.Load(&alias);
    REQUIRE(second == first);
    REQUIRE(alias == material);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
    REQUIRE(context.source.position == 92u);
}

TEST_CASE("IW5 Xenon Material alias metadata follows object identity after name reuse", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    auto secondBytes = Root();
    secondBytes[4] = 0xEFu;
    bytes.insert(bytes.end(), secondBytes.begin(), secondBytes.end());
    MaterialContext context(bytes);
    Loader_Material loader(context.zone, *context.stream, context.load);
    auto* first = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    const auto* firstInfo = loader.Load(&first);
    auto* second = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    const auto* secondInfo = loader.Load(&second);
    REQUIRE(first != second);
    REQUIRE(firstInfo != secondInfo);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_MATERIAL, "mat") == secondInfo);
    auto* alias = reinterpret_cast<Material*>(static_cast<std::uintptr_t>(0x30000001u));
    const auto* aliasInfo = loader.Load(&alias);
    REQUIRE(alias == first);
    REQUIRE(alias->gameFlags == 4u);
    REQUIRE(aliasInfo == firstInfo);
    REQUIRE(context.source.position == bytes.size());
}
