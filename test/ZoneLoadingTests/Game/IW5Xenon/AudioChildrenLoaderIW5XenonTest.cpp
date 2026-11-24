#include "Cryptography.h"
#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/loadedsound/loadedsound_load_db.h"
#include "Game/IW5Xenon/XAssets/soundcurve/soundcurve_load_db.h"
#include "Loading/Exception/BlockOverflowException.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/Exception/UnexpectedEndOfFileException.h"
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
#include <stdexcept>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class AudioInput final : public ILoadingStream
    {
    public:
        explicit AudioInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* dst, size_t count) override
        {
            if (partialReads)
                count = std::min({count, data.size() - position, size_t{3u}});
            if (count > data.size() - position)
                throw std::out_of_range("Audio fixture exhausted");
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
        bool partialReads = false;
    };

    struct AudioContext
    {
        explicit AudioContext(std::vector<std::uint8_t> bytes, size_t tempSize = 4096u, size_t largeSize = 0u)
            : zone("audio_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("audio", i, type);
                block->Alloc(i == XFILE_BLOCK_TEMP ? tempSize : i == XFILE_BLOCK_LARGE && largeSize ? largeSize : source.data.size() + 16384u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        AudioInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Be32(std::vector<std::uint8_t>& data, size_t offset, std::uint32_t value)
    {
        for (size_t i = 0u; i < 4u; ++i)
            data[offset + i] = static_cast<std::uint8_t>(value >> (24u - i * 8u));
    }

    std::uint32_t U32(const std::vector<std::uint8_t>& data, size_t offset)
    {
        return (std::uint32_t(data.at(offset)) << 24u) | (std::uint32_t(data.at(offset + 1u)) << 16u) | (std::uint32_t(data.at(offset + 2u)) << 8u)
               | data.at(offset + 3u);
    }

    template<typename T> T* Encoded(std::uint32_t value = 0xFFFFFFFFu)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(value));
    }

    std::vector<std::uint8_t> CurveRoot()
    {
        std::vector<std::uint8_t> bytes(136u);
        for (size_t i = 4u; i < bytes.size(); ++i)
            bytes[i] = static_cast<std::uint8_t>(i);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        bytes.insert(bytes.end(), {'c', 0});
        return bytes;
    }

    std::vector<std::uint8_t> LoadedRoot(bool children = true, std::uint32_t selector = 1u)
    {
        std::vector<std::uint8_t> bytes(160u);
        for (size_t i = 12u; i < 0x58u; ++i)
            bytes[i] = static_cast<std::uint8_t>(i);
        for (size_t i = 0x5Cu; i < 0x98u; ++i)
            bytes[i] = static_cast<std::uint8_t>(i + 17u);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        Be32(bytes, 4u, children ? selector : 0u);
        Be32(bytes, 8u, 3u);
        Be32(bytes, 0x58u, children ? selector : 0u);
        Be32(bytes, 0x98u, 2u);
        Be32(bytes, 0x9Cu, children ? selector : 0u);
        bytes.insert(bytes.end(), {'s', 0});
        if (children)
            bytes.insert(bytes.end(), {0xA1, 0xB2, 0xC3, 0xD4, 1, 2, 3, 4, 0xF1, 0xE2, 0xD3, 0xC4});
        return bytes;
    }

    size_t VerifyLoaded(const LoadedSound& sound, const std::vector<std::uint8_t>& bytes)
    {
        size_t pos = 160u;
        const auto* sourceName = reinterpret_cast<const char*>(bytes.data() + pos);
        REQUIRE(std::string(sound.name) == sourceName);
        pos += std::strlen(sourceName) + 1u;
        REQUIRE(sound.payloadSize == U32(bytes, 8u));
        REQUIRE(std::memcmp(sound.opaque0C, bytes.data() + 12u, 76u) == 0);
        REQUIRE(std::memcmp(sound.opaque5C, bytes.data() + 0x5Cu, 60u) == 0);
        REQUIRE(sound.wordCount98 == U32(bytes, 0x98u));
        REQUIRE(bool(sound.payload) == bool(U32(bytes, 4u)));
        if (sound.payload)
        {
            REQUIRE(pos + sound.payloadSize <= bytes.size());
            REQUIRE(std::memcmp(sound.payload, bytes.data() + pos, sound.payloadSize) == 0);
            pos += sound.payloadSize;
        }
        REQUIRE(bool(sound.marker) == bool(U32(bytes, 0x58u)));
        if (sound.marker)
        {
            REQUIRE(*sound.marker == bytes.at(pos));
            ++pos;
        }
        REQUIRE(bool(sound.words9C) == bool(U32(bytes, 0x9Cu)));
        if (sound.words9C)
        {
            for (size_t i = 0u; i < sound.wordCount98; ++i)
                REQUIRE(sound.words9C[i] == U32(bytes, pos + i * 4u));
            pos += size_t(sound.wordCount98) * 4u;
        }
        return pos;
    }
} // namespace

