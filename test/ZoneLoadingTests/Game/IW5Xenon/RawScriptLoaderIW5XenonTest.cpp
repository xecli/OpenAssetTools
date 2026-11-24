#include "Cryptography.h"
#include "Game/IW5/ZoneConstantsIW5.h"
#include "Game/IW5/ZoneLoaderFactoryIW5.h"
#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/localizeentry/localizeentry_load_db.h"
#include "Game/IW5Xenon/XAssets/physpreset/physpreset_load_db.h"
#include "Game/IW5Xenon/XAssets/pixelshader/pixelshader_load_db.h"
#include "Game/IW5Xenon/XAssets/pixelshader/vertexshader_load_db.h"
#include "Game/IW5Xenon/XAssets/rawfile/rawfile_load_db.h"
#include "Game/IW5Xenon/XAssets/scriptfile/scriptfile_load_db.h"
#include "Game/IW5Xenon/XAssets/stringtable/stringtable_load_db.h"
#include "Game/IW5Xenon/XAssets/techniqueset/techniqueset_load_db.h"
#include "Game/IW5Xenon/XAssets/xanimparts/xanimparts_load_db.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Game/IW5Xenon/ZoneLoaderFactoryIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/Exception/UnexpectedEndOfFileException.h"
#include "Loading/Exception/UnsupportedAssetTypeAtIndexException.h"
#include "Loading/ILoadingStream.h"
#include "Loading/ZoneDataPeeking.h"
#include "StoredValuesIW5Xenon.h"
#include "Utils/Endianness.h"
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
#include <memory>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;
using namespace IW5Xenon;

namespace
{
    class VectorLoadingStream final : public ILoadingStream
    {
    public:
        explicit VectorLoadingStream(std::vector<std::uint8_t> bytes)
            : m_bytes(std::move(bytes)),
              m_position(0u)
        {
        }

        size_t Load(void* buffer, const size_t length) override
        {
            if (length > m_bytes.size() - m_position)
                throw std::out_of_range("test input exhausted");

            std::memcpy(buffer, m_bytes.data() + m_position, length);
            m_position += length;
            return length;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(m_position);
        }

    private:
        std::vector<std::uint8_t> m_bytes;
        size_t m_position;
    };

    struct StreamContext
    {
        explicit StreamContext(std::vector<std::uint8_t> bytes, const std::array<size_t, MAX_XFILE_COUNT>* blockSizes = nullptr)
            : zone("iw5_xenon_loader_test", 0, GameId::IW5XENON, GamePlatform::XBOX),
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
            static constexpr std::array<size_t, MAX_XFILE_COUNT> DEFAULT_SIZES{128u, 128u, 128u, 0x30000u, 128u, 128u, 8192u};
            const auto& sizes = blockSizes ? *blockSizes : DEFAULT_SIZES;

            for (size_t index = 0; index < MAX_XFILE_COUNT; ++index)
            {
                auto block = std::make_unique<XBlock>("test", static_cast<unsigned>(index), TYPES[index]);
                block->Alloc(sizes[index]);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }

            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        VectorLoadingStream source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    bool IsInside(const void* pointer, const XBlock& block, const size_t length)
    {
        const auto* begin = block.m_buffer.get();
        const auto* value = static_cast<const std::uint8_t*>(pointer);
        return value >= begin && value + length <= begin + block.m_buffer_size;
    }

    std::uint16_t ReadBe16(const std::uint8_t* bytes)
    {
        return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[0]) << 8u) | bytes[1]);
    }

    std::uint32_t ReadBe32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

} // namespace

TEST_CASE("IW5 Xenon uses the TU24 compact asset IDs and seven-block routing", "[iw5][xbox][parser]")
{
    STATIC_REQUIRE(ASSET_TYPE_RAWFILE == 36);
    STATIC_REQUIRE(ASSET_TYPE_SCRIPTFILE == 37);
    STATIC_REQUIRE(ASSET_TYPE_STRINGTABLE == 38);
    STATIC_REQUIRE(ASSET_TYPE_LEADERBOARD == 39);
    STATIC_REQUIRE(XFILE_BLOCK_VIRTUAL == 3);
    STATIC_REQUIRE(XFILE_BLOCK_SCRIPT == 6);
    STATIC_REQUIRE(MAX_XFILE_COUNT == 7);
    STATIC_REQUIRE(XENON_OFFSET_BLOCK_BIT_COUNT == 4u);
    STATIC_REQUIRE(sizeof(XAssetListWire) == 16);
    STATIC_REQUIRE(sizeof(XAssetWire) == 8);
}

TEST_CASE("IW5 Xenon factory recognizes the seven-block unsigned header", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> headerBytes(sizeof(ZoneHeader), 0u);
    std::memcpy(headerBytes.data(), IW5Xenon::ZoneConstants::MAGIC_UNSIGNED, 8u);
    for (size_t i = 0u; i < 4u; ++i)
        headerBytes[8u + i] = static_cast<std::uint8_t>(static_cast<std::uint32_t>(IW5Xenon::ZoneConstants::ZONE_VERSION) >> (24u - 8u * i));
    std::istringstream headerStream(std::string(headerBytes.begin(), headerBytes.end()), std::ios::binary);
    ZoneDataPeeking peek(headerStream);

    IW5Xenon::ZoneLoaderFactory factory;
    const auto inspection = factory.InspectZoneHeader(peek);
    REQUIRE(inspection.has_value());
    REQUIRE(inspection->m_game_id == GameId::IW5XENON);
    REQUIRE_FALSE(IW5::ZoneLoaderFactory().InspectZoneHeader(peek).has_value());
    REQUIRE(inspection->m_endianness == GameEndianness::BE);
    REQUIRE(inspection->m_word_size == GameWordSize::ARCH_32);
    REQUIRE(inspection->m_platform == GamePlatform::XBOX);
    REQUIRE_FALSE(inspection->m_is_signed);

    auto loader = factory.CreateLoaderForHeader(peek, "tu24_probe", std::nullopt);
    REQUIRE(loader != nullptr);
    REQUIRE(loader->m_blocks.size() == MAX_XFILE_COUNT);
    for (size_t index = 0; index < loader->m_blocks.size(); ++index)
    {
        REQUIRE(loader->m_blocks[index]->m_index == index);
        REQUIRE(loader->m_blocks[index]->m_type
                == (index == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                    : index == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                   : XBlockType::BLOCK_TYPE_NORMAL));
    }
}

TEST_CASE("IW5 Xenon swaps every RawFile and ScriptFile field", "[iw5][xbox][parser]")
{
    IW5::RawFile raw{
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(0x78563412u)),
        static_cast<std::int32_t>(0xFEFFFFFFu),
        static_cast<std::int32_t>(0xFFFFFF7Fu),
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(0x04030201u)),
    };
    EndianSwapRawFile(raw);
    REQUIRE(reinterpret_cast<std::uintptr_t>(raw.name) == 0x12345678u);
    REQUIRE(raw.compressedLen == -2);
    REQUIRE(raw.len == 0x7FFFFFFF);
    REQUIRE(reinterpret_cast<std::uintptr_t>(raw.buffer) == 0x01020304u);

    IW5::ScriptFile script{
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(0xFFFFFFFFu)),
        static_cast<std::int32_t>(0x00010000u),
        static_cast<std::int32_t>(0xFEFFFFFFu),
        static_cast<std::int32_t>(0xFFFFFF7Fu),
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(0x44332211u)),
        reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(0x88776655u)),
    };
    EndianSwapScriptFile(script);
    REQUIRE(reinterpret_cast<std::uintptr_t>(script.name) == 0xFFFFFFFFu);
    REQUIRE(script.compressedLen == 0x100);
    REQUIRE(script.len == -2);
    REQUIRE(script.bytecodeLen == 0x7FFFFFFF);
    REQUIRE(reinterpret_cast<std::uintptr_t>(script.buffer) == 0x11223344u);
    REQUIRE(reinterpret_cast<std::uintptr_t>(script.bytecode) == 0x55667788u);
}

