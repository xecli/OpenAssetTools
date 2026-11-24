#include "Cryptography.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/structureddatadef/structureddatadef_boundary_reader.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace IW5Xenon;

namespace
{
    void Be32(std::vector<std::uint8_t>& bytes, const std::uint32_t value)
    {
        for (std::size_t index = 0u; index < 4u; ++index)
            bytes.push_back(static_cast<std::uint8_t>(value >> (24u - index * 8u)));
    }

    void SetBe32(std::vector<std::uint8_t>& bytes, const std::size_t offset, const std::uint32_t value)
    {
        REQUIRE(offset + 4u <= bytes.size());
        for (std::size_t index = 0u; index < 4u; ++index)
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (24u - index * 8u));
    }

    void Be16(std::vector<std::uint8_t>& bytes, const std::uint16_t value)
    {
        bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
    }

    void Name(std::vector<std::uint8_t>& bytes, const char* value)
    {
        bytes.insert(bytes.end(), value, value + std::char_traits<char>::length(value));
        bytes.push_back(0u);
    }

    // One def header in wire order: 13 u32 = 52 bytes.
    void DefHeader(std::vector<std::uint8_t>& bytes,
                   const std::uint32_t version,
                   const std::uint32_t enumCount,
                   const std::uint32_t structCount,
                   const std::uint32_t indexedArrayCount,
                   const std::uint32_t enumedArrayCount,
                   const std::uint32_t unionValue)
    {
        Be32(bytes, version);
        Be32(bytes, 0xDEADBEEFu); // formatChecksum (opaque)
        Be32(bytes, enumCount);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);
        Be32(bytes, structCount);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);
        Be32(bytes, indexedArrayCount);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);
        Be32(bytes, enumedArrayCount);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);
        Be32(bytes, 2u); // rootType.type (opaque; not interpreted)
        Be32(bytes, unionValue);
        Be32(bytes, 0x40u); // size
    }

    void EnumEntry(std::vector<std::uint8_t>& bytes, const std::uint32_t stringPointer, const std::uint16_t index)
    {
        Be32(bytes, stringPointer);
        Be16(bytes, index);
        Be16(bytes, 0u);
    }

    void StructProperty(std::vector<std::uint8_t>& bytes, const std::uint32_t namePointer, const std::uint32_t unionValue)
    {
        Be32(bytes, namePointer);
        Be32(bytes, 3u); // type category (opaque)
        Be32(bytes, unionValue);
        Be32(bytes, 0u); // offset
        Be32(bytes, 0u); // validation
    }

    // Two defs, with two enums and two structs in the first def so the
    // per-element payload order is observable: enum block, enum0 entries,
    // enum0 strings, enum1 entries, enum1 strings, struct block, struct0
    // properties, struct0 strings, struct1 properties, struct1 strings. The set
    // name is 18 bytes with its NUL, so defs[] starts at body+0x1E (2 mod 4).
    std::vector<std::uint8_t> RichBody(const std::uint32_t unionValue = 0x21000000u)
    {
        std::vector<std::uint8_t> bytes;
        Be32(bytes, STRUCTURED_DATA_FOLLOW); // set name
        Be32(bytes, 2u);                     // defCount
        Be32(bytes, STRUCTURED_DATA_FOLLOW); // defs
        Name(bytes, "mp/playerdata.def");    // 17 characters + NUL = 18 bytes

        DefHeader(bytes, 7u, 2u, 2u, 1u, 1u, unionValue);
        DefHeader(bytes, 8u, 0u, 0u, 0u, 0u, unionValue);

        // def[0] enum block (2 x 12), then each enum's entries and strings.
        Be32(bytes, 1u);
        Be32(bytes, 4u);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);
        Be32(bytes, 1u);
        Be32(bytes, 4u);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);

        EnumEntry(bytes, STRUCTURED_DATA_FOLLOW, 0u);
        Name(bytes, "e0");
        EnumEntry(bytes, STRUCTURED_DATA_FOLLOW, 1u);
        Name(bytes, "e1");

        // def[0] struct block (2 x 16), then each struct's properties and strings.
        Be32(bytes, 1u);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);
        Be32(bytes, 0x10u);
        Be32(bytes, 0u);
        Be32(bytes, 1u);
        Be32(bytes, STRUCTURED_DATA_FOLLOW);
        Be32(bytes, 0x10u);
        Be32(bytes, 0u);

        StructProperty(bytes, STRUCTURED_DATA_FOLLOW, unionValue);
        Name(bytes, "s0");
        StructProperty(bytes, STRUCTURED_DATA_FOLLOW, unionValue);
        Name(bytes, "s1");

        // def[0] indexed-array block (1 x 16) and enumed-array block (1 x 16).
        Be32(bytes, 4u);
        Be32(bytes, 8u);
        Be32(bytes, unionValue);
        Be32(bytes, 4u);
        Be32(bytes, 0u);
        Be32(bytes, 9u);
        Be32(bytes, unionValue);
        Be32(bytes, 4u);

        // def[1] has no payloads.
        return bytes;
    }

    class SddInput final : public ILoadingStream
    {
    public:
        explicit SddInput(std::vector<std::uint8_t> input)
            : bytes(std::move(input))
        {
        }

        size_t Load(void* destination, size_t count) override
        {
            if (count > bytes.size() - position)
                throw std::out_of_range("StructuredDataDefSet input exhausted");
            std::memcpy(destination, bytes.data() + position, count);
            position += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(position);
        }

        std::vector<std::uint8_t> bytes;
        size_t position{};
    };

    struct SddStreamContext
    {
        explicit SddStreamContext(std::vector<std::uint8_t> bytes)
            : zone("sdd_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned index = 0; index < MAX_XFILE_COUNT; ++index)
            {
                const auto type = index == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : index == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                                 : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("sdd", index, type);
                block->Alloc(index == XFILE_BLOCK_TEMP ? 4096u : 16384u);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        SddInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

} // namespace

TEST_CASE("IW5 Xenon StructuredDataDefSet wire records keep the pinned TU24 sizes", "[iw5][xbox][parser]")
{
    STATIC_REQUIRE(ASSET_TYPE_STRUCTURED_DATA_DEF == 0x28);
    STATIC_REQUIRE(STRUCTURED_DATA_FOLLOW == 0xFFFFFFFFu);
    STATIC_REQUIRE(sizeof(StructuredDataDefSetWire) == 12u);
    STATIC_REQUIRE(sizeof(StructuredDataDefWire) == 52u);
    STATIC_REQUIRE(sizeof(StructuredDataEnumWire) == 12u);
    STATIC_REQUIRE(sizeof(StructuredDataEnumEntryWire) == 8u);
    STATIC_REQUIRE(sizeof(StructuredDataStructWire) == 16u);
    STATIC_REQUIRE(sizeof(StructuredDataStructPropertyWire) == 20u);
    STATIC_REQUIRE(sizeof(StructuredDataIndexedArrayWire) == 16u);
    STATIC_REQUIRE(sizeof(StructuredDataEnumedArrayWire) == 16u);
    STATIC_REQUIRE(offsetof(StructuredDataDefWire, rootTypeU) == 0x2Cu);
    STATIC_REQUIRE(offsetof(StructuredDataDefWire, size) == 0x30u);
    STATIC_REQUIRE(offsetof(StructuredDataEnumEntryWire, index) == 0x04u);
    STATIC_REQUIRE(offsetof(StructuredDataEnumEntryWire, pad) == 0x06u);
    STATIC_REQUIRE(offsetof(StructuredDataStructPropertyWire, validation) == 0x10u);
}

TEST_CASE("IW5 Xenon StructuredDataDefSet boundary reader closes an unaligned nested body", "[iw5][xbox][parser]")
{
    auto body = RichBody();
    const auto expectedEnd = body.size();
    // 12-byte set header + 18-byte inline name puts defs[] at body+0x1E, which is
    // not four-byte aligned. The reader must not insert padding.
    REQUIRE(12u + 18u == 0x1Eu);

    body.push_back(0xA5u);
    body.push_back(0x5Au);

    const auto result = StructuredDataDefSetBoundaryReader::Read(body.data(), expectedEnd, 0u);

    REQUIRE(result.end == expectedEnd);
    REQUIRE(result.defCount == 2u);
    REQUIRE(result.setNameInline);
    REQUIRE(result.setName == "mp/playerdata.def");
    REQUIRE(result.enumCount == 2u);
    REQUIRE(result.structCount == 2u);
    REQUIRE(result.indexedArrayCount == 1u);
    REQUIRE(result.enumedArrayCount == 1u);
    REQUIRE(result.enumEntryCount == 2u);
    REQUIRE(result.structPropertyCount == 2u);
    REQUIRE(result.inlineStringCount == 5u);   // set name + e0 + e1 + s0 + s1
    REQUIRE(result.externalStringCount == 0u); // every string field is FOLLOW
    REQUIRE(body[result.end] == 0xA5u);        // the successor byte is untouched
    REQUIRE(body[result.end + 1u] == 0x5Au);
}

TEST_CASE("IW5 Xenon StructuredDataDefSet sequential reader closes the synthetic source stream", "[iw5][xbox][parser]")
{
    auto bytes = RichBody();
    const auto expectedSize = bytes.size();
    SddStreamContext context(bytes);
    context.stream->PushBlock(XFILE_BLOCK_TEMP);
    const auto result = StructuredDataDefSetBoundaryReader::Consume(*context.stream);
    context.stream->PopBlock();

    REQUIRE(result.end == expectedSize);
    REQUIRE(context.source.position == expectedSize);
    REQUIRE(result.defCount == 2u);
    REQUIRE(result.setNameInline);
    REQUIRE(result.setName == "mp/playerdata.def");
    REQUIRE(result.inlineStringCount == 5u);
}

TEST_CASE("IW5 Xenon StructuredDataDefSet boundary reader keeps per-element string order", "[iw5][xbox][parser]")
{
    auto body = RichBody();
    const auto result = StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u);
    REQUIRE(result.end == body.size());

    // The two enum strings and the two property strings must be read immediately
    // after their own element. Re-ordering the payload bytes to "all entries, then
    // all strings" desynchronises the walk, so the exact closure above is the
    // order witness. Pin the count of inline strings separately.
    REQUIRE(result.inlineStringCount == 5u);
    REQUIRE(result.externalStringCount == 0u);
}

TEST_CASE("IW5 Xenon StructuredDataDefSet boundary reader treats non-FOLLOW strings as external references", "[iw5][xbox][parser]")
{
    SECTION("shared-pool string references consume no source bytes")
    {
        std::vector<std::uint8_t> body;
        Be32(body, STRUCTURED_DATA_FOLLOW);
        Be32(body, 1u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        Name(body, "mp/external.def");
        DefHeader(body, 3u, 1u, 1u, 0u, 0u, 0x21000000u);

        Be32(body, 2u); // enum entryCount
        Be32(body, 8u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        EnumEntry(body, 0x30026032u, 0u); // shared-pool reference
        EnumEntry(body, 0u, 1u);          // null pointer

        Be32(body, 1u); // struct propertyCount
        Be32(body, STRUCTURED_DATA_FOLLOW);
        Be32(body, 0x20u);
        Be32(body, 0u);
        StructProperty(body, 0x30077D10u, 0x21000000u); // shared-pool reference

        const auto result = StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u);
        REQUIRE(result.end == body.size());
        REQUIRE(result.inlineStringCount == 1u);   // only the inline set name
        REQUIRE(result.externalStringCount == 3u); // two entries + one property
        REQUIRE(result.enumEntryCount == 2u);
        REQUIRE(result.structPropertyCount == 1u);
    }

    SECTION("FOLLOW strings add exactly their inline bytes")
    {
        std::vector<std::uint8_t> body;
        Be32(body, STRUCTURED_DATA_FOLLOW);
        Be32(body, 1u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        Name(body, "mp/inline.def");
        DefHeader(body, 3u, 1u, 1u, 0u, 0u, 0x21000000u);

        Be32(body, 2u);
        Be32(body, 8u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        EnumEntry(body, 0x30026032u, 0u);
        EnumEntry(body, STRUCTURED_DATA_FOLLOW, 1u);
        Name(body, "only"); // 5 bytes including NUL

        Be32(body, 1u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        Be32(body, 0x20u);
        Be32(body, 0u);
        StructProperty(body, 0x30077D10u, 0x21000000u);

        const auto result = StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u);
        REQUIRE(result.end == body.size());
        REQUIRE(result.inlineStringCount == 2u);   // set name + enum entry
        REQUIRE(result.externalStringCount == 2u); // one entry + one property
        REQUIRE(result.setName == "mp/inline.def");
    }
}

TEST_CASE("IW5 Xenon StructuredDataDefSet reader rejects positive counts without FOLLOW array pointers", "[iw5][xbox][parser]")
{
    SECTION("defs")
    {
        auto body = RichBody();
        SetBe32(body, 8u, 0u);
        REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u), InvalidAssetLengthException);
    }
    SECTION("def arrays")
    {
        for (const auto pointerOffset : {0x2Au, 0x32u, 0x3Au, 0x42u})
        {
            auto body = RichBody();
            SetBe32(body, pointerOffset, 0u);
            REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u), InvalidAssetLengthException);
        }
    }
    SECTION("enum entries and struct properties")
    {
        auto enumBody = RichBody();
        SetBe32(enumBody, 0x8Eu, 0u);
        REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(enumBody.data(), enumBody.size(), 0u), InvalidAssetLengthException);

        auto structBody = RichBody();
        SetBe32(structBody, 0xB8u, 0u);
        REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(structBody.data(), structBody.size(), 0u), InvalidAssetLengthException);
    }
}