TEST_CASE("IW5 Xenon LoadedSound routes all nonnull payload selectors without source padding", "[iw5][xbox][parser]")
{
    for (const auto selector : {1u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x30000001u})
    {
        INFO(selector);
        auto bytes = LoadedRoot(true, selector);
        const auto second = LoadedRoot(true, selector);
        bytes.insert(bytes.end(), second.begin(), second.end());
        AudioContext context(bytes);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* first = Encoded<LoadedSound>();
        auto* next = Encoded<LoadedSound>();
        REQUIRE(loader.Load(&first) != nullptr);
        REQUIRE(context.source.position == 174u);
        REQUIRE(loader.Load(&next) != nullptr);
        REQUIRE(context.source.position == 348u);
        REQUIRE(first->payload == context.blocks[XFILE_BLOCK_LARGE]->m_buffer.get());
        REQUIRE(next->payload == context.blocks[XFILE_BLOCK_LARGE]->m_buffer.get() + 2048u);
        REQUIRE(first->marker == context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + 2u);
        REQUIRE(reinterpret_cast<std::uint8_t*>(first->words9C) == context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + 4u);
        REQUIRE(VerifyLoaded(*first, second) == 174u);
        REQUIRE(VerifyLoaded(*next, second) == 174u);
    }
}

TEST_CASE("IW5 Xenon audio INSERT aliases preserve exact metadata across duplicate names", "[iw5][xbox][parser]")
{
    SECTION("LoadedSound")
    {
        auto bytes = LoadedRoot(false);
        auto secondBytes = bytes;
        secondBytes[12u] ^= 0xFFu;
        bytes.insert(bytes.end(), secondBytes.begin(), secondBytes.end());
        AudioContext context(bytes);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* first = Encoded<LoadedSound>(0xFFFFFFFEu);
        const auto* firstInfo = loader.Load(&first);
        auto* second = Encoded<LoadedSound>();
        const auto* secondInfo = loader.Load(&second);
        REQUIRE(first != second);
        REQUIRE(firstInfo != secondInfo);
        auto* alias = Encoded<LoadedSound>(0x30000001u);
        REQUIRE(loader.Load(&alias) == firstInfo);
        REQUIRE(alias == first);
        REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_LOADED_SOUND, "s") == secondInfo);
        REQUIRE(context.source.position == bytes.size());
    }
    SECTION("SoundCurve")
    {
        auto bytes = CurveRoot();
        auto secondBytes = bytes;
        secondBytes[4u] ^= 0xFFu;
        bytes.insert(bytes.end(), secondBytes.begin(), secondBytes.end());
        AudioContext context(bytes);
        Loader_SoundCurve loader(context.zone, *context.stream, context.load);
        auto* first = Encoded<SoundCurve>(0xFFFFFFFEu);
        const auto* firstInfo = loader.Load(&first);
        auto* second = Encoded<SoundCurve>();
        const auto* secondInfo = loader.Load(&second);
        REQUIRE(first != second);
        REQUIRE(firstInfo != secondInfo);
        auto* alias = Encoded<SoundCurve>(0x30000001u);
        REQUIRE(loader.Load(&alias) == firstInfo);
        REQUIRE(alias == first);
        REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_SOUND_CURVE, "c") == secondInfo);
        REQUIRE(context.source.position == bytes.size());
    }
}

