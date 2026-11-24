#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/glassworld/glassworld_load_db_xenon.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class GlassInput final : public ILoadingStream
    {
    public:
        explicit GlassInput(std::vector<std::uint8_t> bytes)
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
        size_t position = 0u;
    };

    struct Context
    {
        explicit Context(std::vector<std::uint8_t> bytes, const bool aliasSpace = false)
            : zone("glassworld", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                auto block = std::make_unique<XBlock>("glassworld", i, i == XFILE_BLOCK_TEMP ? XBlockType::BLOCK_TYPE_TEMP : XBlockType::BLOCK_TYPE_NORMAL);
                block->Alloc(std::max(aliasSpace ? size_t{0x700000u} : size_t{16384u}, input.data.size() * 2u + 4096u));
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, input, zone.Memory(), std::nullopt);
        }

        void SeedAlias(const std::uint32_t selector)
        {
            const auto offset = (static_cast<std::uintptr_t>(selector) - 1u) & 0x0FFFFFFFu;
            constexpr char label[] = "corpus_glassworld";
            REQUIRE(offset + sizeof(label) <= blocks[XFILE_BLOCK_VIRTUAL]->m_buffer_size);
            auto* slot = blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + offset;
            std::memcpy(slot, label, sizeof(label));
        }

        Zone zone;
        LoadContext load;
        GlassInput input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void PutBe32(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint32_t value)
    {
        for (size_t i = 0; i < 4u; ++i)
            bytes[offset + i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
    }

    void PutBe16(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint16_t value)
    {
        bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value);
    }

    GlassWorld* Following()
    {
        return reinterpret_cast<GlassWorld*>(std::uintptr_t{0xFFFFFFFFu});
    }

    std::vector<std::uint8_t> SyntheticFixture()
    {
        std::vector<std::uint8_t> bytes;
        bytes.resize(8u + 6u + 128u + 24u + 12u + 11u + 4u, 0u);
        PutBe32(bytes, 0u, 0xFFFFFFFFu);
        PutBe32(bytes, 4u, 0xFFFFFFFFu);
        std::memcpy(bytes.data() + 8u, "world\0", 6u);

        const size_t data = 14u;
        PutBe32(bytes, data + 0u, 0xFFFFFFFFu);
        PutBe32(bytes, data + 4u, 2u);
        PutBe16(bytes, data + 8u, 0x1234u);
        PutBe16(bytes, data + 10u, 0x5678u);
        PutBe32(bytes, data + 12u, 1u);
        PutBe32(bytes, data + 16u, 0xFFFFFFFFu);

        const size_t pieces = data + 128u;
        PutBe16(bytes, pieces + 0u, 0x0102u);
        PutBe16(bytes, pieces + 2u, 0x0304u);
        PutBe32(bytes, pieces + 4u, 0xFFEEDDCCu);
        bytes[pieces + 8u] = 0xA5u;
        bytes[pieces + 9u] = 0x12u;
        bytes[pieces + 10u] = 0x34u;
        PutBe16(bytes, pieces + 12u, 0x0506u);
        PutBe16(bytes, pieces + 14u, 0x0708u);
        PutBe32(bytes, pieces + 16u, 0x01020304u);
        bytes[pieces + 20u] = 0x5Au;
        bytes[pieces + 21u] = 0x56u;
        bytes[pieces + 22u] = 0x78u;

        const size_t names = pieces + 24u;
        PutBe32(bytes, names + 0u, 0xFFFFFFFFu);
        PutBe16(bytes, names + 4u, 0x0042u);
        PutBe16(bytes, names + 6u, 2u);
        PutBe32(bytes, names + 8u, 0xFFFFFFFFu);
        std::memcpy(bytes.data() + names + 12u, "glass_name\0", 11u);
        PutBe16(bytes, names + 23u, 0u);
        PutBe16(bytes, names + 25u, 1u);
        return bytes;
    }

} // namespace

