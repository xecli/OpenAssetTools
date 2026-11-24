#include "structureddatadef_boundary_reader.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Zone/Stream/ZoneInputStream.h"

#include <vector>

using namespace IW5Xenon;

namespace
{
    static_assert(ASSET_TYPE_STRUCTURED_DATA_DEF == 0x28, "StructuredDataDefSet boundary reader is pinned to the Xenon type-40 enum");

    [[noreturn]] void Fail(const char* field, const std::size_t value)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_STRUCTURED_DATA_DEF, field, static_cast<std::int32_t>(value));
    }

    [[noreturn]] void FailCount(const char* field, const std::int32_t value)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_STRUCTURED_DATA_DEF, field, value);
    }

    std::int32_t GuardCount(const std::uint32_t raw, const char* field)
    {
        const auto value = static_cast<std::int32_t>(raw);
        if (value < 0 || static_cast<std::uint32_t>(value) > STRUCTURED_DATA_MAX_COUNT)
            FailCount(field, value);
        return value;
    }

    void RequireFollowingArray(const std::uint32_t rawCount, const std::uint32_t pointer, const char* field)
    {
        const auto count = GuardCount(rawCount, field);
        if (count > 0 && pointer != STRUCTURED_DATA_FOLLOW)
            Fail(field, pointer);
    }

    // Big-endian cursor bounded by the supplied buffer. Every read is checked
    // before it is performed, so the reader can never step past the bound.
    class Cursor final
    {
    public:
        Cursor(const std::uint8_t* data, const std::size_t size, const std::size_t offset)
            : m_data(data),
              m_size(size),
              m_position(offset)
        {
            if (offset > size)
                Fail("StructuredDataDefSet body offset", offset);
        }

        [[nodiscard]] std::size_t Position() const
        {
            return m_position;
        }

        std::uint32_t U32(const char* field)
        {
            Require(4u, field);
            const auto* at = m_data + m_position;
            m_position += 4u;
            return (std::uint32_t(at[0]) << 24u) | (std::uint32_t(at[1]) << 16u) | (std::uint32_t(at[2]) << 8u) | std::uint32_t(at[3]);
        }

        std::uint16_t U16(const char* field)
        {
            Require(2u, field);
            const auto* at = m_data + m_position;
            m_position += 2u;
            return static_cast<std::uint16_t>((std::uint16_t(at[0]) << 8u) | std::uint16_t(at[1]));
        }

        // Consumes one NUL-terminated string and returns its length in bytes
        // including the NUL terminator.
        std::string CString(const char* field)
        {
            const auto start = m_position;
            while (m_position < m_size)
            {
                const bool terminated = m_data[m_position] == 0u;
                ++m_position;
                if (terminated)
                    return std::string(reinterpret_cast<const char*>(m_data + start), m_position - start - 1u);
            }
            Fail(field, start);
        }

        void SkipCString(const char* field)
        {
            while (m_position < m_size)
            {
                if (m_data[m_position++] == 0u)
                    return;
            }
            Fail(field, m_position);
        }

    private:
        void Require(const std::size_t count, const char* field)
        {
            if (m_position > m_size || count > m_size - m_position)
                Fail(field, m_position);
        }

        const std::uint8_t* m_data;
        std::size_t m_size;
        std::size_t m_position;
    };
} // namespace