TEST_CASE("IW5 Xenon content loader fails closed for every unsupported TU24 asset ID", "[iw5][xbox][parser]")
{
    for (std::int32_t assetType = 0; assetType < ASSET_TYPE_COUNT; ++assetType)
    {
        if (assetType == ASSET_TYPE_PHYSPRESET || assetType == ASSET_TYPE_XANIMPARTS || assetType == ASSET_TYPE_LOCALIZE_ENTRY
            || assetType == ASSET_TYPE_PIXELSHADER || assetType == ASSET_TYPE_TECHNIQUE_SET || assetType == ASSET_TYPE_IMAGE
            || assetType == ASSET_TYPE_LIGHT_DEF || assetType == ASSET_TYPE_TRACER || assetType == ASSET_TYPE_SOUND_CURVE
            || assetType == ASSET_TYPE_LOADED_SOUND || assetType == ASSET_TYPE_SOUND || assetType == ASSET_TYPE_PHYSCOLLMAP
            || assetType == ASSET_TYPE_XMODEL_SURFS || assetType == ASSET_TYPE_XMODEL || assetType == ASSET_TYPE_FX || assetType == ASSET_TYPE_COMWORLD
            || assetType == ASSET_TYPE_FXWORLD || assetType == ASSET_TYPE_GFXWORLD || assetType == ASSET_TYPE_MATERIAL || assetType == ASSET_TYPE_RAWFILE
            || assetType == ASSET_TYPE_SCRIPTFILE || assetType == ASSET_TYPE_GLASSWORLD || assetType == ASSET_TYPE_CLIPMAP || assetType == ASSET_TYPE_PATHDATA
            || assetType == ASSET_TYPE_STRINGTABLE || assetType == ASSET_TYPE_MAP_ENTS || assetType == ASSET_TYPE_WEAPON || assetType == ASSET_TYPE_ATTACHMENT
            || assetType == ASSET_TYPE_FONT || assetType == ASSET_TYPE_VEHICLE || assetType == ASSET_TYPE_LEADERBOARD || assetType == ASSET_TYPE_IMPACT_FX
            || assetType == ASSET_TYPE_SURFACE_FX || assetType == ASSET_TYPE_SNDDRIVER_GLOBALS || assetType == ASSET_TYPE_STRUCTURED_DATA_DEF
            || assetType == ASSET_TYPE_MENULIST || assetType == ASSET_TYPE_MENU || assetType == ASSET_TYPE_VEHICLE_TRACK
            || assetType == ASSET_TYPE_ADDON_MAP_ENTS)
            continue;

        INFO("asset type " << assetType);
        std::vector<std::uint8_t> bytes{
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, static_cast<std::uint8_t>(assetType),
            0xFF, 0xFF, 0xFF, 0xFF,
        };
        StreamContext context(std::move(bytes));
        ContentLoader loader(context.zone, *context.stream, context.load);

        try
        {
            loader.Load();
            FAIL("unsupported asset unexpectedly loaded");
        }
        catch (UnsupportedAssetTypeAtIndexException& error)
        {
            REQUIRE(error.DetailedMessage().find("type " + std::to_string(assetType)) != std::string::npos);
            REQUIRE(error.DetailedMessage().find("index 0") != std::string::npos);
        }

        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        REQUIRE(context.source.Pos() == 24);
    }
}

TEST_CASE("IW5 Xenon swaps both LocalizeEntry wire pointers", "[iw5][xbox][parser]")
{
    IW5::LocalizeEntry localize{
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(0x78563412u)),
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(0x04030201u)),
    };
    EndianSwapLocalizeEntry(localize);
    REQUIRE(reinterpret_cast<std::uintptr_t>(localize.value) == 0x12345678u);
    REQUIRE(reinterpret_cast<std::uintptr_t>(localize.name) == 0x01020304u);
}

TEST_CASE("IW5 Xenon LocalizeEntry loader reads value then name from block 3", "[iw5][xbox][parser]")
{
    // TU24's 8-byte BE root stores value at offset 0 and key/name at offset 4.
    // The value deliberately contains non-ASCII UTF-8 bytes, which must survive
    // the generic null-terminated string route without content filtering.
    StreamContext context({
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xC3, 0xA9, 0xE2, 0x82, 0xAC, 0x00, 'L', 'O', 'C', '_', 'K', 'E', 'Y', 0x00,
    });
    auto* asset = reinterpret_cast<IW5::LocalizeEntry*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_LocalizeEntry loader(context.zone, *context.stream, context.load);
    const auto* info = loader.Load(&asset);

    REQUIRE(info != nullptr);
    REQUIRE(std::string(asset->name) == "LOC_KEY");
    REQUIRE(std::string(asset->value) == std::string("\xC3\xA9\xE2\x82\xAC", 5u));
    REQUIRE(context.source.Pos() == 22);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);

    // The insert sentinel has the same inline root/body behavior as following
    // and additionally registers the alias lookup used by later table entries.
    StreamContext insertContext({
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 'i', 0x00, 'I', 'N', 'S', 'E', 'R', 'T', '_', 'K', 'E', 'Y', 0x00,
    });
    auto* insertedAsset = reinterpret_cast<IW5::LocalizeEntry*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    Loader_LocalizeEntry insertLoader(insertContext.zone, *insertContext.stream, insertContext.load);
    REQUIRE(insertLoader.Load(&insertedAsset) != nullptr);
    REQUIRE(std::string(insertedAsset->name) == "INSERT_KEY");
    REQUIRE(std::string(insertedAsset->value) == "i");
}

TEST_CASE("IW5 Xenon LocalizeEntry loader preserves null and offset string semantics", "[iw5][xbox][parser]")
{
    // A null value stays null. The name is an inline root string so it remains
    // usable as the pool key.
    StreamContext nullContext({
        0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 'N', 'U', 'L', 'L', '_', 'V', 'A', 'L', 'U', 'E', 0x00,
    });
    auto* nullAsset = reinterpret_cast<IW5::LocalizeEntry*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_LocalizeEntry nullLoader(nullContext.zone, *nullContext.stream, nullContext.load);
    REQUIRE(nullLoader.Load(&nullAsset) != nullptr);
    REQUIRE(nullAsset->value == nullptr);
    REQUIRE(std::string(nullAsset->name) == "NULL_VALUE");

    // 0x30000001 resolves to virtual block 3 offset zero. The inline name is
    // subsequently allocated there, so value and name share the same bytes.
    StreamContext aliasContext({
        0x30, 0x00, 0x00, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 'A', 'L', 'I', 'A', 'S', '_', 'V', 'A', 'L', 'U', 'E', 0x00,
    });
    auto* aliasAsset = reinterpret_cast<IW5::LocalizeEntry*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_LocalizeEntry aliasLoader(aliasContext.zone, *aliasContext.stream, aliasContext.load);
    REQUIRE(aliasLoader.Load(&aliasAsset) != nullptr);
    REQUIRE(aliasAsset->value == reinterpret_cast<const char*>(aliasContext.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get()));
    REQUIRE(aliasAsset->value == aliasAsset->name);
    REQUIRE(std::string(aliasAsset->value) == "ALIAS_VALUE");
    REQUIRE(std::string(aliasAsset->name) == "ALIAS_VALUE");
}

TEST_CASE("IW5 Xenon LocalizeEntry loader rejects a truncated root", "[iw5][xbox][parser]")
{
    StreamContext context(std::vector<std::uint8_t>(7u, 0u));
    auto* asset = reinterpret_cast<IW5::LocalizeEntry*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_LocalizeEntry loader(context.zone, *context.stream, context.load);
    REQUIRE_THROWS(loader.Load(&asset));
}

