/*
This makes sure that the zone output stream marks and aliases data that follows a pointer as the IW5 Xbox 360 linker does
once AliasPointerFields is called.

- A pointer written to a normal block whose data is written to the temp block is marked following (-1); a later pointer
  to the same data aliases the first pointer's own address, which holds the data's final address once loaded
- A pointer written to the temp block is marked as an insert (-2) and aliased at the insert pointer it reserves
- A pointer in a normal block followed by an array in the temp block reserves no insert pointer either
- Without AliasPointerFields every pointer followed by temp data is an insert
*/

#include "Zone/Stream/InMemoryZoneData.h"
#include "Zone/Stream/ZoneOutputStream.h"
#include "Zone/XBlock.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <memory>
#include <vector>

namespace
{
    constexpr block_t BLOCK_TEMP = 0;
    constexpr block_t BLOCK_VIRTUAL = 1;
    constexpr unsigned BLOCK_BITS = 4u;

    struct Record
    {
        std::uint32_t value;
    };

    std::uint32_t ReadBigEndian32(const void* bytes)
    {
        const auto* b = static_cast<const std::uint8_t*>(bytes);
        return static_cast<std::uint32_t>(b[0]) << 24u | static_cast<std::uint32_t>(b[1]) << 16u | static_cast<std::uint32_t>(b[2]) << 8u | b[3];
    }

    class StreamFixture
    {
    public:
        explicit StreamFixture(const bool aliasPointerFields)
            : m_temp("temp", BLOCK_TEMP, XBlockType::BLOCK_TYPE_TEMP),
              m_virtual("virtual", BLOCK_VIRTUAL, XBlockType::BLOCK_TYPE_NORMAL),
              m_blocks{&m_temp, &m_virtual}
        {
            m_stream = ZoneOutputStream::Create(32u, BLOCK_BITS, m_blocks, BLOCK_VIRTUAL, m_data, true);
            if (aliasPointerFields)
                m_stream->AliasPointerFields();
        }

        // Writes a pointer to record in the given block, followed in the temp block by the record unless it was written
        // before. Returns the written pointer's address.
        void* WritePointer(const block_t block, Record& record)
        {
            m_stream->PushBlock(block);
            m_stream->Align(4);
            const auto field = m_stream->WriteWithFill(4u).Offset();
            m_stream->PushBlock(BLOCK_TEMP);
            if (m_stream->ReusableShouldWrite(&record, field))
            {
                m_stream->Align(4);
                m_stream->ReusableAddOffset(&record);
                m_stream->MarkFollowing(field);
                m_stream->Write(&record);
            }
            m_stream->PopBlock();
            m_stream->PopBlock();
            return field.Offset();
        }

        XBlock m_temp;
        XBlock m_virtual;
        std::vector<XBlock*> m_blocks;
        InMemoryZoneData m_data;
        std::unique_ptr<ZoneOutputStream> m_stream;
    };

    TEST_CASE("IW5 Xenon aliases data at the pointer in a normal block that it follows", "[iw5][xbox][system]")
    {
        StreamFixture fixture(true);
        Record record{0x12345678u};
        fixture.m_stream->PushBlock(BLOCK_VIRTUAL);
        fixture.m_stream->IncBlockPos(8u);

        const auto* first = fixture.WritePointer(BLOCK_VIRTUAL, record);
        const auto* second = fixture.WritePointer(BLOCK_VIRTUAL, record);

        CHECK(ReadBigEndian32(first) == 0xFFFFFFFFu);
        // Block 1, offset 8 (the first pointer), plus one.
        CHECK(ReadBigEndian32(second) == ((1u << (32u - BLOCK_BITS)) | 8u) + 1u);
        // No insert pointer was reserved: the second pointer follows the first one.
        CHECK(fixture.m_virtual.m_buffer_size == 16u);
    }

    TEST_CASE("IW5 Xenon reserves no insert pointer for an array behind a pointer in a normal block", "[iw5][xbox][system]")
    {
        StreamFixture fixture(true);
        Record records[3]{{1u}, {2u}, {3u}};
        fixture.m_stream->PushBlock(BLOCK_VIRTUAL);
        fixture.m_stream->IncBlockPos(8u);

        fixture.m_stream->Align(4);
        const auto field = fixture.m_stream->WriteWithFill(4u).Offset();
        fixture.m_stream->PushBlock(BLOCK_TEMP);
        REQUIRE(fixture.m_stream->ReusableShouldWrite(records, field));
        fixture.m_stream->Align(4);
        fixture.m_stream->ReusableAddOffset(records, 3u);
        fixture.m_stream->MarkFollowing(field);
        fixture.m_stream->Write(records, 3u);
        fixture.m_stream->PopBlock();

        CHECK(ReadBigEndian32(field.Offset()) == 0xFFFFFFFFu);
        CHECK(fixture.m_virtual.m_buffer_size == 12u);
    }

    TEST_CASE("IW5 Xenon gives a pointer in temp memory an insert pointer", "[iw5][xbox][system]")
    {
        StreamFixture fixture(true);
        Record record{0x12345678u};
        fixture.m_stream->PushBlock(BLOCK_VIRTUAL);
        fixture.m_stream->IncBlockPos(8u);

        const auto* first = fixture.WritePointer(BLOCK_TEMP, record);
        const auto* second = fixture.WritePointer(BLOCK_VIRTUAL, record);

        CHECK(ReadBigEndian32(first) == 0xFFFFFFFEu);
        // The insert pointer is reserved in the virtual block at offset 8.
        CHECK(ReadBigEndian32(second) == ((1u << (32u - BLOCK_BITS)) | 8u) + 1u);
        CHECK(fixture.m_virtual.m_buffer_size == 16u);
    }

    TEST_CASE("IW5 Xenon stream without pointer field aliases inserts every pointer followed by temp data", "[iw5][xbox][system]")
    {
        StreamFixture fixture(false);
        Record record{0x12345678u};
        fixture.m_stream->PushBlock(BLOCK_VIRTUAL);
        fixture.m_stream->IncBlockPos(8u);

        const auto* first = fixture.WritePointer(BLOCK_VIRTUAL, record);
        const auto* second = fixture.WritePointer(BLOCK_VIRTUAL, record);

        CHECK(ReadBigEndian32(first) == 0xFFFFFFFEu);
        // The insert pointer is reserved after the first pointer, at offset 12.
        CHECK(ReadBigEndian32(second) == ((1u << (32u - BLOCK_BITS)) | 12u) + 1u);
        CHECK(fixture.m_virtual.m_buffer_size == 20u);
    }
} // namespace