template<typename TCursor> StructuredDataDefSetBoundaryReader::Result Parse(TCursor& cursor)
{
    using Result = StructuredDataDefSetBoundaryReader::Result;
    Result result{};

    const auto namePointer = cursor.U32("StructuredDataDefSet name pointer");
    const auto defCountRaw = cursor.U32("StructuredDataDefSet defCount");
    const auto defsPointer = cursor.U32("StructuredDataDefSet defs pointer");

    if (namePointer == STRUCTURED_DATA_FOLLOW)
    {
        result.setName = cursor.CString("StructuredDataDefSet name string");
        result.setNameInline = true;
        ++result.inlineStringCount;
    }
    else if (namePointer != 0u)
    {
        // Shared-pool reference: consumes no source bytes.
        ++result.externalStringCount;
    }

    result.defCount = static_cast<std::uint32_t>(GuardCount(defCountRaw, "StructuredDataDefSet def count"));
    RequireFollowingArray(defCountRaw, defsPointer, "StructuredDataDefSet defs pointer");

    // Rule: the whole fixed-record block is written before any of its element
    // payloads. All StructuredDataDef headers therefore precede every payload.
    std::vector<StructuredDataDefWire> defs;
    defs.reserve(result.defCount);
    for (std::uint32_t defIndex = 0u; defIndex < result.defCount; ++defIndex)
    {
        StructuredDataDefWire def{};
        def.version = cursor.U32("StructuredDataDefSet def version");
        def.formatChecksum = cursor.U32("StructuredDataDefSet def formatChecksum");
        def.enumCount = cursor.U32("StructuredDataDefSet def enumCount");
        def.enums = cursor.U32("StructuredDataDefSet def enums pointer");
        def.structCount = cursor.U32("StructuredDataDefSet def structCount");
        def.structs = cursor.U32("StructuredDataDefSet def structs pointer");
        def.indexedArrayCount = cursor.U32("StructuredDataDefSet def indexedArrayCount");
        def.indexedArrays = cursor.U32("StructuredDataDefSet def indexedArrays pointer");
        def.enumedArrayCount = cursor.U32("StructuredDataDefSet def enumedArrayCount");
        def.enumedArrays = cursor.U32("StructuredDataDefSet def enumedArrays pointer");
        def.rootTypeType = cursor.U32("StructuredDataDefSet def rootType.type");
        def.rootTypeU = cursor.U32("StructuredDataDefSet def rootType.u");
        def.size = cursor.U32("StructuredDataDefSet def size");
        defs.push_back(def);
    }

    // Rule: each def's payloads are written completely, in def order, and inside
    // the def each array kind is written completely before the next kind.
    for (const auto& def : defs)
    {
        RequireFollowingArray(def.enumCount, def.enums, "StructuredDataDefSet enums pointer");
        RequireFollowingArray(def.structCount, def.structs, "StructuredDataDefSet structs pointer");
        RequireFollowingArray(def.indexedArrayCount, def.indexedArrays, "StructuredDataDefSet indexed arrays pointer");
        RequireFollowingArray(def.enumedArrayCount, def.enumedArrays, "StructuredDataDefSet enumed arrays pointer");
        const auto enumCount = GuardCount(def.enumCount, "StructuredDataDefSet def enumCount");
        std::vector<StructuredDataEnumWire> enums;
        enums.reserve(static_cast<std::size_t>(enumCount));
        for (std::int32_t enumIndex = 0; enumIndex < enumCount; ++enumIndex)
        {
            StructuredDataEnumWire value{};
            value.entryCount = cursor.U32("StructuredDataDefSet enum entryCount");
            value.reservedEntryCount = cursor.U32("StructuredDataDefSet enum reservedEntryCount");
            value.entries = cursor.U32("StructuredDataDefSet enum entries pointer");
            enums.push_back(value);
        }
        result.enumCount += static_cast<std::uint64_t>(enumCount);

        // Rule: an element's own strings are consumed immediately after that
        // element's payload block, not after the whole array.
        for (const auto& value : enums)
        {
            RequireFollowingArray(value.entryCount, value.entries, "StructuredDataDefSet enum entries pointer");
            const auto entryCount = GuardCount(value.entryCount, "StructuredDataDefSet enum entry count");
            std::vector<StructuredDataEnumEntryWire> entries;
            entries.reserve(static_cast<std::size_t>(entryCount));
            for (std::int32_t entryIndex = 0; entryIndex < entryCount; ++entryIndex)
            {
                StructuredDataEnumEntryWire entry{};
                entry.string = cursor.U32("StructuredDataDefSet enum entry string pointer");
                entry.index = cursor.U16("StructuredDataDefSet enum entry index");
                entry.pad = cursor.U16("StructuredDataDefSet enum entry padding");
                entries.push_back(entry);
            }
            result.enumEntryCount += static_cast<std::uint64_t>(entryCount);

            for (const auto& entry : entries)
            {
                if (entry.string == STRUCTURED_DATA_FOLLOW)
                {
                    cursor.SkipCString("StructuredDataDefSet enum entry string");
                    ++result.inlineStringCount;
                }
                else
                {
                    ++result.externalStringCount;
                }
            }
        }

        const auto structCount = GuardCount(def.structCount, "StructuredDataDefSet def structCount");
        std::vector<StructuredDataStructWire> structs;
        structs.reserve(static_cast<std::size_t>(structCount));
        for (std::int32_t structIndex = 0; structIndex < structCount; ++structIndex)
        {
            StructuredDataStructWire value{};
            value.propertyCount = cursor.U32("StructuredDataDefSet struct propertyCount");
            value.properties = cursor.U32("StructuredDataDefSet struct properties pointer");
            value.size = cursor.U32("StructuredDataDefSet struct size");
            value.bitOffset = cursor.U32("StructuredDataDefSet struct bitOffset");
            structs.push_back(value);
        }
        result.structCount += static_cast<std::uint64_t>(structCount);

        for (const auto& value : structs)
        {
            RequireFollowingArray(value.propertyCount, value.properties, "StructuredDataDefSet struct properties pointer");
            const auto propertyCount = GuardCount(value.propertyCount, "StructuredDataDefSet struct property count");
            std::vector<StructuredDataStructPropertyWire> properties;
            properties.reserve(static_cast<std::size_t>(propertyCount));
            for (std::int32_t propertyIndex = 0; propertyIndex < propertyCount; ++propertyIndex)
            {
                StructuredDataStructPropertyWire property{};
                property.name = cursor.U32("StructuredDataDefSet struct property name pointer");
                property.type = cursor.U32("StructuredDataDefSet struct property type");
                property.typeU = cursor.U32("StructuredDataDefSet struct property type.u");
                property.offset = cursor.U32("StructuredDataDefSet struct property offset");
                property.validation = cursor.U32("StructuredDataDefSet struct property validation");
                properties.push_back(property);
            }
            result.structPropertyCount += static_cast<std::uint64_t>(propertyCount);

            for (const auto& property : properties)
            {
                if (property.name == STRUCTURED_DATA_FOLLOW)
                {
                    cursor.SkipCString("StructuredDataDefSet struct property name");
                    ++result.inlineStringCount;
                }
                else
                {
                    ++result.externalStringCount;
                }
            }
        }

        const auto indexedArrayCount = GuardCount(def.indexedArrayCount, "StructuredDataDefSet def indexedArrayCount");
        for (std::int32_t arrayIndex = 0; arrayIndex < indexedArrayCount; ++arrayIndex)
        {
            (void)cursor.U32("StructuredDataDefSet indexed array size");
            (void)cursor.U32("StructuredDataDefSet indexed array element type");
            (void)cursor.U32("StructuredDataDefSet indexed array element type.u");
            (void)cursor.U32("StructuredDataDefSet indexed array element size");
        }
        result.indexedArrayCount += static_cast<std::uint64_t>(indexedArrayCount);

        const auto enumedArrayCount = GuardCount(def.enumedArrayCount, "StructuredDataDefSet def enumedArrayCount");
        for (std::int32_t arrayIndex = 0; arrayIndex < enumedArrayCount; ++arrayIndex)
        {
            (void)cursor.U32("StructuredDataDefSet enumed array enumIndex");
            (void)cursor.U32("StructuredDataDefSet enumed array element type");
            (void)cursor.U32("StructuredDataDefSet enumed array element type.u");
            (void)cursor.U32("StructuredDataDefSet enumed array element size");
        }
        result.enumedArrayCount += static_cast<std::uint64_t>(enumedArrayCount);
    }

    result.end = cursor.Position();
    return result;
}