TEST_CASE("IW5 Xenon LocalizeEntry loader rejects a missing pool key", "[iw5][xbox][parser]")
{
    StreamContext context({0, 0, 0, 0, 0, 0, 0, 0});
    auto* asset = reinterpret_cast<IW5::LocalizeEntry*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_LocalizeEntry loader(context.zone, *context.stream, context.load);
    REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
    REQUIRE(context.source.Pos() == 8);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon StringTable loader reads big-endian cells before their XStrings", "[iw5][xbox][parser]")
{
    // The root name is first, then the 2x2 cell array, then the cell XStrings.
    // Source bytes have no padding between the cell array and its strings;
    // 0x30000001 is block 3 offset zero and resolves to the root name.
    StreamContext context({
        0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0xFF, 0xFF, 0xFF, 0xFF, 't',  'b',  'l',
        0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x02, 0x03, 0x04, 0x00, 0x00, 0x00, 0x00, 0xA1, 0xB2, 0xC3, 0xD4, 0xFF, 0xFF,
        0xFF, 0xFF, 0x80, 0x00, 0x00, 0x01, 0x30, 0x00, 0x00, 0x01, 0x7F, 0xFF, 0xFF, 0xFE, 'a',  0x00, 'z',  0x00,
    });
    auto* asset = reinterpret_cast<IW5::StringTable*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_StringTable loader(context.zone, *context.stream, context.load);
    const auto* info = loader.Load(&asset);

    REQUIRE(info != nullptr);
    REQUIRE(asset->columnCount == 2);
    REQUIRE(asset->rowCount == 2);
    REQUIRE(std::string(asset->name) == "tbl");
    REQUIRE(std::string(asset->values[0].string) == "a");
    REQUIRE(asset->values[0].hash == 0x01020304);
    REQUIRE(asset->values[1].string == nullptr);
    REQUIRE(static_cast<std::uint32_t>(asset->values[1].hash) == 0xA1B2C3D4u);
    REQUIRE(std::string(asset->values[2].string) == "z");
    REQUIRE(static_cast<std::uint32_t>(asset->values[2].hash) == 0x80000001u);
    REQUIRE(asset->values[3].string == asset->name);
    REQUIRE(asset->values[3].hash == 0x7FFFFFFE);
    REQUIRE(context.source.Pos() == 56);
}

TEST_CASE("IW5 Xenon StringTable supports top-level INSERT and content dispatch", "[iw5][xbox][parser]")
{
    StreamContext context({
        0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    1,    0xFF, 0xFF, 0xFF, 0xFF, 0,    0,    0,    ASSET_TYPE_STRINGTABLE,
        0xFF, 0xFF, 0xFF, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0,    0,    0,    1,    0,    0,    0,    1,    0xFF, 0xFF, 0xFF, 0xFF,
        'i',  'n',  's',  'e',  'r',  't',  0,    0xFF, 0xFF, 0xFF, 0xFF, 0x12, 0x34, 0x56, 0x78, 'v',  0,
    });
    ContentLoader loader(context.zone, *context.stream, context.load);
    REQUIRE_NOTHROW(loader.Load());
    const auto* pools = &context.load;
    const auto* info = context.zone.m_pools.GetAsset(ASSET_TYPE_STRINGTABLE, "insert");
    REQUIRE(info != nullptr);
    const auto* table = static_cast<const IW5::StringTable*>(info->m_ptr);
    REQUIRE(std::string(table->values[0].string) == "v");
    REQUIRE(static_cast<std::uint32_t>(table->values[0].hash) == 0x12345678u);
    REQUIRE(context.source.Pos() == 57);
}

TEST_CASE("IW5 Xenon StringTable rejects truncation, invalid counts, and unsupported values selectors", "[iw5][xbox][parser]")
{
    SECTION("truncated root")
    {
        StreamContext context(std::vector<std::uint8_t>(15u, 0u));
        auto* asset = reinterpret_cast<IW5::StringTable*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_StringTable loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS(loader.Load(&asset));
    }
    SECTION("overflow")
    {
        StreamContext context({0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF});
        auto* asset = reinterpret_cast<IW5::StringTable*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_StringTable loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
        REQUIRE(context.source.Pos() == 16);
    }
    SECTION("negative count")
    {
        StreamContext context({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0});
        auto* asset = reinterpret_cast<IW5::StringTable*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_StringTable loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
        REQUIRE(context.source.Pos() == 16);
    }
    SECTION("packed values selector")
    {
        StreamContext context({0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 1, 0, 0, 0, 1, 0x30, 0, 0, 1, 't', 0});
        auto* asset = reinterpret_cast<IW5::StringTable*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_StringTable loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
        REQUIRE(context.source.Pos() == 18);
    }
}

TEST_CASE("IW5 Xenon content loader dispatches LocalizeEntry into its pool", "[iw5][xbox][parser]")
{
    StreamContext context({
        0x00, 0x00, 0x00, 0x00, // script-string count
        0x00, 0x00, 0x00, 0x00, // script-string pointer
        0x00, 0x00, 0x00, 0x01, // asset count
        0xFF, 0xFF, 0xFF, 0xFF, // asset table follows
        0x00, 0x00, 0x00, 0x19, // ASSET_TYPE_LOCALIZE_ENTRY
        0xFF, 0xFF, 0xFF, 0xFF, // LocalizeEntry follows
        0xFF, 0xFF, 0xFF, 0xFF, // value follows in block 3
        0xFF, 0xFF, 0xFF, 0xFF, // name follows in block 3
        'v',  0x00, 'D',  'I',  'S', 'P', 'A', 'T', 'C', 'H', '_', 'K', 'E', 'Y', 0x00,
    });
    ContentLoader loader(context.zone, *context.stream, context.load);
    REQUIRE_NOTHROW(loader.Load());

    const auto* pools = &context.load;
    REQUIRE(pools != nullptr);
    REQUIRE(context.zone.m_pools.PoolAssets<AssetLocalize>().size() == 1u);
    const auto* info = context.zone.m_pools.GetAsset(ASSET_TYPE_LOCALIZE_ENTRY, "DISPATCH_KEY");
    REQUIRE(info != nullptr);
    const auto* localize = static_cast<const IW5::LocalizeEntry*>(info->m_ptr);
    REQUIRE(std::string(localize->value) == "v");
}

TEST_CASE("IW5 Xenon PixelShader retains program bytes and separates destination alignment from source", "[iw5][xbox][parser]")
{
    const std::vector<std::uint8_t> bytes{
        0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 1, 0, 0, 0, 2, 0, 3, 0, 5, 'p', 's', 0, 1, 2, 3, 4, 5, 6, 7, 8,
    };
    for (const auto selector : {0xFFFFFFFFu, 0xFFFFFFFEu})
    {
        StreamContext context(bytes);
        auto* asset = reinterpret_cast<PixelShader*>(static_cast<std::uintptr_t>(selector));
        Loader_PixelShader loader(context.zone, *context.stream, context.load);
        const auto* info = loader.Load(&asset);
        REQUIRE(info != nullptr);
        REQUIRE(info->Asset() == asset);
        REQUIRE(context.source.Pos() == bytes.size());
        REQUIRE(std::string(asset->name) == "ps");
        REQUIRE(asset->program.physicalBytes == 5u);
        REQUIRE(asset->program.cachedBytes == 3u);
        REQUIRE(IsInside(asset->program.physicalProgram, *context.blocks[1], 5u));
        REQUIRE(IsInside(asset->program.cachedProgram, *context.blocks[3], 3u));
        REQUIRE(std::memcmp(asset->program.physicalProgram, bytes.data() + 19u, 5u) == 0);
        REQUIRE(std::memcmp(asset->program.cachedProgram, bytes.data() + 24u, 3u) == 0);
        REQUIRE((asset->program.cachedProgram - context.blocks[3]->m_buffer.get()) % 4u == 0u);
    }
    for (const size_t end : {15u, 18u, 23u, 26u})
    {
        StreamContext context(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + end));
        auto* asset = reinterpret_cast<PixelShader*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_PixelShader loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), std::out_of_range);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon reusable VertexShader resolves to the same host object", "[iw5][xbox][parser]")
{
    StreamContext context({0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 'v', 's', 0});
    context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    auto* first = reinterpret_cast<VertexShader*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_VertexShader loader(context.zone, *context.stream, context.load);
    loader.Load(&first);
    auto* shared = reinterpret_cast<VertexShader*>(static_cast<std::uintptr_t>(0x30000001u));
    loader.Load(&shared);
    REQUIRE(first == shared);
    REQUIRE(std::string(shared->name) == "vs");
    REQUIRE(shared->program.cachedProgram == nullptr);
    REQUIRE(shared->program.physicalProgram == nullptr);
    REQUIRE(context.source.Pos() == 19u);
    auto* insert = reinterpret_cast<VertexShader*>(static_cast<std::uintptr_t>(0xFFFFFFFEu));
    REQUIRE_THROWS_AS(loader.Load(&insert), InvalidAssetLengthException);
    REQUIRE(context.source.Pos() == 19u);
    context.stream->PopBlock();
}