TEST_CASE("IW5 Xenon audio children reject truncated records before asset registration", "[iw5][xbox][parser]")
{
    const auto sound = LoadedRoot();
    for (size_t cut = 0u; cut < sound.size(); ++cut)
    {
        INFO(cut);
        AudioContext context(std::vector<std::uint8_t>(sound.begin(), sound.begin() + cut));
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE_THROWS_AS(loader.Load(&asset), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    const auto curve = CurveRoot();
    for (size_t cut = 0u; cut < curve.size(); ++cut)
    {
        INFO(cut);
        AudioContext context(std::vector<std::uint8_t>(curve.begin(), curve.begin() + cut));
        Loader_SoundCurve loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<SoundCurve>();
        REQUIRE_THROWS_AS(loader.Load(&asset), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon audio children check destination capacity and excessive lengths", "[iw5][xbox][parser]")
{
    SECTION("short TEMP root")
    {
        AudioContext context(LoadedRoot(), 159u);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE_THROWS_AS(loader.Load(&asset), BlockOverflowException);
        REQUIRE(context.source.position == 0u);
    }
    SECTION("short curve root")
    {
        AudioContext context(CurveRoot(), 135u);
        Loader_SoundCurve loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<SoundCurve>();
        REQUIRE_THROWS_AS(loader.Load(&asset), BlockOverflowException);
        REQUIRE(context.source.position == 0u);
    }
    SECTION("short LARGE payload")
    {
        AudioContext context(LoadedRoot(), 4096u, 2u);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE_THROWS_AS(loader.Load(&asset), BlockOverflowException);
        REQUIRE(context.source.position == 162u);
    }
    SECTION("excessive payload length")
    {
        auto bytes = LoadedRoot();
        Be32(bytes, 8u, 0xFFFFFFFFu);
        AudioContext context(bytes);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE_THROWS_AS(loader.Load(&asset), BlockOverflowException);
        REQUIRE(context.source.position == 162u);
    }
    SECTION("excessive word count")
    {
        auto bytes = LoadedRoot();
        Be32(bytes, 0x98u, 0xFFFFFFFFu);
        AudioContext context(bytes);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(context.source.position == 166u);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon audio null selectors and zero-length payloads preserve source contract", "[iw5][xbox][parser]")
{
    SECTION("null assets")
    {
        AudioContext context({});
        Loader_LoadedSound sound(context.zone, *context.stream, context.load);
        Loader_SoundCurve curve(context.zone, *context.stream, context.load);
        LoadedSound* s = nullptr;
        SoundCurve* c = nullptr;
        REQUIRE(sound.Load(&s) == nullptr);
        REQUIRE(curve.Load(&c) == nullptr);
        REQUIRE(context.source.position == 0u);
    }
    SECTION("null payloads retain nonzero counts without reading")
    {
        const auto bytes = LoadedRoot(false);
        AudioContext context(bytes);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE(loader.Load(&asset) != nullptr);
        REQUIRE(VerifyLoaded(*asset, bytes) == bytes.size());
        REQUIRE(context.source.position == bytes.size());
    }
    SECTION("nonnull zero-length arrays")
    {
        auto bytes = LoadedRoot(false);
        Be32(bytes, 4u, 1u);
        Be32(bytes, 8u, 0u);
        Be32(bytes, 0x9Cu, 1u);
        Be32(bytes, 0x98u, 0u);
        AudioContext context(bytes);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE(loader.Load(&asset) != nullptr);
        REQUIRE(asset->payload != nullptr);
        REQUIRE(asset->words9C != nullptr);
        REQUIRE(context.source.position == bytes.size());
    }
    SECTION("null names rejected")
    {
        auto bytes = LoadedRoot(false);
        Be32(bytes, 0u, 0u);
        AudioContext context(bytes);
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        auto curveBytes = CurveRoot();
        Be32(curveBytes, 0u, 0u);
        AudioContext curveContext(curveBytes);
        Loader_SoundCurve curve(curveContext.zone, *curveContext.stream, curveContext.load);
        auto* c = Encoded<SoundCurve>();
        REQUIRE_THROWS_AS(curve.Load(&c), InvalidAssetLengthException);
    }
}

TEST_CASE("IW5 Xenon content dispatch reconstructs SoundCurve and LoadedSound and table aliases", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> bytes(48u, 0u);
    Be32(bytes, 8u, 4u);
    Be32(bytes, 12u, 0xFFFFFFFFu);
    Be32(bytes, 16u, 10u);
    Be32(bytes, 20u, 0xFFFFFFFFu);
    Be32(bytes, 24u, 11u);
    Be32(bytes, 28u, 0xFFFFFFFFu);
    Be32(bytes, 32u, 10u);
    Be32(bytes, 36u, 0x30000005u);
    Be32(bytes, 40u, 11u);
    Be32(bytes, 44u, 0x3000000Du);
    const auto curve = CurveRoot();
    const auto sound = LoadedRoot();
    bytes.insert(bytes.end(), curve.begin(), curve.end());
    bytes.insert(bytes.end(), sound.begin(), sound.end());
    AudioContext context(bytes);
    ContentLoader loader(context.zone, *context.stream, context.load);
    REQUIRE_NOTHROW(loader.Load());
    REQUIRE(context.source.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
    const auto* c = context.zone.m_pools.GetAsset(ASSET_TYPE_SOUND_CURVE, "c");
    const auto* s = context.zone.m_pools.GetAsset(ASSET_TYPE_LOADED_SOUND, "s");
    REQUIRE(c != nullptr);
    REQUIRE(s != nullptr);
    REQUIRE(context.stream->ConvertOffsetToAliasLookup(Encoded<SoundCurve>(0x30000015u)) == c->m_ptr);
    REQUIRE(context.stream->ConvertOffsetToAliasLookup(Encoded<LoadedSound>(0x3000001Du)) == s->m_ptr);
}

TEST_CASE("IW5 stream rejects a zero-byte EOF read", "[iw5][xbox][parser][audio-short-read]")
{
    AudioContext context({});
    context.source.partialReads = true;
    std::uint8_t byte = 0xA5u;
    REQUIRE_THROWS_AS(context.stream->LoadDataRaw(&byte, 1u), UnexpectedEndOfFileException);
    REQUIRE(byte == 0xA5u);
}

TEST_CASE("IW5 audio readers accumulate partial reads and reject real stream EOF", "[iw5][xbox][parser][audio-short-read]")
{
    const auto sound = LoadedRoot();
    const auto curve = CurveRoot();
    for (size_t cut = 0u; cut <= sound.size(); ++cut)
    {
        INFO(cut);
        AudioContext context(std::vector<std::uint8_t>(sound.begin(), sound.begin() + cut));
        context.source.partialReads = true;
        Loader_LoadedSound loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<LoadedSound>();
        if (cut < sound.size())
        {
            REQUIRE_THROWS_AS(loader.Load(&asset), UnexpectedEndOfFileException);
            REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        }
        else
        {
            REQUIRE(loader.Load(&asset) != nullptr);
            REQUIRE(VerifyLoaded(*asset, sound) == sound.size());
        }
        REQUIRE(context.source.position == cut);
    }
    for (size_t cut = 0u; cut <= curve.size(); ++cut)
    {
        INFO(cut);
        AudioContext context(std::vector<std::uint8_t>(curve.begin(), curve.begin() + cut));
        context.source.partialReads = true;
        Loader_SoundCurve loader(context.zone, *context.stream, context.load);
        auto* asset = Encoded<SoundCurve>();
        if (cut < curve.size())
        {
            REQUIRE_THROWS_AS(loader.Load(&asset), UnexpectedEndOfFileException);
            REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        }
        else
        {
            REQUIRE(loader.Load(&asset) != nullptr);
            REQUIRE(std::memcmp(stored_values::FromSoundCurve(*asset).data() + 4u, curve.data() + 4u, 132u) == 0);
            REQUIRE(std::string(asset->name) == "c");
        }
        REQUIRE(context.source.position == cut);
    }
}

TEST_CASE("IW5 stream accumulates partial fills raw reads and appends", "[iw5][xbox][parser][audio-short-read]")
{
    const std::vector<std::uint8_t> bytes{1, 2, 3, 4, 5, 6, 7, 8};
    SECTION("raw reads")
    {
        AudioContext context(bytes);
        context.source.partialReads = true;
        std::array<std::uint8_t, 8u> result{};
        context.stream->LoadDataRaw(result.data(), result.size());
        REQUIRE(std::memcmp(result.data(), bytes.data(), bytes.size()) == 0);
    }
    SECTION("unblocked LoadDataInBlock")
    {
        AudioContext context(bytes);
        context.source.partialReads = true;
        std::array<std::uint8_t, 8u> result{};
        context.stream->LoadDataInBlock(result.data(), result.size());
        REQUIRE(std::memcmp(result.data(), bytes.data(), bytes.size()) == 0);
    }
    SECTION("raw and blocked fill append")
    {
        for (const bool inBlock : {false, true})
        {
            AudioContext context(bytes);
            context.source.partialReads = true;
            if (inBlock)
                context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
            context.stream->LoadWithFill(4u);
            const auto fill = context.stream->AppendToFill(4u);
            std::array<std::uint8_t, 8u> result{};
            std::memcpy(result.data(), fill.BlockBuffer(0u), result.size());
            REQUIRE(std::memcmp(result.data(), bytes.data(), bytes.size()) == 0);
            REQUIRE(context.source.position == bytes.size());
            if (inBlock)
                context.stream->PopBlock();
        }
    }
    SECTION("short raw fill and append reject EOF")
    {
        AudioContext context({1u, 2u, 3u});
        context.source.partialReads = true;
        REQUIRE_THROWS_AS(context.stream->LoadWithFill(4u), UnexpectedEndOfFileException);
        AudioContext appended({1u, 2u, 3u, 4u, 5u});
        appended.source.partialReads = true;
        appended.stream->LoadWithFill(4u);
        REQUIRE_THROWS_AS(appended.stream->AppendToFill(4u), UnexpectedEndOfFileException);
    }
}