StructuredDataDefSetBoundaryReader::Result
    StructuredDataDefSetBoundaryReader::Read(const std::uint8_t* data, const std::size_t size, const std::size_t bodyOffset)
{
    if (data == nullptr && size != 0u)
        Fail("StructuredDataDefSet data pointer", 0u);
    Cursor cursor(data, size, bodyOffset);
    return Parse(cursor);
}

StructuredDataDefSetBoundaryReader::Result StructuredDataDefSetBoundaryReader::Consume(ZoneInputStream& stream)
{
    class StreamCursor final
    {
    public:
        explicit StreamCursor(ZoneInputStream& source)
            : m_stream(source)
        {
        }

        std::size_t Position() const
        {
            return m_position;
        }

        std::uint32_t U32(const char*)
        {
            const auto fill = m_stream.LoadWithFill(4u);
            const auto* b = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
            m_position += 4u;
            return (std::uint32_t(b[0]) << 24u) | (std::uint32_t(b[1]) << 16u) | (std::uint32_t(b[2]) << 8u) | b[3];
        }

        std::uint16_t U16(const char*)
        {
            const auto fill = m_stream.LoadWithFill(2u);
            const auto* b = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
            m_position += 2u;
            return static_cast<std::uint16_t>((std::uint16_t(b[0]) << 8u) | b[1]);
        }

        std::string CString(const char* field)
        {
            std::string value;
            for (std::size_t length = 0u; length < 1024u * 1024u; ++length)
            {
                const auto fill = m_stream.LoadWithFill(1u);
                const auto byte = *static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
                ++m_position;
                if (byte == 0u)
                    return value;
                value.push_back(static_cast<char>(byte));
            }
            Fail(field, m_position);
        }

        void SkipCString(const char* field)
        {
            for (std::size_t length = 0u; length < 1024u * 1024u; ++length)
            {
                const auto fill = m_stream.LoadWithFill(1u);
                const auto byte = *static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
                ++m_position;
                if (byte == 0u)
                    return;
            }
            Fail(field, m_position);
        }

    private:
        ZoneInputStream& m_stream;
        std::size_t m_position{};
    } cursor(stream);

    return Parse(cursor);
}