TEST_CASE("IW5 Xenon TechniqueSet reuses techniques and literal vectors without rereading their bytes", "[iw5][xbox][parser]")
{
    // Full list plus one table entry: VIRTUAL starts this body at offset 8.
    std::vector<std::uint8_t> bytes(24u + 160u, 0u);
    auto set32 = [&](size_t at, std::uint32_t value)
    {
        for (size_t i = 0; i < 4u; ++i)
            bytes[at + i] = static_cast<std::uint8_t>(value >> (24u - i * 8u));
    };
    set32(8u, 1u);
    set32(12u, 0xFFFFFFFFu);
    set32(16u, ASSET_TYPE_TECHNIQUE_SET);
    set32(20u, 0xFFFFFFFFu);
    set32(24u, 0xFFFFFFFFu);
    set32(24u + 12u, 0xFFFFFFFFu);
    set32(24u + 16u, 0x3000000Du); // same Technique at VIRTUAL 12
    bytes.insert(bytes.end(), {'t', 's', 0});
    const auto techniqueAt = bytes.size();
    bytes.resize(bytes.size() + 8u + 108u, 0u);
    set32(techniqueAt, 0xFFFFFFFFu);
    bytes[techniqueAt + 4u] = 0x12;
    bytes[techniqueAt + 5u] = 0x34;
    bytes[techniqueAt + 7u] = 1u;
    const auto passAt = techniqueAt + 8u;
    bytes[passAt + 0x60u] = 2u;
    set32(passAt + 0x68u, 1u);                                                                     // any nonzero argument selector reads the array
    bytes.insert(bytes.end(), {0, 1, 0, 2, 0xFF, 0xFF, 0xFF, 0xFF, 0, 8, 0, 3, 0x30, 0, 0, 0x91}); // literal at VIRTUAL 144
    bytes.insert(bytes.end(), {0x3F, 0x80, 0, 0, 0xC0, 0, 0, 0, 0x40, 0x60, 0, 0, 0, 0, 0, 0, 't', 0});
    const std::array<size_t, MAX_XFILE_COUNT> sizes{1024, 128, 128, 1024, 128, 128, 128};
    StreamContext context(bytes, &sizes);
    ContentLoader loader(context.zone, *context.stream, context.load);
    loader.Load();
    REQUIRE(context.source.Pos() == bytes.size());
    const auto* info = context.zone.m_pools.GetAsset(ASSET_TYPE_TECHNIQUE_SET, "ts");
    REQUIRE(info != nullptr);
    const auto* set = static_cast<const TechniqueSet*>(info->m_ptr);
    REQUIRE(set->techniques[0] == set->techniques[1]);
    REQUIRE(set->techniques[0]->flags == 0x1234u);
    const auto& pass = set->techniques[0]->passArray[0];
    REQUIRE(pass.args[0].u.literalConst == pass.args[1].u.literalConst);
    REQUIRE((*pass.args[0].u.literalConst)[0] == 1.0f);
    REQUIRE((*pass.args[0].u.literalConst)[1] == -2.0f);
    REQUIRE((*pass.args[0].u.literalConst)[2] == 3.5f);
    REQUIRE((*pass.args[0].u.literalConst)[3] == 0.0f);
    REQUIRE(pass.args[0].dest == 2u);
    REQUIRE(pass.args[1].dest == 3u);
}

TEST_CASE("IW5 Xenon content loader byte-swaps script-string offsets on both host architectures", "[iw5][xbox][parser]")
{
    // 0x30000001 resolves to byte zero of virtual block 3 with a 32-bit pointer and four block bits.
    // That byte is zero in this list header, so the resolved script string is a valid empty string.
    std::vector<std::uint8_t> bytes{
        0x00, 0x00, 0x00, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x01,
        0xFF, 0xFF, 0xFF, 0xFF, 0x30, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x15, // UI_MAP has no loader.
        0xFF, 0xFF, 0xFF, 0xFF,
    };
    StreamContext context(std::move(bytes));
    ContentLoader loader(context.zone, *context.stream, context.load);

    REQUIRE_THROWS_AS(loader.Load(), UnsupportedAssetTypeAtIndexException);
    REQUIRE(context.source.Pos() == 28);
}

TEST_CASE("IW5 Xenon routes the observed TU24 four-bit packed pointer", "[iw5][xbox][parser]")
{
    constexpr std::uintptr_t PACKED_POINTER = 0x3002C529u;
    constexpr std::uintptr_t RAW_POINTER = PACKED_POINTER - 1u;
    STATIC_REQUIRE((RAW_POINTER >> 28u) == XFILE_BLOCK_VIRTUAL);
    STATIC_REQUIRE((RAW_POINTER & 0x0FFFFFFFu) == 0x2C528u);
    STATIC_REQUIRE(XENON_OFFSET_BLOCK_BIT_COUNT == 4u);

    StreamContext context({});
    const auto* resolved = static_cast<const std::uint8_t*>(context.stream->ConvertOffsetToPointerNative(reinterpret_cast<const void*>(PACKED_POINTER)));

    REQUIRE(resolved == context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + 0x2C528u);
}

TEST_CASE("IW5 Xenon content loader rejects a negative script-string count with a null pointer", "[iw5][xbox][parser]")
{
    // A null list pointer is valid only for a non-negative count. The count
    // must be checked before the null-pointer fast path to keep malformed
    // metadata from being accepted silently.
    StreamContext context({
        0xFF,
        0xFF,
        0xFF,
        0xFF,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
    });
    ContentLoader loader(context.zone, *context.stream, context.load);

    REQUIRE_THROWS_AS(loader.Load(), InvalidAssetLengthException);
    REQUIRE(context.source.Pos() == 16);
}