TEST_CASE("IW5 Xenon GlassWorld decodes native roots, names, pieces, and uint16 indices", "[iw5][xbox][parser]")
{
    for (const auto selector : {1u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x30000001u})
    {
        CAPTURE(selector);
        auto bytes = SyntheticFixture();
        PutBe32(bytes, 4u, selector);
        Context context(bytes);
        Loader_GlassWorld loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE(loader.Load(&asset) != nullptr);
        REQUIRE(asset->name != nullptr);
        REQUIRE(std::string(asset->name) == "world");
        REQUIRE(asset->g_glassData != nullptr);
        REQUIRE(asset->g_glassData->pieceCount == 2u);
        REQUIRE(asset->g_glassData->damageToWeaken == 0x1234u);
        REQUIRE(asset->g_glassData->damageToDestroy == 0x5678u);
        REQUIRE(asset->g_glassData->glassNameCount == 1u);
        REQUIRE(std::memcmp(StoredBytes(asset->source), bytes.data(), 8u) == 0);
        REQUIRE(std::memcmp(StoredBytes(asset->g_glassData->source), bytes.data() + 14u, 128u) == 0);
        REQUIRE(std::memcmp(StoredBytes(asset->g_glassData->glassPieces[0].source), bytes.data() + 142u, 12u) == 0);
        REQUIRE(asset->g_glassData->glassPieces[0].damageTaken == 0x0102u);
        REQUIRE(asset->g_glassData->glassPieces[0].lastStateChangeTime == static_cast<std::int32_t>(0xFFEEDDCCu));
        REQUIRE(asset->g_glassData->glassNames[0].name == 0x0042u);
        REQUIRE(asset->g_glassData->glassNames[0].pieceCount == 2u);
        REQUIRE(std::string(asset->g_glassData->glassNames[0].nameStr) == "glass_name");
        REQUIRE(asset->g_glassData->glassNames[0].pieceIndices[0] == 0u);
        REQUIRE(asset->g_glassData->glassNames[0].pieceIndices[1] == 1u);
        REQUIRE(context.input.position == bytes.size());
    }
}

TEST_CASE("IW5 Xenon GlassWorld rejects truncated native records", "[iw5][xbox][parser]")
{
    const auto bytes = SyntheticFixture();
    for (size_t cut = 0u; cut < bytes.size(); ++cut)
    {
        CAPTURE(cut);
        Context context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + cut));
        Loader_GlassWorld loader(context.zone, *context.stream, context.load);
        auto* asset = Following();
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon GlassWorld gives an array without elements no address", "[iw5][xbox][parser]")
{
    // The names array is present with no elements: what is loaded after the pieces takes the address it would have.
    auto bytes = SyntheticFixture();
    PutBe32(bytes, 14u + 12u, 0u);
    bytes.resize(14u + 128u + 24u);
    Context context(bytes);
    Loader_GlassWorld loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->g_glassData->glassNameCount == 0u);
    REQUIRE(asset->g_glassData->glassNames != nullptr);
    REQUIRE(context.input.position == bytes.size());

    const auto* virtualBlock = context.blocks[XFILE_BLOCK_VIRTUAL];
    const auto* begin = virtualBlock->m_buffer.get();
    const auto* end = begin + virtualBlock->m_buffer_size;
    const auto* pieces = std::search(begin, end, bytes.begin() + 142, bytes.begin() + 142 + 24);
    REQUIRE(pieces != end);
    const auto zonePointer = [](const size_t offset)
    {
        return reinterpret_cast<void*>((static_cast<std::uintptr_t>(XFILE_BLOCK_VIRTUAL) << (32u - XENON_OFFSET_BLOCK_BIT_COUNT) | offset) + 1u);
    };
    const auto piecesOffset = static_cast<size_t>(pieces - begin);
    CHECK(context.stream->ConvertOffsetToPointerLookup(zonePointer(piecesOffset)).HasLookup());
    CHECK_FALSE(context.stream->ConvertOffsetToPointerLookup(zonePointer(piecesOffset + 24u)).HasLookup());
}
