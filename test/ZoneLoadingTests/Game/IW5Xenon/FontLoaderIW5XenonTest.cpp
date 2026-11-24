#include "Cryptography.h"
#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/font/font_load_db.h"
#include "Loading/Exception/BlockOverflowException.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/Exception/InvalidLookupPositionException.h"
#include "Loading/Exception/InvalidOffsetBlockOffsetException.h"
#include "Loading/Exception/UnsupportedAssetTypeAtIndexException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class FontInput final : public ILoadingStream
    {
    public:
        explicit FontInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* destination, const size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("Font fixture exhausted");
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

    struct FontContext
    {
        explicit FontContext(std::vector<std::uint8_t> bytes,
                             const size_t tempSize = 1024u,
                             const size_t virtualSize = 0x10000u,
                             const std::array<size_t, MAX_XFILE_COUNT>* blockSizes = nullptr)
            : zone("font_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            static constexpr std::array<XBlockType, MAX_XFILE_COUNT> TYPES{
                XBlockType::BLOCK_TYPE_TEMP,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_RUNTIME,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_NORMAL,
            };
            const std::array<size_t, MAX_XFILE_COUNT> defaults{tempSize, 0x1000u, 0x1000u, virtualSize, 0x1000u, 0x1000u, 0x1000u};
            const auto& sizes = blockSizes ? *blockSizes : defaults;
            for (unsigned index = 0u; index < MAX_XFILE_COUNT; ++index)
            {
                auto block = std::make_unique<XBlock>("font", index, TYPES[index]);
                block->Alloc(sizes[index]);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        FontInput source;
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

    void AppendGlyph(
        std::vector<std::uint8_t>& bytes, const std::uint16_t letter, const std::uint8_t dx, const float s0, const float t0, const float s1, const float t1)
    {
        const auto start = bytes.size();
        bytes.resize(start + 24u, 0u);
        bytes[start + 0u] = static_cast<std::uint8_t>(letter >> 8u);
        bytes[start + 1u] = static_cast<std::uint8_t>(letter & 0xFFu);
        bytes[start + 2u] = 0u;
        bytes[start + 3u] = 232u;
        bytes[start + 4u] = dx;
        bytes[start + 5u] = 1u;
        bytes[start + 6u] = 2u;
        BeFloat(bytes, start + 0x08u, s0);
        BeFloat(bytes, start + 0x0Cu, t0);
        BeFloat(bytes, start + 0x10u, s1);
        BeFloat(bytes, start + 0x14u, t1);
    }

    void AppendName(std::vector<std::uint8_t>& bytes, const char* name)
    {
        bytes.insert(bytes.end(), name, name + std::strlen(name) + 1u);
    }

    std::vector<std::uint8_t> Root(const std::uint32_t fontName = 0xFFFFFFFFu,
                                   const std::uint32_t pixelHeight = 0x18u,
                                   const std::uint32_t glyphCount = 0u,
                                   const std::uint32_t material = 0u,
                                   const std::uint32_t glowMaterial = 0u,
                                   const std::uint32_t glyphs = 0u)
    {
        std::vector<std::uint8_t> bytes(24u, 0u);
        Be32(bytes, 0x00u, fontName);
        Be32(bytes, 0x04u, pixelHeight);
        Be32(bytes, 0x08u, glyphCount);
        Be32(bytes, 0x0Cu, material);
        Be32(bytes, 0x10u, glowMaterial);
        Be32(bytes, 0x14u, glyphs);
        return bytes;
    }

    Font* Following()
    {
        return reinterpret_cast<Font*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    }

} // namespace

TEST_CASE("IW5 Xenon Font reads a synthetic inline record with no Material dependency", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu, 0x18u, 2u, 0u, 0u, 0xFFFFFFFFu);
    AppendName(bytes, "fonts/test");
    AppendGlyph(bytes, 0x0041u, 9u, 0.5f, 0.25f, 0.75f, 0.125f);
    AppendGlyph(bytes, 0x0042u, 4u, -1.5f, 2.0f, 3.25f, -4.0f);

    FontContext context(bytes);
    Loader_Font loader(context.zone, *context.stream, context.load);
    auto* font = Following();
    const auto* info = loader.Load(&font);

    REQUIRE(info != nullptr);
    REQUIRE(context.source.position == bytes.size());
    REQUIRE(std::string(font->fontName) == "fonts/test");
    REQUIRE(font->pixelHeight == 0x18);
    REQUIRE(font->glyphCount == 2);
    REQUIRE(font->material == nullptr);
    REQUIRE(font->glowMaterial == nullptr);
    REQUIRE(font->glyphs != nullptr);
    REQUIRE(static_cast<std::uint32_t>(font->glyphs[0].letter) == 0x41u);
    REQUIRE(static_cast<std::uint32_t>(font->glyphs[0].dx) == 9u);
    REQUIRE(static_cast<std::uint32_t>(font->glyphs[0].pixelWidth) == 1u);
    REQUIRE(static_cast<std::uint32_t>(font->glyphs[0].pixelHeight) == 2u);
    REQUIRE(font->glyphs[0].s0 == 0.5f);
    REQUIRE(font->glyphs[0].t0 == 0.25f);
    REQUIRE(font->glyphs[0].s1 == 0.75f);
    REQUIRE(font->glyphs[0].t1 == 0.125f);
    REQUIRE(static_cast<std::uint32_t>(font->glyphs[1].letter) == 0x42u);
    REQUIRE(font->glyphs[1].s0 == -1.5f);
    REQUIRE(font->glyphs[1].t0 == 2.0f);
    REQUIRE(font->glyphs[1].s1 == 3.25f);
    REQUIRE(font->glyphs[1].t1 == -4.0f);
    REQUIRE(info->m_dependencies.empty());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
}

TEST_CASE("IW5 Xenon Font decodes common IEEE-754 big-endian values", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu, 0x18u, 1u, 0u, 0u, 0xFFFFFFFFu);
    AppendName(bytes, "fonts/ieee");
    AppendGlyph(bytes, 0x0041u, 9u, 0.5f, -1.5f, 3.25f, -4.0f);

    FontContext context(bytes);
    Loader_Font loader(context.zone, *context.stream, context.load);
    auto* font = Following();
    REQUIRE(loader.Load(&font) != nullptr);
    REQUIRE(font->glyphs != nullptr);
    REQUIRE(font->glyphs[0].s0 == 0.5f);
    REQUIRE(font->glyphs[0].t0 == -1.5f);
    REQUIRE(font->glyphs[0].s1 == 3.25f);
    REQUIRE(font->glyphs[0].t1 == -4.0f);
}