TEST_CASE("IW5 Xenon RawFile and ScriptFile loaders reject negative wire lengths", "[iw5][xbox][parser]")
{
    SECTION("RawFile compressed length")
    {
        StreamContext context({
            0x00,
            0x00,
            0x00,
            0x00,
            0xFF,
            0xFF,
            0xFF,
            0xFF,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
            0x00,
        });
        auto* asset = reinterpret_cast<IW5::RawFile*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_RawFile loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }

    SECTION("ScriptFile bytecode length")
    {
        StreamContext context({
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        });
        auto* asset = reinterpret_cast<IW5::ScriptFile*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_ScriptFile loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon B1 retail loaders fail closed for truncated and malformed roots", "[iw5][xbox][parser]")
{
    SECTION("PhysPreset root is truncated")
    {
        StreamContext context(std::vector<std::uint8_t>(67u, 0u));
        auto* asset = reinterpret_cast<IW5::PhysPreset*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_PhysPreset loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS(loader.Load(&asset));
    }

    SECTION("XAnimParts root is truncated")
    {
        StreamContext context(std::vector<std::uint8_t>(87u, 0u));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS(loader.Load(&asset));
    }

    SECTION("XAnimParts rejects a null name before linking")
    {
        StreamContext context(std::vector<std::uint8_t>(88u, 0u));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
        REQUIRE(context.source.Pos() == 88);
    }

    SECTION("XAnimParts treats every nonzero nested data pointer as inline")
    {
        std::vector<std::uint8_t> bytes(106u, 0u);
        bytes[0] = 0xFF;
        bytes[1] = 0xFF;
        bytes[2] = 0xFF;
        bytes[3] = 0xFF;
        bytes[10] = 0;
        bytes[11] = 2; // randomDataByteCount
        bytes[12] = 0;
        bytes[13] = 2; // randomDataIntCount
        bytes[32] = 0;
        bytes[33] = 0;
        bytes[34] = 0;
        bytes[35] = 2; // randomDataShortCount
        bytes[36] = 0;
        bytes[37] = 0;
        bytes[38] = 0;
        bytes[39] = 2; // indexCount
        for (const size_t pointerOffset : {0x40u, 0x44u, 0x48u, 0x4Cu})
        {
            bytes[pointerOffset] = 0x30;
            bytes[pointerOffset + 3u] = 0x01;
        }
        // Bytes 88..89 hold the inline name. Remaining payload order is
        // random short, random byte, random int, then byte-sized indices.
        bytes[88] = 'a';
        for (size_t index = 90u; index < bytes.size(); ++index)
            bytes[index] = static_cast<std::uint8_t>(index);
        StreamContext context(std::move(bytes));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_NOTHROW(loader.Load(&asset));
        REQUIRE(context.source.Pos() == 106);
        REQUIRE(asset->randomDataShort != nullptr);
        REQUIRE(asset->randomDataByte != nullptr);
        REQUIRE(asset->randomDataInt != nullptr);
        REQUIRE(asset->indices.data != nullptr);
    }

    SECTION("XAnimParts rejects an oversized unsigned count")
    {
        std::vector<std::uint8_t> bytes(88u, 0u);
        bytes[0] = 0xFF;
        bytes[1] = 0xFF;
        bytes[2] = 0xFF;
        bytes[3] = 0xFF;
        bytes[32] = 0xFF;
        bytes[33] = 0xFF;
        bytes[34] = 0xFF;
        bytes[35] = 0xFF;
        StreamContext context(std::move(bytes));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), InvalidAssetLengthException);
    }

    SECTION("XAnimParts rejects a truncated quat delta child")
    {
        std::vector<std::uint8_t> bytes(102u, 0u);
        bytes[0] = bytes[1] = bytes[2] = bytes[3] = 0xFF;
        bytes[84] = 0xFF;
        bytes[85] = 0xFF;
        bytes[86] = 0xFF;
        bytes[87] = 0xFF;
        bytes[88] = 'a';
        // The delta root is present and complete, but its non-null quat child
        // has no four-byte prefix remaining in the source.
        bytes[98] = 0xFF;
        bytes[99] = 0xFF;
        bytes[100] = 0xFF;
        bytes[101] = 0xFF;
        StreamContext context(std::move(bytes));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS_AS(loader.Load(&asset), std::out_of_range);
        REQUIRE(context.source.Pos() == 102);
    }

    SECTION("XAnimParts delta root with null children consumes no child payload")
    {
        std::vector<std::uint8_t> bytes(102u, 0u);
        bytes[0] = bytes[1] = bytes[2] = bytes[3] = 0xFF;
        bytes[84] = 0xFF;
        bytes[85] = 0xFF;
        bytes[86] = 0xFF;
        bytes[87] = 0xFF;
        bytes[88] = 'a';
        StreamContext context(std::move(bytes));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_NOTHROW(loader.Load(&asset));
        REQUIRE(asset->deltaPart != nullptr);
        REQUIRE(asset->deltaPart->trans == nullptr);
        REQUIRE(asset->deltaPart->quat2 == nullptr);
        REQUIRE(context.source.Pos() == 102);
    }

    SECTION("XAnimParts trans with null dynamic frames consumes only its inline indices")
    {
        std::vector<std::uint8_t> bytes(136u, 0u);
        bytes[0] = bytes[1] = bytes[2] = bytes[3] = 0xFF;
        bytes[14] = 0;
        bytes[15] = 2; // numframes, selects byte indices
        bytes[84] = bytes[85] = bytes[86] = bytes[87] = 0xFF;
        bytes[88] = 'a';
        // delta root at 90: trans present, quat2/quat null.
        bytes[90] = bytes[91] = bytes[92] = bytes[93] = 0xFF;
        // trans prefix at 102: size 1, smallTrans false.
        bytes[102] = 0;
        bytes[103] = 1;
        // frames prefix [106,134) has a null frame pointer; indices [134,136).
        bytes[134] = 7;
        bytes[135] = 9;
        StreamContext context(std::move(bytes));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_NOTHROW(loader.Load(&asset));
        REQUIRE(asset->deltaPart->trans->u.frames.frames._2 == nullptr);
        REQUIRE(static_cast<std::uint8_t>(asset->deltaPart->trans->u.frames.indices._1[0]) == 7u);
        REQUIRE(static_cast<std::uint8_t>(asset->deltaPart->trans->u.frames.indices._1[1]) == 9u);
        REQUIRE(context.source.Pos() == 136);
    }
}

