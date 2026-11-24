#include "Cryptography.h"
#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/image/image_load_db.h"
#include "Loading/Exception/BlockOverflowException.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <array>
#include <bit>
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
    class ImageInput final : public ILoadingStream
    {
    public:
        explicit ImageInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* dst, size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("image test source exhausted");
            std::memcpy(dst, data.data() + position, count);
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

    struct ImageContext
    {
        explicit ImageContext(std::vector<std::uint8_t> bytes)
            : zone("image_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("image", i, type);
                block->Alloc(65536u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        ImageInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Be32(std::vector<std::uint8_t>& bytes, size_t at, std::uint32_t value)
    {
        for (size_t i = 0; i < 4u; ++i)
            bytes[at + i] = static_cast<std::uint8_t>(value >> (24u - i * 8u));
    }

    std::vector<std::uint8_t> ImageBytes(std::uint8_t selector, std::uint32_t count, std::uint32_t pointer)
    {
        std::vector<std::uint8_t> data(112u, 0);
        data[0x39] = selector;
        Be32(data, 0x3C, count);
        Be32(data, 0x48, pointer);
        Be32(data, 0x6C, 0xFFFFFFFFu);
        data.insert(data.end(), {'i', 'm', 'g', 0});
        return data;
    }

} // namespace

TEST_CASE("IW5 Xenon Image runtime storage adds no serialized pixel bytes", "[iw5][xbox][parser]")
{
    auto bytes = ImageBytes(11u, 13u, 1u);
    bytes.push_back(0xA5u); // next source record, not image pixel data
    ImageContext context(bytes);
    context.stream->PushBlock(XFILE_BLOCK_RUNTIME);
    auto* preceding = context.stream->Alloc<std::uint8_t>(1u);
    context.stream->Load(preceding, 3u);
    context.stream->PopBlock();
    auto* image = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_Image loader(context.zone, *context.stream, context.load);
    loader.Load(&image);
    REQUIRE(context.source.position == 116u);
    REQUIRE(context.source.data[context.source.position] == 0xA5u);
    REQUIRE(image->pixels == context.blocks[XFILE_BLOCK_RUNTIME]->m_buffer.get() + 4096u);
    REQUIRE(std::all_of(image->pixels,
                        image->pixels + 13u,
                        [](auto byte)
                        {
                            return byte == 0u;
                        }));
    REQUIRE(image->byteCountPlus3C == 13u);
}

TEST_CASE("IW5 Xenon Image inserts aliases and keeps null payload counts", "[iw5][xbox][parser]")
{
    ImageContext context(ImageBytes(2u, 1024u, 0u));
    auto* image = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    Loader_Image loader(context.zone, *context.stream, context.load);
    auto* first = loader.Load(&image);
    auto* alias = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0x30000001u));
    auto* second = loader.Load(&alias);
    REQUIRE(first == second);
    REQUIRE(alias == image);
    REQUIRE(image->pixels == nullptr);
    REQUIRE(image->byteCountPlus3C == 1024u);
    REQUIRE(context.source.position == 116u);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
}

TEST_CASE("IW5 Xenon Image refuses truncated bodies and excessive block lengths", "[iw5][xbox][parser]")
{
    auto bytes = ImageBytes(2u, 4u, 1u);
    bytes.insert(bytes.end(), {1, 2, 3, 4});
    for (size_t length : {111u, 115u, 119u})
    {
        ImageContext context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + length));
        auto* image = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_Image loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&image), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
    ImageContext context(ImageBytes(2u, 65537u, 1u));
    auto* image = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_Image loader(context.zone, *context.stream, context.load);
    REQUIRE_THROWS_AS(loader.Load(&image), BlockOverflowException);
    REQUIRE(context.source.position == 116u);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon Image alias metadata follows object identity after name reuse", "[iw5][xbox][parser]")
{
    auto bytes = ImageBytes(2u, 1024u, 0u);
    const auto secondBytes = ImageBytes(2u, 2048u, 0u);
    bytes.insert(bytes.end(), secondBytes.begin(), secondBytes.end());
    ImageContext context(bytes);
    Loader_Image loader(context.zone, *context.stream, context.load);
    auto* first = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    const auto* firstInfo = loader.Load(&first);
    auto* second = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    const auto* secondInfo = loader.Load(&second);
    REQUIRE(first != second);
    REQUIRE(firstInfo != secondInfo);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_IMAGE, "img") == secondInfo);
    auto* alias = reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0x30000001u));
    const auto* aliasInfo = loader.Load(&alias);
    REQUIRE(alias == first);
    REQUIRE(alias->byteCountPlus3C == 1024u);
    REQUIRE(aliasInfo == firstInfo);
    REQUIRE(context.source.position == bytes.size());
}

