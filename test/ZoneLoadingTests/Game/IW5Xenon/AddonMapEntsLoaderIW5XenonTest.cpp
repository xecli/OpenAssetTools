#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/addonmapents/addonmapents_load_db.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstring>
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
            : zone("addon", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned index = 0u; index < MAX_XFILE_COUNT; ++index)
            {
                const auto type = index == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : index == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                                 : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("addon", index, type);
                block->Alloc(16384u);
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

    void Append(std::vector<std::uint8_t>& bytes, const std::vector<std::uint8_t>& tail)
    {
        bytes.insert(bytes.end(), tail.begin(), tail.end());
    }

    // Root (TEMP), then in virtual block 3: name at 0, entity string at 3, ClipInfo at 8 (aligned),
    // its plane at 72, one cmodel at 92 whose ClipInfo is a pointer offset back to 8, and one brush
    // model at 164. The source carries no alignment padding.
    std::vector<std::uint8_t> Fixture()
    {
        std::vector<std::uint8_t> bytes(ADDON_MAP_ENTS_WIRE_SIZE, 0u);
        Word(bytes, 0u, 0xFFFFFFFFu);
        Word(bytes, 4u, 0xFFFFFFFFu);
        Word(bytes, 8u, 3u);
        Word(bytes, 36u, 0xFFFFFFFFu);
        Word(bytes, 40u, 1u);
        Word(bytes, 44u, 0xFFFFFFFFu);
        Word(bytes, 48u, 0xFFFFFFFFu);

        Append(bytes, {'a', 'd', 0});
        Append(bytes, {'{', '}', 0});

        std::vector<std::uint8_t> info(CLIPINFO_WIRE_SIZE, 0u);
        Word(info, 0u, 1u);
        Word(info, 4u, 0xFFFFFFFFu);
        Append(bytes, info);
        Append(bytes, std::vector<std::uint8_t>(CLIPMAP_PLANE_WIRE_SIZE, 0x11u));

        std::vector<std::uint8_t> model(CLIPMAP_MODEL_WIRE_SIZE, 0u);
        Word(model, 24u, 0x40000000u);
        Word(model, 28u, 0x30000009u);
        Append(bytes, model);
        Append(bytes, std::vector<std::uint8_t>(GFX_BRUSH_MODEL_WIRE_SIZE, 0xA5u));
        return bytes;
    }

    AddonMapEnts* Following()
    {
        return reinterpret_cast<AddonMapEnts*>(std::uintptr_t{0xFFFFFFFFu});
    }
} // namespace

TEST_CASE("IW5 Xenon AddonMapEnts loads its ClipInfo in the virtual block and resolves cmodel pointers to it", "[iw5][xbox][parser]")
{
    const auto bytes = Fixture();
    Context context(bytes);
    Loader_AddonMapEnts loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    const auto* info = loader.Load(&asset);
    REQUIRE(info != nullptr);
    REQUIRE(info->Asset() == asset);
    REQUIRE(std::string(asset->name) == "ad");
    REQUIRE(std::string(asset->entityString) == "{}");
    REQUIRE(asset->numEntityChars == 3);
    REQUIRE(asset->info != nullptr);
    REQUIRE(asset->info->planeCount == 1);
    REQUIRE(asset->info->planes != nullptr);
    REQUIRE(asset->numSubModels == 1u);
    REQUIRE(asset->cmodels != nullptr);
    REQUIRE(asset->cmodels[0].radius == 2.0f);
    REQUIRE(asset->cmodels[0].info == asset->info);
    REQUIRE(asset->models != nullptr);
    REQUIRE(asset->models[0] == 0xA5u);
    REQUIRE(asset->models[GFX_BRUSH_MODEL_WIRE_SIZE - 1u] == 0xA5u);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_ADDON_MAP_ENTS, "ad") == info);
}

TEST_CASE("IW5 Xenon AddonMapEnts rejects an insert selector for its ClipInfo", "[iw5][xbox][parser]")
{
    auto bytes = Fixture();
    Word(bytes, 36u, 0xFFFFFFFEu);
    Context context(bytes);
    Loader_AddonMapEnts loader(context.zone, *context.stream, context.load);
    auto* asset = Following();

    REQUIRE_THROWS(loader.Load(&asset));
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}
