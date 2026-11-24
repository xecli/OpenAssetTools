#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/tracerdef/tracerdef_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class TracerInput final : public ILoadingStream
    {
    public:
        explicit TracerInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* destination, const size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("TracerDef fixture exhausted");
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

    struct TracerContext
    {
        explicit TracerContext(std::vector<std::uint8_t> bytes, const size_t tempSize = 1024u)
            : zone("tracer_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned index = 0u; index < MAX_XFILE_COUNT; ++index)
            {
                const auto type = index == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : index == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                                 : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("tracer", index, type);
                block->Alloc(index == XFILE_BLOCK_TEMP ? tempSize : 16384u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        TracerInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Be32(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint32_t value)
    {
        for (size_t index = 0u; index < 4u; ++index)
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (24u - index * 8u));
    }

    void BeFloat(std::vector<std::uint8_t>& bytes, const size_t offset, const float value)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        Be32(bytes, offset, bits);
    }

    std::vector<std::uint8_t> Root(const std::uint32_t name = 0xFFFFFFFFu, const std::uint32_t material = 0u)
    {
        std::vector<std::uint8_t> bytes(112u, 0u);
        Be32(bytes, 0u, name);
        Be32(bytes, 4u, material);
        Be32(bytes, 8u, 0x01020304u);
        BeFloat(bytes, 0x0Cu, 1.25f);
        BeFloat(bytes, 0x10u, -2.5f);
        BeFloat(bytes, 0x14u, 3.75f);
        BeFloat(bytes, 0x18u, -4.5f);
        BeFloat(bytes, 0x1Cu, 5.625f);
        for (size_t index = 0u; index < 20u; ++index)
            BeFloat(bytes, 0x20u + index * 4u, static_cast<float>(index) + 0.5f);
        return bytes;
    }

    TracerDef* Following()
    {
        return reinterpret_cast<TracerDef*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    }
} // namespace

TEST_CASE("IW5 Xenon TracerDef consumes its exact 112-byte root and decodes big endian fields", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    bytes.insert(bytes.end(), {'t', 'r', 'a', 'c', 'e', 'r', 0});
    TracerContext context(bytes);
    Loader_TracerDef loader(context.zone, *context.stream, context.load);
    auto* tracer = Following();

    const auto* info = loader.Load(&tracer);
    REQUIRE(info != nullptr);
    REQUIRE(info->Asset() == tracer);
    REQUIRE(context.source.position == bytes.size());
    REQUIRE(std::string(tracer->name) == "tracer");
    REQUIRE(tracer->material == nullptr);
    REQUIRE(tracer->drawInterval == 0x01020304u);
    REQUIRE(tracer->speed == 1.25f);
    REQUIRE(tracer->beamLength == -2.5f);
    REQUIRE(tracer->beamWidth == 3.75f);
    REQUIRE(tracer->screwRadius == -4.5f);
    REQUIRE(tracer->screwDist == 5.625f);
    REQUIRE(tracer->colors[0][0] == 0.5f);
    REQUIRE(tracer->colors[4][3] == 19.5f);
    REQUIRE(info->m_dependencies.empty());
}

TEST_CASE("IW5 Xenon TracerDef links a Material selector and keeps dependency identity", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'t', 'r', 'a', 'c', 'e', 'r', 0});
    const auto materialOffset = bytes.size();
    bytes.resize(materialOffset + 0x58u, 0u);
    Be32(bytes, materialOffset, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'m', 'a', 't', 0});

    TracerContext context(bytes);
    Loader_TracerDef loader(context.zone, *context.stream, context.load);
    auto* tracer = Following();
    const auto* info = loader.Load(&tracer);

    REQUIRE(info != nullptr);
    REQUIRE(context.source.position == bytes.size());
    REQUIRE(tracer->material != nullptr);
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0]->m_type == ASSET_TYPE_MATERIAL);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_MATERIAL, "mat") != nullptr);
}

TEST_CASE("IW5 Xenon TracerDef rejects truncated roots and malformed names", "[iw5][xbox][parser]")
{
    const auto complete = Root();
    for (const auto size : {0u, 1u, 111u})
    {
        INFO(size);
        TracerContext context(std::vector<std::uint8_t>(complete.begin(), complete.begin() + size));
        Loader_TracerDef loader(context.zone, *context.stream, context.load);
        auto* tracer = Following();
        REQUIRE_THROWS_AS(loader.Load(&tracer), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }

    auto malformed = Root(0u);
    TracerContext context(malformed);
    Loader_TracerDef loader(context.zone, *context.stream, context.load);
    auto* tracer = Following();
    REQUIRE_THROWS_AS(loader.Load(&tracer), InvalidAssetLengthException);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon TracerDef preserves INSERT aliases without consuming another root", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu, 0u);
    bytes.insert(bytes.end(), {'a', 0});
    TracerContext context(bytes);
    Loader_TracerDef loader(context.zone, *context.stream, context.load);

    auto* inserted = reinterpret_cast<TracerDef*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    const auto* first = loader.Load(&inserted);
    REQUIRE(first != nullptr);
    const auto consumed = context.source.position;

    auto* alias = reinterpret_cast<TracerDef*>(static_cast<std::uintptr_t>(0x30000001u));
    const auto* second = loader.Load(&alias);
    REQUIRE(second == first);
    REQUIRE(alias == inserted);
    REQUIRE(context.source.position == consumed);
}