TEST_CASE("IW5 Xenon XAnimParts decodes synthetic TU24 wide delta indices and quat shapes", "[iw5][xbox][parser][synthetic]")
{
    // These are synthetic wire fixtures constructed from the TU24 helper
    // shapes, not retail coverage.  They place every inline index span at an
    // odd source boundary where relevant, so an accidental source alignment
    // changes the following payload marker.
    const auto makeWideDelta = []
    {
        std::vector<std::uint8_t> bytes(91u, 0u);
        const auto setBe16 = [&bytes](const size_t offset, const std::uint16_t value)
        {
            bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
            bytes[offset + 1u] = static_cast<std::uint8_t>(value);
        };
        const auto setBe32 = [&bytes](const size_t offset, const std::uint32_t value)
        {
            bytes[offset] = static_cast<std::uint8_t>(value >> 24u);
            bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 16u);
            bytes[offset + 2u] = static_cast<std::uint8_t>(value >> 8u);
            bytes[offset + 3u] = static_cast<std::uint8_t>(value);
        };
        setBe32(0u, 0xFFFFFFFFu);    // inline name
        setBe16(4u, 1u);             // one dataByte marker
        setBe16(14u, 256u);          // selects ushort delta indices
        setBe32(0x34u, 1u);          // dataByte marker after all delta children
        setBe32(0x54u, 0xFFFFFFFFu); // delta root
        bytes[88u] = 'a';
        bytes[89u] = 'b';
        bytes[90u] = 0;

        bytes.resize(179u, 0u);
        setBe32(91u, 0xFFFFFFFFu); // trans
        setBe32(95u, 0xFFFFFFFFu); // quat2
        setBe32(99u, 0xFFFFFFFFu); // quat

        setBe16(103u, 1u); // trans prefix; frames pointer remains null
        setBe16(135u, 0x0001u);
        setBe16(137u, 0xFFFEu);

        setBe16(139u, 1u); // quat2 prefix; pointer remains null
        setBe16(147u, 0x7FFFu);
        setBe16(149u, 0x8000u);

        setBe16(151u, 1u);          // quat prefix
        setBe32(155u, 0xFFFFFFFFu); // dynamic frame leaf is present
        setBe16(159u, 0x0002u);
        setBe16(161u, 0xFFFDu);
        constexpr std::array<std::uint16_t, 8> QUAT_VALUES{0x8000u, 0xFFFFu, 0x0000u, 0x7FFFu, 0x7FFFu, 0x0001u, 0xFFFEu, 0x8001u};
        for (size_t index = 0u; index < QUAT_VALUES.size(); ++index)
            setBe16(163u + index * 2u, QUAT_VALUES[index]);
        bytes.push_back(0xA5u);
        return bytes;
    };

    SECTION("wide indices, null pointers, signed quat frames, and destination alignment")
    {
        const auto sourceBytes = makeWideDelta();
        StreamContext context(sourceBytes);
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_NOTHROW(loader.Load(&asset));
        REQUIRE(context.source.Pos() == static_cast<int64_t>(sourceBytes.size()));
        REQUIRE(asset->deltaPart->trans->u.frames.frames._2 == nullptr);
        REQUIRE(asset->deltaPart->quat2->u.frames.frames == nullptr);
        REQUIRE(asset->deltaPart->trans->u.frames.indices._2[0] == 1u);
        REQUIRE(asset->deltaPart->trans->u.frames.indices._2[1] == 0xFFFEu);
        REQUIRE(asset->deltaPart->quat2->u.frames.indices._2[0] == 0x7FFFu);
        REQUIRE(asset->deltaPart->quat2->u.frames.indices._2[1] == 0x8000u);
        REQUIRE(asset->deltaPart->quat->u.frames.indices._2[0] == 2u);
        REQUIRE(asset->deltaPart->quat->u.frames.indices._2[1] == 0xFFFDu);
        REQUIRE(asset->deltaPart->quat->u.frames.frames != nullptr);
        REQUIRE(asset->deltaPart->quat->u.frames.frames[0].value[0] == std::numeric_limits<std::int16_t>::min());
        REQUIRE(asset->deltaPart->quat->u.frames.frames[0].value[1] == -1);
        REQUIRE(asset->deltaPart->quat->u.frames.frames[0].value[3] == std::numeric_limits<std::int16_t>::max());
        REQUIRE(asset->deltaPart->quat->u.frames.frames[1].value[0] == std::numeric_limits<std::int16_t>::max());
        REQUIRE(asset->deltaPart->quat->u.frames.frames[1].value[3] == std::numeric_limits<std::int16_t>::min() + 1);
        REQUIRE(*asset->dataByte == 0xA5u);
        REQUIRE(static_cast<const std::uint8_t*>(static_cast<const void*>(asset->dataByte)) - context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() == 92u);
    }

    SECTION("wide index tails extend beyond the native structure placeholder")
    {
        auto bytes = makeWideDelta();
        bytes[14] = bytes[15] = 0xFF; // maximum representable frame count
        bytes[103] = 0;
        bytes[104] = 33; // 34 translation indices
        bytes.erase(bytes.begin() + 135u, bytes.begin() + 139u);
        std::vector<std::uint8_t> indices(68u);
        for (size_t index = 0u; index < 34u; ++index)
        {
            const auto value = static_cast<std::uint16_t>(index == 33u ? 0xFFFEu : 0x100u + index);
            indices[index * 2u] = static_cast<std::uint8_t>(value >> 8u);
            indices[index * 2u + 1u] = static_cast<std::uint8_t>(value);
        }
        bytes.insert(bytes.begin() + 135u, indices.begin(), indices.end());
        StreamContext context(bytes);
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_NOTHROW(loader.Load(&asset));
        for (size_t index = 0u; index < 34u; ++index)
            REQUIRE(asset->deltaPart->trans->u.frames.indices._2[index] == (index == 33u ? 0xFFFEu : 0x100u + index));
        REQUIRE(asset->deltaPart->quat2->u.frames.indices._2[1] == 0x8000u);
        REQUIRE(asset->deltaPart->quat->u.frames.frames[1].value[3] == std::numeric_limits<std::int16_t>::min() + 1);
        REQUIRE(*asset->dataByte == 0xA5u);
        REQUIRE(asset->dataByte - context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() == 156);
        REQUIRE(context.source.Pos() == 244);
    }

    SECTION("truncation stops at every wide delta payload stage")
    {
        const auto complete = makeWideDelta();
        // One byte before the delta root, each child prefix/pointer/index
        // boundary, and the final quat frame byte.
        constexpr std::array<size_t, 9> LENGTHS{102u, 106u, 134u, 138u, 142u, 146u, 150u, 162u, 178u};
        for (const auto length : LENGTHS)
        {
            INFO("synthetic wide delta truncated at " << length);
            StreamContext context(std::vector<std::uint8_t>(complete.begin(), complete.begin() + length));
            auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
            Loader_XAnimParts loader(context.zone, *context.stream, context.load);
            REQUIRE_THROWS(loader.Load(&asset));
        }
    }

    SECTION("255 frames retains byte-sized inline indices")
    {
        std::vector<std::uint8_t> bytes(136u, 0u);
        bytes[0] = bytes[1] = bytes[2] = bytes[3] = 0xFF;
        bytes[14] = 0;
        bytes[15] = 255;
        bytes[84] = bytes[85] = bytes[86] = bytes[87] = 0xFF;
        bytes[88] = 'a';
        bytes[90] = bytes[91] = bytes[92] = bytes[93] = 0xFF;
        bytes[102] = 0;
        bytes[103] = 1;
        bytes[134] = 7;
        bytes[135] = 9;
        StreamContext context(std::move(bytes));
        auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
        Loader_XAnimParts loader(context.zone, *context.stream, context.load);
        REQUIRE_NOTHROW(loader.Load(&asset));
        REQUIRE(static_cast<std::uint8_t>(asset->deltaPart->trans->u.frames.indices._1[0]) == 7u);
        REQUIRE(static_cast<std::uint8_t>(asset->deltaPart->trans->u.frames.indices._1[1]) == 9u);
        REQUIRE(context.source.Pos() == 136);
    }

    SECTION("constant quat has four signed components at either frame-count width")
    {
        for (const auto frames : {255u, 256u})
        {
            std::vector<std::uint8_t> bytes(115u, 0u);
            std::fill_n(bytes.begin(), 4u, 0xFFu);
            bytes[5] = 1; // one dataByte
            bytes[14] = static_cast<std::uint8_t>(frames >> 8u);
            bytes[15] = static_cast<std::uint8_t>(frames);
            bytes[0x37] = 1;
            std::fill_n(bytes.begin() + 84u, 4u, 0xFFu);
            bytes[88] = 'a';
            std::fill_n(bytes.begin() + 98u, 4u, 0xFFu);
            constexpr std::array<std::uint8_t, 8> FRAME{0x80, 0, 0xFF, 0xFF, 0, 1, 0x7F, 0xFF};
            std::copy(FRAME.begin(), FRAME.end(), bytes.begin() + 106u);
            bytes[114] = 0xA5;
            StreamContext context(bytes);
            auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
            Loader_XAnimParts loader(context.zone, *context.stream, context.load);
            REQUIRE_NOTHROW(loader.Load(&asset));
            REQUIRE(asset->deltaPart->quat->size == 0u);
            const auto& values = asset->deltaPart->quat->u.frame0.value;
            REQUIRE(values[0] == std::numeric_limits<std::int16_t>::min());
            REQUIRE(values[1] == -1);
            REQUIRE(values[2] == 1);
            REQUIRE(values[3] == std::numeric_limits<std::int16_t>::max());
            REQUIRE(*asset->dataByte == 0xA5u);
            REQUIRE(asset->dataByte - context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() == 28);
            REQUIRE(context.source.Pos() == 115);
        }
    }

    SECTION("byte-index quat frames and null-frame pointer preserve the following payload")
    {
        for (const bool hasFrames : {false, true})
        {
            std::vector<std::uint8_t> bytes(129u, 0u);
            std::fill_n(bytes.begin(), 4u, 0xFFu);
            bytes[5] = 1;
            bytes[15] = 255;
            bytes[0x37] = 1;
            std::fill_n(bytes.begin() + 84u, 4u, 0xFFu);
            bytes[88] = 'a';
            std::fill_n(bytes.begin() + 98u, 4u, 0xFFu);
            bytes[103] = 1; // two dynamic samples
            if (hasFrames)
                std::fill_n(bytes.begin() + 106u, 4u, 0xFFu);
            bytes[110] = 1;
            bytes[111] = 255;
            bytes[112] = 0x80; // first quaternion starts at signed minimum
            bytes[126] = 0x7F;
            bytes[127] = 0xFF; // last component is signed maximum
            bytes[128] = 0xA5;
            if (!hasFrames)
                bytes.erase(bytes.begin() + 112u, bytes.begin() + 128u);
            StreamContext context(bytes);
            auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
            Loader_XAnimParts loader(context.zone, *context.stream, context.load);
            REQUIRE_NOTHROW(loader.Load(&asset));
            const auto* quat = asset->deltaPart->quat;
            REQUIRE(quat->size == 1u);
            REQUIRE(static_cast<unsigned char>(quat->u.frames.indices._1[1]) == 255u);
            REQUIRE((quat->u.frames.frames != nullptr) == hasFrames);
            if (hasFrames)
            {
                REQUIRE(quat->u.frames.frames[0].value[0] == std::numeric_limits<std::int16_t>::min());
                REQUIRE(quat->u.frames.frames[1].value[3] == std::numeric_limits<std::int16_t>::max());
            }
            REQUIRE(*asset->dataByte == 0xA5u);
            REQUIRE(asset->dataByte - context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() == (hasFrames ? 44 : 26));
            REQUIRE(context.source.Pos() == static_cast<int64_t>(bytes.size()));
        }
    }
}