TEST_CASE("IW5 Xenon Font preserves a zero-count FOLLOWING glyph pointer", "[iw5][xbox][parser]")
{
    auto bytes = Root(0xFFFFFFFFu, 0x18u, 0u, 0u, 0u, 0xFFFFFFFFu);
    AppendName(bytes, "fonts/empty");

    FontContext context(bytes);
    Loader_Font loader(context.zone, *context.stream, context.load);
    auto* font = Following();
    REQUIRE(loader.Load(&font) != nullptr);
    REQUIRE(font->glyphCount == 0);
    REQUIRE(font->glyphs != nullptr);
    REQUIRE(context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x3000000Du))).Expect() == font->glyphs);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon Font shares an aliased glyph array and resolves insert asset pointers", "[iw5][xbox][parser]")
{
    SECTION("packed-offset glyph alias reuses the first array")
    {
        auto bytes = Root(0xFFFFFFFFu, 0x10u, 1u, 0u, 0u, 0xFFFFFFFFu);
        AppendName(bytes, "a"); // 2 bytes -> glyph array aligned to VIRTUAL offset 4
        AppendGlyph(bytes, 1u, 2u, 1.0f, 2.0f, 3.0f, 4.0f);
        const auto secondRoot = Root(0xFFFFFFFFu, 0x20u, 1u, 0u, 0u, 0x30000005u);
        bytes.insert(bytes.end(), secondRoot.begin(), secondRoot.end());
        AppendName(bytes, "b");

        FontContext context(bytes);
        Loader_Font loader(context.zone, *context.stream, context.load);
        auto* first = Following();
        REQUIRE(loader.Load(&first) != nullptr);
        auto* second = Following();
        const auto* secondInfo = loader.Load(&second);

        REQUIRE(secondInfo != nullptr);
        REQUIRE(context.source.position == bytes.size());
        REQUIRE(second->glyphs == first->glyphs);
        REQUIRE(static_cast<std::uint32_t>(second->glyphs[0].letter) == 1u);
        REQUIRE(std::string(second->fontName) == "b");
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
    }

    SECTION("INSERT asset pointer preserves the first registration")
    {
        auto bytes = Root(0xFFFFFFFFu, 0x10u, 0u, 0u, 0u, 0u);
        AppendName(bytes, "font_a");

        FontContext context(bytes);
        Loader_Font loader(context.zone, *context.stream, context.load);
        auto* inserted = reinterpret_cast<Font*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
        const auto* firstInfo = loader.Load(&inserted);
        REQUIRE(firstInfo != nullptr);
        const auto consumed = context.source.position;

        auto* alias = reinterpret_cast<Font*>(static_cast<std::uintptr_t>(0x30000001u));
        const auto* secondInfo = loader.Load(&alias);
        REQUIRE(secondInfo == firstInfo);
        REQUIRE(alias == inserted);
        REQUIRE(context.source.position == consumed);
        REQUIRE(std::string(alias->fontName) == "font_a");
    }
}