TEST_CASE("IW5 Xenon StructuredDataDefSet boundary reader rejects truncation at every offset", "[iw5][xbox][parser]")
{
    const auto body = RichBody();
    for (std::size_t cut = 0u; cut < body.size(); ++cut)
    {
        INFO("cut=" << cut);
        REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(body.data(), cut, 0u), InvalidAssetLengthException);
    }
    // The intact body still closes, so the loop above is not vacuous.
    REQUIRE(StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u).end == body.size());
}

TEST_CASE("IW5 Xenon StructuredDataDefSet boundary reader rejects an unterminated inline string", "[iw5][xbox][parser]")
{
    std::vector<std::uint8_t> body;
    Be32(body, STRUCTURED_DATA_FOLLOW);
    Be32(body, 1u);
    Be32(body, STRUCTURED_DATA_FOLLOW);
    body.insert(body.end(), {'a', 'b', 'c'}); // no NUL terminator

    REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u), InvalidAssetLengthException);
}

TEST_CASE("IW5 Xenon StructuredDataDefSet boundary reader rejects negative and oversized counts", "[iw5][xbox][parser]")
{
    SECTION("negative def count")
    {
        std::vector<std::uint8_t> body;
        Be32(body, 0u);          // null set name
        Be32(body, 0xFFFFFFFFu); // defCount = -1
        Be32(body, STRUCTURED_DATA_FOLLOW);
        REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u), InvalidAssetLengthException);
    }

    SECTION("oversized def count")
    {
        std::vector<std::uint8_t> body;
        Be32(body, 0u);
        Be32(body, STRUCTURED_DATA_MAX_COUNT + 1u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u), InvalidAssetLengthException);
    }

    SECTION("negative enum entry count")
    {
        std::vector<std::uint8_t> body;
        Be32(body, 0u);
        Be32(body, 1u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        DefHeader(body, 1u, 1u, 0u, 0u, 0u, 0u);
        Be32(body, 0xFFFFFFFFu); // enum entryCount = -1
        Be32(body, 0u);
        Be32(body, STRUCTURED_DATA_FOLLOW);
        REQUIRE_THROWS_AS(StructuredDataDefSetBoundaryReader::Read(body.data(), body.size(), 0u), InvalidAssetLengthException);
    }
}

TEST_CASE("IW5 Xenon StructuredDataDefSet boundary reader does not interpret union bytes", "[iw5][xbox][parser]")
{
    const auto first = RichBody(0x21000000u);
    const auto second = RichBody(0x08080808u);
    REQUIRE(first.size() == second.size());

    const auto firstResult = StructuredDataDefSetBoundaryReader::Read(first.data(), first.size(), 0u);
    const auto secondResult = StructuredDataDefSetBoundaryReader::Read(second.data(), second.size(), 0u);
    REQUIRE(firstResult.end == first.size());
    REQUIRE(secondResult.end == second.size());
    REQUIRE(firstResult.end == secondResult.end);
}
