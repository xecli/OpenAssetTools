#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/WeaponTypesIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/sndaliascustom/sndaliascustom_load_db.h"
#include "Loading/Exception/InvalidLookupPositionException.h"
#include "Loading/Exception/InvalidOffsetBlockException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <array>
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
    class SndAliasInput final : public ILoadingStream
    {
    public:
        explicit SndAliasInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* destination, const size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("SndAliasCustom fixture exhausted");
            std::memcpy(destination, data.data() + position, count);
            position += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(position);
        }

        std::vector<std::uint8_t> data;
        size_t position{};
    };

    struct SndAliasContext
    {
        explicit SndAliasContext(std::vector<std::uint8_t> bytes)
            : zone("sndaliascustom_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned index = 0u; index < MAX_XFILE_COUNT; ++index)
            {
                const auto type = index == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : index == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                                 : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("sndaliascustom", index, type);
                block->Alloc(index == XFILE_BLOCK_TEMP ? 4096u : 65536u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        SndAliasInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    struct SndAliasResult
    {
        SoundAliasCustom value{};
        std::vector<XAssetInfoGeneric*> dependencies;
        std::vector<IndirectAssetReference> references;
        size_t position{};
    };

    // The source stream must begin with the four big-endian outer selector
    // bytes followed by any nested payload. The selector itself is consumed the
    // same way the enclosing record's bulk read would consume it; the helper
    // therefore starts from the raw slot bytes the parent already read.
    SndAliasResult RunLoad(SndAliasContext& context)
    {
        context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
        const auto outer = context.stream->LoadWithFill(4u);
        Loader_SndAliasCustom loader(context.zone, *context.stream, context.load);
        SndAliasResult result;
        loader.Load(result.value, static_cast<const std::uint8_t*>(outer.BlockBuffer(0u)), result.dependencies, result.references);
        result.position = context.source.position;
        context.stream->PopBlock();
        return result;
    }
} // namespace

TEST_CASE("IW5 Xenon SndAliasCustom null selector consumes no stream bytes", "[iw5][xbox][parser]")
{
    SndAliasContext context({0u, 0u, 0u, 0u});
    const auto result = RunLoad(context);

    REQUIRE(result.value.name == nullptr);
    REQUIRE(result.value.sound == nullptr);
    REQUIRE(result.position == 4u);
    REQUIRE(result.dependencies.empty());
    REQUIRE(result.references.empty());
}

TEST_CASE("IW5 Xenon SndAliasCustom FOLLOWING nested null selector keeps a null name", "[iw5][xbox][parser]")
{
    SndAliasContext context({0xFFu, 0xFFu, 0xFFu, 0xFFu, 0u, 0u, 0u, 0u});
    const auto result = RunLoad(context);

    REQUIRE(result.value.name != nullptr);
    REQUIRE(result.value.name->soundName == nullptr);
    REQUIRE(result.value.sound == nullptr);
    REQUIRE(result.position == 8u);
    REQUIRE(result.references.empty());
}

TEST_CASE("IW5 Xenon SndAliasCustom FOLLOWING resolves an inline XString and links the sound", "[iw5][xbox][parser]")
{
    SndAliasContext context({0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 's', 'h', 'o', 't', 0});
    Sound sound{};
    context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, "shot", &sound, {}, {}, {});

    const auto result = RunLoad(context);

    REQUIRE(result.value.name != nullptr);
    REQUIRE(std::string(result.value.name->soundName) == "shot");
    REQUIRE(result.value.sound == &sound);
    REQUIRE(result.dependencies.size() == 1u);
    REQUIRE(result.references.size() == 1u);
    REQUIRE(result.references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "shot"));
    REQUIRE(result.position == 13u);
}

TEST_CASE("IW5 Xenon SndAliasCustom FOLLOWING resolves a packed-offset nested string without a read", "[iw5][xbox][parser]")
{
    SndAliasContext context({0xFFu, 0xFFu, 0xFFu, 0xFFu, 0x30u, 0x00u, 0x00u, 0x41u});
    // 0x30000041 decodes to block 3 (VIRTUAL) offset 0x40. The nested XString
    // resolver reads the NUL-terminated string in place with no stream byte.
    std::memcpy(context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + 0x40u, "nested_shot", 12u);

    const auto result = RunLoad(context);

    REQUIRE(result.value.name != nullptr);
    REQUIRE(std::string(result.value.name->soundName) == "nested_shot");
    REQUIRE(result.position == 8u);
    REQUIRE(result.references.size() == 1u);
    REQUIRE(result.references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "nested_shot"));
}