TEST_CASE("IW5 Xenon XAnimParts null array branches consume no payload", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> bytes(90u, 0u);
    bytes[0] = 0xFF;
    bytes[1] = 0xFF;
    bytes[2] = 0xFF;
    bytes[3] = 0xFF;
    bytes[88] = 'a';
    StreamContext context(std::move(bytes));
    auto* asset = reinterpret_cast<XAnimParts*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    Loader_XAnimParts loader(context.zone, *context.stream, context.load);
    REQUIRE_NOTHROW(loader.Load(&asset));
    REQUIRE(context.source.Pos() == 90);
    REQUIRE(std::string(asset->name) == "a");
    REQUIRE(asset->names == nullptr);
    REQUIRE(asset->notify == nullptr);
    REQUIRE(asset->dataByte == nullptr);
    REQUIRE(asset->dataShort == nullptr);
    REQUIRE(asset->dataInt == nullptr);
    REQUIRE(asset->randomDataShort == nullptr);
    REQUIRE(asset->randomDataByte == nullptr);
    REQUIRE(asset->randomDataInt == nullptr);
    REQUIRE(asset->indices.data == nullptr);
    REQUIRE(asset->deltaPart == nullptr);
}

struct GfxWorldDependencyExpectation
{
    const void* pointer;
    asset_type_t type;
    const char* origin;
};

std::uint64_t GfxMul(const std::uint64_t left, const std::uint64_t right)
{
    REQUIRE((left == 0u || right <= std::numeric_limits<std::uint64_t>::max() / left));
    return left * right;
}

void CheckGfxBuffer(
    const GfxWorldBuffer& buffer, const std::uint32_t selector, const std::uint64_t bytes, const StreamContext& context, const bool runtime = false)
{
    REQUIRE(bytes <= std::numeric_limits<size_t>::max());
    REQUIRE(buffer.bytes == (selector ? static_cast<size_t>(bytes) : 0u));
    REQUIRE(bool(buffer.data) == bool(selector));
    if (runtime && buffer.data)
        REQUIRE(IsInside(buffer.data, *context.blocks[XFILE_BLOCK_RUNTIME], buffer.bytes));
}

template<typename T> void CheckGfxArray(const GfxWorldArray<T>& array, const std::uint32_t selector, const std::uint32_t count)
{
    REQUIRE(array.count == count);
    REQUIRE(bool(array.data) == bool(selector));
}

void AddGfxDependency(std::vector<GfxWorldDependencyExpectation>& expected, const void* pointer, const asset_type_t type, const char* origin = "")
{
    if (!pointer)
        return;
    if (std::none_of(expected.begin(),
                     expected.end(),
                     [&](const auto& value)
                     {
                         return value.pointer == pointer && value.type == type;
                     }))
        expected.push_back({pointer, type, origin});
}

void CheckGfxDependencies(const XAssetInfoGeneric& info, const std::vector<GfxWorldDependencyExpectation>& expected, const Zone& zone)
{
    if (info.m_dependencies.size() != expected.size())
    {
        std::unordered_map<asset_type_t, size_t> expectedByType, actualByType;
        bool reportedMissing = false;
        for (const auto& requirement : expected)
            ++expectedByType[requirement.type];
        for (const auto* dependency : info.m_dependencies)
            if (dependency)
                ++actualByType[dependency->m_type];
        for (const auto& [type, count] : expectedByType)
            UNSCOPED_INFO("Gfx dependency totals type=" << type << " expected=" << count << " actual=" << actualByType[type]);
        for (const auto& requirement : expected)
        {
            const auto matches = std::count_if(info.m_dependencies.begin(),
                                               info.m_dependencies.end(),
                                               [&](const auto* dependency)
                                               {
                                                   return dependency && dependency->m_type == requirement.type && dependency->m_ptr == requirement.pointer;
                                               });
            if (matches == 1u)
                continue;
            if (!reportedMissing)
            {
                size_t registrations = 0u;
                std::string registrationName;
                for (const auto* registered : zone.m_pools)
                    if (registered->m_type == requirement.type && registered->m_ptr == requirement.pointer)
                    {
                        ++registrations;
                        registrationName = registered->m_name;
                    }
                UNSCOPED_INFO("First missing Gfx dependency type=" << requirement.type << " pointer=" << requirement.pointer << " origin=" << requirement.origin
                                                                   << " registrations=" << registrations << " registration_name=" << registrationName);
                reportedMissing = true;
            }
            INFO("Gfx dependency mismatch type=" << requirement.type << " pointer=" << requirement.pointer << " dependency_matches=" << matches);
            for (const auto* registered : zone.m_pools)
                if (registered->m_type == requirement.type && registered->m_ptr == requirement.pointer)
                    INFO("resolved registration name=" << registered->m_name << " metadata=" << registered);
            for (const auto* dependency : info.m_dependencies)
                if (dependency && dependency->m_type == requirement.type)
                    INFO("actual same-type dependency name=" << dependency->m_name << " pointer=" << dependency->m_ptr << " metadata=" << dependency);
        }
    }
    REQUIRE(info.m_dependencies.size() == expected.size());
    for (const auto& requirement : expected)
        REQUIRE(std::count_if(info.m_dependencies.begin(),
                              info.m_dependencies.end(),
                              [&](const auto* dependency)
                              {
                                  return dependency && dependency->m_type == requirement.type && dependency->m_ptr == requirement.pointer;
                              })
                == 1u);
}

void CheckGfxWorldGeometry(const GfxWorld& world, const StreamContext& context, std::vector<GfxWorldDependencyExpectation>& dependencies)
{
    const auto* source = StoredBytes(world.record);
    const auto skyCount = ReadBe32(source + 0x14u);
    CheckGfxArray(world.skies, ReadBe32(source + 0x18u), skyCount);
    for (size_t i = 0; i < skyCount && world.skies.data; ++i)
    {
        const auto& sky = world.skies.data[i];
        CheckGfxBuffer(sky.surfaceIndices, ReadBe32(StoredBytes(sky.record) + 4u), GfxMul(ReadBe32(StoredBytes(sky.record)), 4u), context);
        AddGfxDependency(dependencies, sky.image, ASSET_TYPE_IMAGE);
    }
    CheckGfxBuffer(world.planes, ReadBe32(source + 0x38u), GfxMul(ReadBe32(source + 8u), 20u), context);
    CheckGfxBuffer(world.nodes, ReadBe32(source + 0x3Cu), GfxMul(ReadBe32(source + 12u), 2u), context);
    const auto cells = ReadBe32(source + 0x34u);
    CheckGfxBuffer(world.runtimeSceneBits, ReadBe32(source + 0x40u), GfxMul(cells, 2048u), context, true);
    CheckGfxBuffer(world.cellTreeCounts, ReadBe32(source + 0x44u), GfxMul(cells, 4u), context);
    CheckGfxArray(world.cellTrees, ReadBe32(source + 0x48u), cells);
    for (size_t i = 0; i < cells && world.cellTrees.data; ++i)
    {
        const auto& cell = world.cellTrees.data[i];
        const auto selector = ReadBe32(StoredBytes(cell.record));
        REQUIRE(bool(cell.trees.data) == bool(selector));
        if (!selector)
            continue; // a null selector intentionally has no allocation, even for a nonzero count.
        REQUIRE(world.cellTreeCounts.data != nullptr);
        REQUIRE(world.cellTreeCounts.bytes >= (i + 1u) * 4u);
        const auto trees = ReadBe32(world.cellTreeCounts.data + i * 4u);
        REQUIRE(cell.trees.count == trees);
        for (size_t j = 0; j < trees; ++j)
        {
            const auto& tree = cell.trees.data[j];
            CheckGfxBuffer(tree.modelIndices, ReadBe32(StoredBytes(tree.record) + 0x20u), GfxMul(ReadBe16(StoredBytes(tree.record) + 0x1Eu), 2u), context);
        }
    }
    CheckGfxArray(world.cells, ReadBe32(source + 0x4Cu), cells);
    for (size_t i = 0; i < cells && world.cells.data; ++i)
    {
        const auto& cell = world.cells.data[i];
        const auto portals = ReadBe32(StoredBytes(cell.record) + 0x18u);
        CheckGfxArray(cell.portals, ReadBe32(StoredBytes(cell.record) + 0x1Cu), portals);
        for (size_t j = 0; j < portals && cell.portals.data; ++j)
        {
            const auto& portal = cell.portals.data[j];
            CheckGfxBuffer(portal.vertices, ReadBe32(StoredBytes(portal.record) + 0x1Cu), GfxMul(StoredBytes(portal.record)[0x22u], 12u), context);
        }
        for (size_t j = 0; j < 2u; ++j)
            CheckGfxBuffer(cell.probeIndices[j], ReadBe32(StoredBytes(cell.record) + 0x24u + j * 8u), StoredBytes(cell.record)[0x20u + j * 8u], context);
    }
}