namespace
{
    // Streamed-image table records (12 bytes each: file index, start, end), language-major.
    std::vector<std::uint8_t> StreamRecords(const unsigned languages, const unsigned images)
    {
        std::vector<std::uint8_t> table(12u * 4u * images * languages, 0u);
        for (unsigned language = 0u; language < languages; ++language)
            for (unsigned record = 0u; record < 4u * images; ++record)
            {
                const auto at = (language * 4u * images + record) * 12u;
                Be32(table, at, 1u + language);
                Be32(table, at + 4u, 0x1000u * record);
                Be32(table, at + 8u, 0x1000u * record + 0x100u + language);
            }
        return table;
    }

    void UseStreamTable(LoadContext& load, const std::uint32_t flags, const unsigned images)
    {
        load.m_file_language_context.emplace(flags);
        load.m_image_stream_languages = static_cast<unsigned>(std::popcount(flags & 0x7FFFu));
        load.m_image_stream_count = 4u * images;
        load.m_image_stream_table = StreamRecords(load.m_image_stream_languages, images);
    }

    std::vector<std::uint8_t> CachedImageBytes(const std::uint8_t cached, const char* name)
    {
        std::vector<std::uint8_t> data(112u, 0);
        data[0x47] = cached;
        Be32(data, 0x6C, 0xFFFFFFFFu);
        for (const auto* c = name; *c; ++c)
            data.push_back(static_cast<std::uint8_t>(*c));
        data.push_back(0u);
        return data;
    }

    Image* Following()
    {
        return reinterpret_cast<Image*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    }
} // namespace

TEST_CASE("IW5 Xenon Image takes four streamed-image records per cached image in link order", "[iw5][xbox][parser]")
{
    auto bytes = CachedImageBytes(1u, "first");
    const auto second = CachedImageBytes(1u, "second");
    bytes.insert(bytes.end(), second.begin(), second.end());
    ImageContext context(bytes);
    UseStreamTable(context.load, 0x1u, 2u);

    Loader_Image loader(context.zone, *context.stream, context.load);
    auto* a = Following();
    loader.Load(&a);
    auto* b = Following();
    loader.Load(&b);

    REQUIRE(context.load.m_image_stream_next == 2u);
    REQUIRE(a->streamFileNames != nullptr);
    REQUIRE(a->streamLanguageFlags == 0x1u);
    REQUIRE(std::memcmp(a->streamFileNames, context.load.m_image_stream_table.data(), 48u) == 0);
    REQUIRE(std::memcmp(b->streamFileNames, context.load.m_image_stream_table.data() + 48u, 48u) == 0);
}

TEST_CASE("IW5 Xenon Image keeps each language block of its streamed-image records", "[iw5][xbox][parser]")
{
    auto bytes = CachedImageBytes(1u, "first");
    const auto second = CachedImageBytes(1u, "second");
    bytes.insert(bytes.end(), second.begin(), second.end());
    ImageContext context(bytes);
    UseStreamTable(context.load, 0x21u, 2u); // english + british: two language blocks of 8 records

    Loader_Image loader(context.zone, *context.stream, context.load);
    auto* a = Following();
    loader.Load(&a);
    auto* b = Following();
    loader.Load(&b);

    const auto* table = context.load.m_image_stream_table.data();
    REQUIRE(std::memcmp(b->streamFileNames, table + 48u, 48u) == 0);             // block 0, image 1
    REQUIRE(std::memcmp(b->streamFileNames + 48u, table + 96u + 48u, 48u) == 0); // block 1, image 1
}

TEST_CASE("IW5 Xenon Image skips uncached images and default references when taking records", "[iw5][xbox][parser]")
{
    auto bytes = CachedImageBytes(0u, "plain");
    const auto reference = CachedImageBytes(1u, ",default");
    const auto streamed = CachedImageBytes(1u, "streamed");
    bytes.insert(bytes.end(), reference.begin(), reference.end());
    bytes.insert(bytes.end(), streamed.begin(), streamed.end());
    ImageContext context(bytes);
    UseStreamTable(context.load, 0x1u, 1u);

    Loader_Image loader(context.zone, *context.stream, context.load);
    auto* plain = Following();
    loader.Load(&plain);
    auto* defaultReference = Following();
    loader.Load(&defaultReference);
    auto* image = Following();
    loader.Load(&image);

    REQUIRE(plain->streamFileNames == nullptr);
    REQUIRE(defaultReference->streamFileNames == nullptr);
    REQUIRE(image->streamFileNames != nullptr);
    REQUIRE(context.load.m_image_stream_next == 1u);
}

TEST_CASE("IW5 Xenon Image refuses a cached image beyond the streamed-image table", "[iw5][xbox][parser]")
{
    auto bytes = CachedImageBytes(1u, "first");
    const auto second = CachedImageBytes(1u, "second");
    bytes.insert(bytes.end(), second.begin(), second.end());
    ImageContext context(bytes);
    UseStreamTable(context.load, 0x1u, 1u); // records for one image only

    Loader_Image loader(context.zone, *context.stream, context.load);
    auto* a = Following();
    loader.Load(&a);
    auto* b = Following();
    REQUIRE_THROWS_AS(loader.Load(&b), InvalidAssetLengthException);
}