TEST_CASE("IW5 Xenon SndAliasCustom packed-offset selector resolves through the pointer lookup with no read", "[iw5][xbox][parser]")
{
    SndAliasContext context({0x30u, 0x00u, 0x00u, 0x01u});
    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    const auto outer = context.stream->LoadWithFill(4u);
    auto* name = context.zone.Memory().Alloc<SoundAliasCustomName>();
    name->soundName = "packed_shot";
    // 0x30000001 addresses block 3 offset 0; register the host record there.
    context.stream->AddPointerLookup(name, outer.BlockBuffer(0u));

    Loader_SndAliasCustom loader(context.zone, *context.stream, context.load);
    SoundAliasCustom value{};
    std::vector<XAssetInfoGeneric*> dependencies;
    std::vector<IndirectAssetReference> references;
    loader.Load(value, static_cast<const std::uint8_t*>(outer.BlockBuffer(0u)), dependencies, references);
    context.stream->PopBlock();

    REQUIRE(value.name == name);
    REQUIRE(std::string(value.name->soundName) == "packed_shot");
    REQUIRE(context.source.position == 4u);
    REQUIRE(references.size() == 1u);
    REQUIRE(references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "packed_shot"));
}

TEST_CASE("IW5 Xenon SndAliasCustom INSERT selector follows the packed-offset path without a read", "[iw5][xbox][parser]")
{
    SndAliasContext context({0xFFu, 0xFFu, 0xFFu, 0xFEu});
    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    const auto outer = context.stream->LoadWithFill(4u);

    Loader_SndAliasCustom loader(context.zone, *context.stream, context.load);
    SoundAliasCustom value{};
    std::vector<XAssetInfoGeneric*> dependencies;
    std::vector<IndirectAssetReference> references;
    REQUIRE_THROWS_AS(loader.Load(value, static_cast<const std::uint8_t*>(outer.BlockBuffer(0u)), dependencies, references), InvalidOffsetBlockException);
    context.stream->PopBlock();

    // 0xFFFFFFFE is not an inline (INSERT) sound record in TU24: the machine
    // treats it as a packed offset and consumes no nested selector.
    REQUIRE(context.source.position == 4u);
    REQUIRE(references.empty());
}

TEST_CASE("IW5 Xenon SndAliasCustom FOLLOWING nested INSERT follows packed path without string read", "[iw5][xbox][parser]")
{
    SndAliasContext context({
        0xFFu,
        0xFFu,
        0xFFu,
        0xFFu,
        0xFFu,
        0xFFu,
        0xFFu,
        0xFEu,
        0xDEu,
        0xADu,
        0xBEu,
        0xEFu,
    });
    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    const auto outer = context.stream->LoadWithFill(4u);

    Loader_SndAliasCustom loader(context.zone, *context.stream, context.load);
    SoundAliasCustom value{};
    std::vector<XAssetInfoGeneric*> dependencies;
    std::vector<IndirectAssetReference> references;
    REQUIRE_THROWS_AS(loader.Load(value, static_cast<const std::uint8_t*>(outer.BlockBuffer(0u)), dependencies, references), InvalidOffsetBlockException);
    REQUIRE(context.source.position == 8u);

    std::uint8_t sentinel[4u]{};
    REQUIRE(context.source.Load(sentinel, sizeof(sentinel)) == sizeof(sentinel));
    REQUIRE(sentinel[0] == 0xDEu);
    REQUIRE(sentinel[1] == 0xADu);
    REQUIRE(sentinel[2] == 0xBEu);
    REQUIRE(sentinel[3] == 0xEFu);
    context.stream->PopBlock();
}

TEST_CASE("IW5 Xenon SndAliasCustom unmapped valid-block packed selector consumes no stream bytes", "[iw5][xbox][parser]")
{
    SndAliasContext context({
        0x30u,
        0x00u,
        0x00u,
        0x05u,
        0xDEu,
        0xADu,
        0xBEu,
        0xEFu,
    });
    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    const auto outer = context.stream->LoadWithFill(4u);

    Loader_SndAliasCustom loader(context.zone, *context.stream, context.load);
    SoundAliasCustom value{};
    std::vector<XAssetInfoGeneric*> dependencies;
    std::vector<IndirectAssetReference> references;
    REQUIRE_THROWS_AS(loader.Load(value, static_cast<const std::uint8_t*>(outer.BlockBuffer(0u)), dependencies, references), InvalidLookupPositionException);
    REQUIRE(context.source.position == 4u);

    std::uint8_t sentinel[4u]{};
    REQUIRE(context.source.Load(sentinel, sizeof(sentinel)) == sizeof(sentinel));
    REQUIRE(sentinel[0] == 0xDEu);
    REQUIRE(sentinel[1] == 0xADu);
    REQUIRE(sentinel[2] == 0xBEu);
    REQUIRE(sentinel[3] == 0xEFu);
    context.stream->PopBlock();
}