void CheckGfxWorldDraw(const GfxWorld& world, const StreamContext& context, std::vector<GfxWorldDependencyExpectation>& dependencies)
{
    const auto& draw = world.draw;
    const auto* source = StoredBytes(draw.record);
    const auto reflections = ReadBe32(source);
    CheckGfxArray(draw.reflectionImages, ReadBe32(source + 4u), reflections);
    for (size_t i = 0; i < reflections && draw.reflectionImages.data; ++i)
        AddGfxDependency(dependencies, draw.reflectionImages.data[i].image, ASSET_TYPE_IMAGE);
    CheckGfxBuffer(draw.reflectionOrigins, ReadBe32(source + 8u), GfxMul(reflections, 12u), context);
    CheckGfxBuffer(draw.runtimeTextures[0], ReadBe32(source + 12u), GfxMul(reflections, 52u), context, true);
    const auto references = ReadBe32(source + 0x10u), maps = ReadBe32(source + 0x1Cu);
    CheckGfxBuffer(draw.probeReferenceOrigins, ReadBe32(source + 0x14u), GfxMul(references, 12u), context);
    CheckGfxBuffer(draw.probeReferences, ReadBe32(source + 0x18u), references, context);
    CheckGfxArray(draw.lightmaps, ReadBe32(source + 0x20u), maps);
    for (size_t i = 0; i < maps && draw.lightmaps.data; ++i)
        for (const auto* image : draw.lightmaps.data[i].images)
            AddGfxDependency(dependencies, image, ASSET_TYPE_IMAGE);
    for (size_t i = 0; i < 2u; ++i)
        CheckGfxBuffer(draw.runtimeTextures[i + 1u], ReadBe32(source + 0x24u + i * 4u), GfxMul(maps, 52u), context, true);
    for (const auto* image : draw.additionalImages)
        AddGfxDependency(dependencies, image, ASSET_TYPE_IMAGE);
    CheckGfxBuffer(draw.vertices, ReadBe32(source + 0x38u), GfxMul(ReadBe32(source + 0x34u), 44u), context);
    CheckGfxBuffer(draw.vertexLayers, ReadBe32(source + 0x60u), ReadBe32(source + 0x5Cu), context);
    CheckGfxBuffer(draw.indices, ReadBe32(source + 0x88u), GfxMul(ReadBe32(source + 0x84u), 2u), context);
}

void CheckGfxWorldLightingAndVisibility(const GfxWorld& world, const StreamContext& context, std::vector<GfxWorldDependencyExpectation>& dependencies)
{
    const auto* source = StoredBytes(world.record);
    const auto& grid = world.lightGrid;
    const auto* light = StoredBytes(grid.record);
    std::uint64_t rows = 0u;
    if (ReadBe32(light + 0x1Cu))
    {
        const auto axis = ReadBe32(light + 0x14u);
        REQUIRE(axis <= 2u);
        const auto low = ReadBe16(light + 8u + axis * 2u), high = ReadBe16(light + 14u + axis * 2u);
        REQUIRE(high >= low);
        rows = high - low + 1u;
    }
    CheckGfxBuffer(grid.rowStarts, ReadBe32(light + 0x1Cu), GfxMul(rows, 2u), context);
    CheckGfxBuffer(grid.rawRows, ReadBe32(light + 0x24u), ReadBe32(light + 0x20u), context);
    CheckGfxBuffer(grid.entries, ReadBe32(light + 0x2Cu), GfxMul(ReadBe32(light + 0x28u), 4u), context);
    CheckGfxBuffer(grid.colors, ReadBe32(light + 0x34u), GfxMul(ReadBe32(light + 0x30u), 168u), context);
    CheckGfxBuffer(world.brushModels, ReadBe32(source + 0x138u), GfxMul(ReadBe32(source + 0x134u), 56u), context);
    const auto materials = ReadBe32(source + 0x158u);
    CheckGfxArray(world.materialMemory, ReadBe32(source + 0x15Cu), materials);
    for (size_t i = 0; i < materials && world.materialMemory.data; ++i)
        AddGfxDependency(dependencies, world.materialMemory.data[i].material, ASSET_TYPE_MATERIAL, "materialMemory");
    for (const auto* material : world.sunMaterials)
        AddGfxDependency(dependencies, material, ASSET_TYPE_MATERIAL, "sunMaterials");
    AddGfxDependency(dependencies, world.outdoorImage, ASSET_TYPE_IMAGE);
    const std::uint64_t cells = ReadBe32(source + 0x34u), words = (cells + 31u) / 32u, d0 = ReadBe32(source + 0x29Cu), d1 = ReadBe32(source + 0x2A0u),
                        lights = ReadBe32(source + 0x20u);
    const auto nonSun = std::max<std::int64_t>(0, std::int64_t(lights) - ReadBe32(source + 0x1Cu) - 1);
    const std::uint64_t lengths[8] = {GfxMul(GfxMul(words, cells), 4u),
                                      GfxMul(words, 4u),
                                      GfxMul(d0, 6u),
                                      GfxMul(d1, 4u),
                                      GfxMul(nonSun, 32768u),
                                      GfxMul(GfxMul(nonSun, d0), 4u),
                                      GfxMul(GfxMul(nonSun, d1), 4u),
                                      d0};
    for (size_t i = 0; i < 8u; ++i)
        CheckGfxBuffer(world.runtimeLighting[i], ReadBe32(source + 0x204u + i * 4u), lengths[i], context, true);
    const auto& stat = world.staticVisibility;
    const auto* visibility = StoredBytes(stat.record);
    const auto models = ReadBe32(visibility), surfaces = ReadBe32(source + 0x10u);
    for (size_t i = 0; i < 6u; ++i)
        CheckGfxBuffer(stat.runtimeVisibility[i], ReadBe32(visibility + 0x30u + i * 4u), ReadBe32(visibility + (i < 3u ? 0u : 4u)), context, true);
    CheckGfxBuffer(stat.sortedSurfaceIndices, ReadBe32(visibility + 0x48u), GfxMul(ReadBe32(visibility + 4u), 2u), context);
    CheckGfxBuffer(stat.modelInstances, ReadBe32(visibility + 0x4Cu), GfxMul(models, 36u), context);
    CheckGfxArray(stat.surfaces, ReadBe32(visibility + 0x50u), surfaces);
    for (size_t i = 0; i < surfaces && stat.surfaces.data; ++i)
        AddGfxDependency(dependencies, stat.surfaces.data[i].material, ASSET_TYPE_MATERIAL, "staticVisibility.surfaces");
    CheckGfxBuffer(stat.surfaceBounds, ReadBe32(visibility + 0x54u), GfxMul(surfaces, 32u), context);
    CheckGfxArray(stat.models, ReadBe32(visibility + 0x58u), models);
    for (size_t i = 0; i < models && stat.models.data; ++i)
        AddGfxDependency(dependencies, stat.models.data[i].model, ASSET_TYPE_XMODEL);
    CheckGfxBuffer(stat.runtimeSurfaceMaterials, ReadBe32(visibility + 0x5Cu), GfxMul(surfaces, 8u), context, true);
    CheckGfxBuffer(stat.runtimeSurfaceBits, ReadBe32(visibility + 0x60u), GfxMul(ReadBe32(visibility + 0x2Cu), 4u), context, true);
    const auto& dynamic = world.dynamicVisibility;
    const unsigned offsets[8] = {0x10u, 0x14u, 0x18u, 0x24u, 0x1Cu, 0x28u, 0x20u, 0x2Cu};
    for (size_t i = 0; i < 8u; ++i)
    {
        const auto count = ReadBe32(StoredBytes(dynamic.record) + (i % 2u) * 4u);
        CheckGfxBuffer(dynamic.runtime[i], ReadBe32(StoredBytes(dynamic.record) + offsets[i]), GfxMul(count, i < 2u ? GfxMul(cells, 4u) : 32u), context, true);
    }
    CheckGfxBuffer(world.heroLights, ReadBe32(source + 0x2CCu), GfxMul(ReadBe32(source + 0x2C8u), 68u), context);
}