TEST_CASE("IW5 Xenon Font rejects malformed roots and selectors", "[iw5][xbox][parser]")
{
    SECTION("truncated roots fail before registering")
    {
        const auto complete = Root(0xFFFFFFFFu, 0x18u, 0u, 0u, 0u, 0u);
        for (const auto size : {0u, 1u, 23u})
        {
            INFO(size);
            FontContext context(std::vector<std::uint8_t>(complete.begin(), complete.begin() + size));
            Loader_Font loader(context.zone, *context.stream, context.load);
            auto* font = Following();
            REQUIRE_THROWS_AS(loader.Load(&font), std::out_of_range);
            REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        }
    }

    SECTION("null fontName is rejected")
    {
        auto bytes = Root(0u);
        FontContext context(bytes);
        Loader_Font loader(context.zone, *context.stream, context.load);
        auto* font = Following();
        REQUIRE_THROWS_AS(loader.Load(&font), InvalidAssetLengthException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }

    SECTION("negative and oversized glyph counts are rejected")
    {
        for (const auto count : {0x80000000u, 0xFFFFFFFFu, 0x7FFFFFFFu})
        {
            INFO(count);
            auto bytes = Root(0xFFFFFFFFu, 0x10u, count, 0u, 0u, 0xFFFFFFFFu);
            AppendName(bytes, "f");
            FontContext context(bytes);
            Loader_Font loader(context.zone, *context.stream, context.load);
            auto* font = Following();
            REQUIRE_THROWS_AS(loader.Load(&font), InvalidAssetLengthException);
            REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        }
    }

    SECTION("unregistered glyph offset fails closed")
    {
        auto bytes = Root(0xFFFFFFFFu, 0x10u, 1u, 0u, 0u, 0x30000005u);
        AppendName(bytes, "f");
        FontContext context(bytes);
        Loader_Font loader(context.zone, *context.stream, context.load);
        auto* font = Following();
        REQUIRE_THROWS_AS(loader.Load(&font), InvalidLookupPositionException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }

    SECTION("truncated glyph array fails closed")
    {
        auto bytes = Root(0xFFFFFFFFu, 0x10u, 4u, 0u, 0u, 0xFFFFFFFFu);
        AppendName(bytes, "f");
        AppendGlyph(bytes, 1u, 1u, 0.0f, 0.0f, 0.0f, 0.0f);
        FontContext context(bytes);
        Loader_Font loader(context.zone, *context.stream, context.load);
        auto* font = Following();
        REQUIRE_THROWS_AS(loader.Load(&font), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }

    SECTION("root block overflow is reported")
    {
        auto bytes = Root();
        FontContext context(bytes, 12u);
        Loader_Font loader(context.zone, *context.stream, context.load);
        auto* font = Following();
        REQUIRE_THROWS_AS(loader.Load(&font), BlockOverflowException);
        REQUIRE(context.source.position == 0u);
    }

    SECTION("null asset consumes nothing")
    {
        FontContext context({});
        Loader_Font loader(context.zone, *context.stream, context.load);
        Font* font = nullptr;
        REQUIRE(loader.Load(&font) == nullptr);
        REQUIRE(context.source.position == 0u);
    }
}

TEST_CASE("IW5 Xenon asset table dispatch handles Font at ID 0x16", "[iw5][xbox][parser]")
{
    auto record = Root(0xFFFFFFFFu, 0x18u, 0u, 0u, 0u, 0u);
    AppendName(record, "fonts/dispatch");

    std::vector<std::uint8_t> bytes(16u, 0u);
    Be32(bytes, 8u, 1u);
    Be32(bytes, 12u, 0xFFFFFFFFu);
    const auto tableEntry = bytes.size();
    bytes.resize(tableEntry + 8u, 0u);
    Be32(bytes, tableEntry, static_cast<std::uint32_t>(ASSET_TYPE_FONT));
    Be32(bytes, tableEntry + 4u, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), record.begin(), record.end());

    FontContext context(bytes);
    ContentLoader loader(context.zone, *context.stream, context.load);
    REQUIRE_NOTHROW(loader.Load());
    REQUIRE(context.source.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_FONT, "fonts/dispatch") != nullptr);
}