TEST_CASE("IW5 Xenon SndAliasCustom TEMP outer selectors stay out of the VIRTUAL helper", "[iw5][xbox][parser]")
{
    // Exact cross-block regression. The parent root lives in TEMP and holds two
    // four-byte outer selectors. The child fixups then run with VIRTUAL current:
    //   - a three-byte prefix forces the inline name allocation to align from
    //     VIRTUAL + 3 to VIRTUAL + 4;
    //   - the first outer selector 0xFFFFFFFF reads the nested 0xFFFFFFFF word
    //     and the inline "shot" string (9 bytes total);
    //   - the second outer selector 0x30000005 is a packed pointer to VIRTUAL + 4
    //     (the nested word's own slot), so it resolves the same host record with
    //     no read;
    //   - a four-byte sentinel at source position 20 must survive untouched.
    std::vector<std::uint8_t> bytes = {
        0xFFu, 0xFFu, 0xFFu, 0xFFu,    // TEMP + 0x00: first outer selector (FOLLOWING)
        0x30u, 0x00u, 0x00u, 0x05u,    // TEMP + 0x04: second outer selector -> VIRTUAL + 4
        0xAAu, 0xBBu, 0xCCu,           // VIRTUAL prefix: forces the 4-byte name alignment
        0xFFu, 0xFFu, 0xFFu, 0xFFu,    // VIRTUAL + 4: nested selector (FOLLOWING)
        's',   'h',   'o',   't',   0, // VIRTUAL + 8: inline sound name
        0xDEu, 0xADu, 0xBEu, 0xEFu,    // source position 20: no-over-read sentinel
    };
    REQUIRE(bytes.size() == 24u);

    SndAliasContext context(bytes);
    Sound sound{};
    context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, "shot", &sound, {}, {}, {});

    // Parent phase: read both outer selectors while the TEMP root block is
    // current, then switch to VIRTUAL for the child fixups.
    context.stream->PushBlock(XFILE_BLOCK_TEMP);
    const auto root = context.stream->LoadWithFill(8u);
    context.stream->PopBlock();
    REQUIRE(context.source.position == 8u);

    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    context.stream->LoadWithFill(3u);

    SoundAliasCustom first{};
    SoundAliasCustom second{};
    std::vector<XAssetInfoGeneric*> dependencies;
    std::vector<IndirectAssetReference> references;
    Loader_SndAliasCustom loader(context.zone, *context.stream, context.load);
    loader.Load(first, static_cast<const std::uint8_t*>(root.BlockBuffer(0u)), dependencies, references);
    loader.Load(second, static_cast<const std::uint8_t*>(root.BlockBuffer(4u)), dependencies, references);
    context.stream->PopBlock();

    REQUIRE(first.name != nullptr);
    REQUIRE(second.name == first.name);
    REQUIRE(std::string(first.name->soundName) == "shot");
    REQUIRE(std::string(second.name->soundName) == "shot");
    REQUIRE(first.sound == &sound);
    REQUIRE(second.sound == &sound);

    // Two union slots resolved the same sound: one dependency, one reference.
    REQUIRE(dependencies.size() == 1u);
    REQUIRE(references.size() == 1u);
    REQUIRE(references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "shot"));

    // Only the TEMP root plus the 3-byte prefix and the 9-byte inline record
    // were consumed; the sentinel is still available and unread.
    REQUIRE(context.source.position == 20u);
    std::uint8_t sentinel[4u]{};
    REQUIRE(context.source.Load(sentinel, sizeof(sentinel)) == sizeof(sentinel));
    REQUIRE(sentinel[0] == 0xDEu);
    REQUIRE(sentinel[1] == 0xADu);
    REQUIRE(sentinel[2] == 0xBEu);
    REQUIRE(sentinel[3] == 0xEFu);
    REQUIRE(context.source.position == 24u);
}

TEST_CASE("IW5 Xenon SndAliasCustom two union slots for one sound link one dependency", "[iw5][xbox][parser]")
{
    // Two independent inline unions both resolve to "shot". Both the indirect
    // reference list and the dependency list must stay deduplicated.
    SndAliasContext context({
        0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 's', 'h', 'o', 't', 0,
        0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 's', 'h', 'o', 't', 0,
    });
    Sound sound{};
    context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, "shot", &sound, {}, {}, {});

    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);

    Loader_SndAliasCustom loader(context.zone, *context.stream, context.load);
    SoundAliasCustom a{};
    SoundAliasCustom b{};
    std::vector<XAssetInfoGeneric*> dependencies;
    std::vector<IndirectAssetReference> references;
    const auto first = context.stream->LoadWithFill(4u);
    loader.Load(a, static_cast<const std::uint8_t*>(first.BlockBuffer(0u)), dependencies, references);
    const auto second = context.stream->LoadWithFill(4u);
    loader.Load(b, static_cast<const std::uint8_t*>(second.BlockBuffer(0u)), dependencies, references);
    context.stream->PopBlock();

    REQUIRE(a.name != nullptr);
    REQUIRE(b.name != nullptr);
    REQUIRE(a.name != b.name);
    REQUIRE(std::string(a.name->soundName) == "shot");
    REQUIRE(std::string(b.name->soundName) == "shot");
    REQUIRE(a.sound == &sound);
    REQUIRE(b.sound == &sound);
    REQUIRE(dependencies.size() == 1u);
    REQUIRE(references.size() == 1u);
    REQUIRE(references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "shot"));
    REQUIRE(context.source.position == 26u);
}
