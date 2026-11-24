#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/sound/sound_load_db.h"
#include "Game/IW5Xenon/XAssets/speaker/speakermap_load_db.h"
#include "Loading/Exception/BlockOverflowException.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/Exception/UnexpectedEndOfFileException.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <array>
#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class SoundInput final : public ILoadingStream
    {
    public:
        explicit SoundInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* dst, size_t size) override
        {
            const auto count = std::min({size, data.size() - pos, size_t{3u}});
            if (count)
                std::memcpy(dst, data.data() + pos, count);
            pos += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(pos);
        }

        std::vector<std::uint8_t> data;
        size_t pos = 0u;
    };

    struct Context
    {
        explicit Context(std::vector<std::uint8_t> bytes, std::uint32_t flags = 0x1FFu)
            : zone("sound", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            load.m_file_language_context.emplace(flags);
            for (unsigned i = 0u; i < MAX_XFILE_COUNT; ++i)
            {
                auto block = std::make_unique<XBlock>("sound",
                                                      i,
                                                      i == 0u   ? XBlockType::BLOCK_TYPE_TEMP
                                                      : i == 2u ? XBlockType::BLOCK_TYPE_RUNTIME
                                                                : XBlockType::BLOCK_TYPE_NORMAL);
                block->Alloc(32768u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, 4u, blocks, 3u, input, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        SoundInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Be(std::vector<std::uint8_t>& data, size_t at, std::uint32_t word)
    {
        for (size_t i = 0u; i < 4u; ++i)
            data[at + i] = static_cast<std::uint8_t>(word >> (24u - i * 8u));
    }

    template<typename T> T* Ptr(std::uint32_t value = 0xFFFFFFFFu)
    {
        return reinterpret_cast<T*>(uintptr_t(value));
    }

    std::vector<std::uint8_t> Root(std::uint32_t aliases, std::uint32_t count)
    {
        std::vector<std::uint8_t> bytes(14u, 0u);
        Be(bytes, 0u, 0xFFFFFFFFu);
        Be(bytes, 4u, aliases);
        Be(bytes, 8u, count);
        bytes[12u] = 's';
        return bytes;
    }

    void Append(std::vector<std::uint8_t>& bytes, const std::vector<std::uint8_t>& tail)
    {
        bytes.insert(bytes.end(), tail.begin(), tail.end());
    }

    std::vector<std::uint8_t> FullGraph()
    {
        auto bytes = Root(0xFFFFFFFFu, 3u);
        bytes.resize(350u, 0u);
        for (size_t i = 0u; i < 3u; ++i)
        {
            const auto at = 14u + i * 112u;
            std::fill(bytes.begin() + at + 24u, bytes.begin() + at + 92u, 0xA5u);
            std::fill(bytes.begin() + at + 96u, bytes.begin() + at + 108u, 0x5Au);
            Be(bytes, at + 20u, i == 0u ? 0xFFFFFFFEu : i == 1u ? 0x30000019u : 0x30000155u);
            Be(bytes, at + 92u, i == 0u ? 0xFFFFFFFEu : i == 1u ? 0x30000061u : 0x3000015Du);
            Be(bytes, at + 108u, i == 0u ? 0xFFFFFFFFu : 0x30000165u);
        }
        const auto groups = bytes.size();
        bytes.resize(groups + 144u, 0u);
        for (size_t i = 0u; i < 9u; ++i)
        {
            const auto at = groups + i * 16u;
            bytes[at] = i == 0u ? 1u : 2u;
            bytes[at + 1u] = static_cast<std::uint8_t>(i + 3u);
            Be(bytes, at + 4u, i == 0u ? 0xFFFFFFFFu : static_cast<std::uint32_t>(i));
            Be(bytes, at + 8u, static_cast<std::uint32_t>(0x11223300u + i));
            Be(bytes, at + 12u, 0xAABBCCDDu);
        }
        const auto loaded = bytes.size();
        bytes.resize(loaded + 160u, 0u);
        Be(bytes, loaded, 0xFFFFFFFFu);
        Be(bytes, loaded + 4u, 1u);
        Be(bytes, loaded + 8u, 3u);
        bytes.insert(bytes.end(), {'l', 0, 0xA1, 0xB2, 0xC3});
        const auto curve = bytes.size();
        bytes.resize(curve + 136u, 0x77u);
        Be(bytes, curve, 0xFFFFFFFFu);
        bytes.insert(bytes.end(), {'c', 0});
        const auto speaker = bytes.size();
        bytes.resize(speaker + 40u, 0u);
        Be(bytes, speaker + 4u, 0xFFFFFFFFu);
        bytes[speaker + 8u] = 1u;
        Be(bytes, speaker + 12u, 1u);
        bytes.insert(bytes.end(), {'m', 0, 1, 2, 3, 4, 5, 6, 7, 8});
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Sound preserves nine variants and shared file curve and speaker references", "[iw5][xbox][parser]")
{
    const auto bytes = FullGraph();
    REQUIRE(bytes.size() == 847u);
    Context context(bytes);
    Loader_Sound loader(context.zone, *context.stream, context.load);
    auto* sound = Ptr<Sound>();
    const auto* info = loader.Load(&sound);
    REQUIRE(info != nullptr);
    REQUIRE(info->Asset() == sound);
    REQUIRE(context.input.pos == 847u);
    REQUIRE(sound->count == 3);
    REQUIRE(sound->languageFlags == 0x1FFu);
    REQUIRE(info->m_dependencies.size() == 2u);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 3u);
    const auto& first = sound->aliases[0];
    for (size_t i = 0u; i < 3u; ++i)
    {
        REQUIRE(sound->aliases[i].files == first.files);
        REQUIRE(sound->aliases[i].curve == first.curve);
        REQUIRE(sound->aliases[i].speakers == first.speakers);
        REQUIRE(sound->aliases[i].opaque18[0] == 0xA5u);
        REQUIRE(sound->aliases[i].opaque60[11] == 0x5Au);
    }
    REQUIRE(context.load.m_sound_file_counts.at(first.files) == 9u);
    for (size_t i = 0u; i < 9u; ++i)
        REQUIRE(std::memcmp(&first.files[i].source, bytes.data() + 350u + i * 16u, 16u) == 0);
    REQUIRE(std::string(first.files[0].loaded->name) == "l");
    REQUIRE(first.files[0].loaded->payload == context.blocks[4]->m_buffer.get());
    REQUIRE(first.files[0].loaded->payloadSize == 3u);
    REQUIRE(first.files[0].loaded->payload[2] == 0xC3u);
    REQUIRE(std::string(first.curve->name) == "c");
    REQUIRE((std::bit_cast<std::uint32_t>(first.curve->knots[15][1]) & 0xFFu) == 0x77u);
    REQUIRE(std::string(first.speakers->name) == "m");
    REQUIRE(first.speakers->channels[0].entries == context.blocks[3]->m_buffer.get() + 400u);
    REQUIRE(first.speakers->channels[0].entries[7] == 8u);
}

TEST_CASE("IW5 Sound streamed descriptors retain strings and all unused wire bytes", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu, 1u);
    bytes.resize(126u, 0u);
    Be(bytes, 14u, 0xFFFFFFFFu);
    Be(bytes, 18u, 0x30000075u); // Share first alias string at VIRTUAL 116.
    Be(bytes, 34u, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'a', 0});
    const auto group = bytes.size();
    bytes.resize(group + 16u, 0u);
    bytes[group] = 2u;
    bytes[group + 1u] = 0xF7u;
    Be(bytes, group + 8u, 0xFFFFFFFFu);
    Be(bytes, group + 12u, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), {'d', 'i', 'r', 0, 'f', 0});
    Context context(bytes, 1u);
    Loader_Sound loader(context.zone, *context.stream, context.load);
    auto* sound = Ptr<Sound>();
    REQUIRE(loader.Load(&sound) != nullptr);
    REQUIRE(context.input.pos == bytes.size());
    REQUIRE(sound->aliases[0].strings[0] == sound->aliases[0].strings[1]);
    REQUIRE(std::string(sound->aliases[0].strings[0]) == "a");
    const auto& file = sound->aliases[0].files[0];
    REQUIRE(std::string(file.directory) == "dir");
    REQUIRE(std::string(file.filename) == "f");
    REQUIRE(file.loaded == nullptr);
    REQUIRE(std::memcmp(&file.source, bytes.data() + group, 16u) == 0);
}

TEST_CASE("IW5 Sound requires file context and checks negative and excessive alias counts", "[iw5][xbox][parser]")
{
    SECTION("missing context")
    {
        Context context(Root(0u, 0u));
        context.load.m_file_language_context.reset();
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        REQUIRE_THROWS_AS(loader.Load(&sound), InvalidAssetLengthException);
        REQUIRE(context.input.pos == 0u);
    }
    SECTION("empty context")
    {
        Context context(Root(0u, 0u), 0u);
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        REQUIRE_THROWS_AS(loader.Load(&sound), InvalidAssetLengthException);
        REQUIRE(context.input.pos == 0u);
    }
    for (const auto count : {0xFFFFFFFFu, 0x7FFFFFFFu})
    {
        Context context(Root(0xFFFFFFFFu, count));
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        if (count == 0xFFFFFFFFu || sizeof(size_t) == 4u)
            REQUIRE_THROWS_AS(loader.Load(&sound), InvalidAssetLengthException);
        else
            REQUIRE_THROWS_AS(loader.Load(&sound), BlockOverflowException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Sound rejects truncated children before registering the parent", "[iw5][xbox][parser]")
{
    const auto bytes = FullGraph();
    for (const auto cut : {0u, 11u, 13u, 349u, 493u, 658u, 796u, 846u})
    {
        INFO(cut);
        Context context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        REQUIRE_THROWS_AS(loader.Load(&sound), UnexpectedEndOfFileException);
        REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_SOUND, "s") == nullptr);
    }
}

TEST_CASE("IW5 Sound shared arrays cannot exceed their original extents", "[iw5][xbox][parser]")
{
    SECTION("valid shared suffix")
    {
        auto bytes = FullGraph();
        Append(bytes, Root(0x30000075u, 2u));
        Context context(bytes);
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* first = Ptr<Sound>();
        REQUIRE(loader.Load(&first) != nullptr);
        auto* next = Ptr<Sound>();
        const auto* info = loader.Load(&next);
        REQUIRE(info != nullptr);
        REQUIRE(next->aliases == first->aliases + 1u);
        REQUIRE(next->count == 2);
        REQUIRE(info->m_dependencies.size() == 2u);
        REQUIRE(context.input.pos == bytes.size());
    }
    SECTION("alias array")
    {
        auto bytes = FullGraph();
        Append(bytes, Root(0x30000005u, 4u));
        Context context(bytes);
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* first = Ptr<Sound>();
        REQUIRE(loader.Load(&first) != nullptr);
        auto* next = Ptr<Sound>();
        REQUIRE_THROWS_AS(loader.Load(&next), InvalidAssetLengthException);
    }
    SECTION("file variant array")
    {
        auto bytes = FullGraph();
        auto second = Root(0xFFFFFFFFu, 1u);
        second.resize(126u, 0u);
        Be(second, 34u, 0x30000019u);
        Append(bytes, second);
        Context context(bytes);
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* first = Ptr<Sound>();
        REQUIRE(loader.Load(&first) != nullptr);
        context.load.m_file_language_context.emplace(1u);
        auto* next = Ptr<Sound>();
        REQUIRE_THROWS_AS(loader.Load(&next), InvalidAssetLengthException);
    }
}

TEST_CASE("IW5 Sound null and zero-count arrays retain identity across duplicate names", "[iw5][xbox][parser]")
{
    SECTION("null alias pointer preserves a nonzero count")
    {
        Context context(Root(0u, 3u));
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        const auto* info = loader.Load(&sound);
        REQUIRE(info != nullptr);
        REQUIRE(sound->aliases == nullptr);
        REQUIRE(sound->count == 3);
        REQUIRE(info->m_dependencies.empty());
        REQUIRE(context.input.pos == 14u);
    }
    SECTION("null name is rejected")
    {
        auto bytes = Root(0u, 0u);
        Be(bytes, 0u, 0u);
        Context context(bytes);
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        REQUIRE_THROWS_AS(loader.Load(&sound), InvalidAssetLengthException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    SECTION("null asset")
    {
        Context context({});
        Loader_Sound loader(context.zone, *context.stream, context.load);
        Sound* sound = nullptr;
        REQUIRE(loader.Load(&sound) == nullptr);
        REQUIRE(context.input.pos == 0u);
    }
    SECTION("nonnull zero-count array")
    {
        Context context(Root(0xFFFFFFFFu, 0u));
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        REQUIRE(loader.Load(&sound) != nullptr);
        REQUIRE(sound->aliases != nullptr);
        REQUIRE(sound->count == 0);
        REQUIRE(context.load.m_sound_alias_extents.at(sound->aliases) == 0u);
        REQUIRE(context.input.pos == 14u);
    }
    SECTION("INSERT alias selects the earlier duplicate")
    {
        auto bytes = Root(0u, 0u);
        Append(bytes, Root(0u, 0u));
        Context context(bytes);
        Loader_Sound loader(context.zone, *context.stream, context.load);
        auto* first = Ptr<Sound>(0xFFFFFFFEu);
        const auto* firstInfo = loader.Load(&first);
        auto* second = Ptr<Sound>();
        const auto* secondInfo = loader.Load(&second);
        REQUIRE(firstInfo != secondInfo);
        REQUIRE(first != second);
        auto* alias = Ptr<Sound>(0x30000001u);
        REQUIRE(loader.Load(&alias) == firstInfo);
        REQUIRE(alias == first);
        REQUIRE(context.input.pos == bytes.size());
    }
}

TEST_CASE("IW5 SpeakerMap uses any nonnull channel selector including zero counts", "[iw5][xbox][parser]")
{
    SECTION("an alias to a different host type is rejected")
    {
        Context context(FullGraph());
        Loader_Sound soundLoader(context.zone, *context.stream, context.load);
        auto* sound = Ptr<Sound>();
        REQUIRE(soundLoader.Load(&sound) != nullptr);
        Loader_SpeakerMap loader(context.zone, *context.stream, context.load);
        auto* wrongType = Ptr<SpeakerMap>(0x30000005u);
        REQUIRE_THROWS_AS(loader.Load(&wrongType), InvalidAssetLengthException);
        REQUIRE(context.input.pos == 847u);
    }
    for (const auto selector : {1u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x30000001u})
    {
        std::vector<std::uint8_t> bytes(40u, 0u);
        bytes[8u] = 1u;
        bytes[16u] = 0u;
        bytes[24u] = 2u;
        bytes[32u] = 3u;
        for (size_t i = 0u; i < 4u; ++i)
            Be(bytes, 12u + i * 8u, selector);
        for (unsigned i = 0u; i < 48u; ++i)
            bytes.push_back(static_cast<std::uint8_t>(i));
        Context context(bytes);
        Loader_SpeakerMap loader(context.zone, *context.stream, context.load);
        auto* speaker = Ptr<SpeakerMap>();
        REQUIRE_NOTHROW(loader.Load(&speaker));
        REQUIRE(speaker->name == nullptr);
        REQUIRE(context.input.pos == bytes.size());
        REQUIRE(speaker->channels[1].entries != nullptr);
        REQUIRE(speaker->channels[3].entries[23] == 47u);
        auto* alias = Ptr<SpeakerMap>(0x30000001u);
        REQUIRE_NOTHROW(loader.Load(&alias));
        REQUIRE(alias == speaker);
        REQUIRE(context.input.pos == bytes.size());
    }
}
