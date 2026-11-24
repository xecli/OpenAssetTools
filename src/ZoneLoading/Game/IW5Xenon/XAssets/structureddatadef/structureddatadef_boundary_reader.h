#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

class ZoneInputStream;

namespace IW5Xenon
{
    // Fixed 32-bit Xenon (big-endian) StructuredDataDefSet wire records. Every
    // field stays opaque here: the reader never decodes a StructuredDataType
    // union member and never resolves a shared-pool pointer. These declarations
    // exist so the layout and offsets can be pinned by static_assert and so a
    // later typed loader has a single place to start from.
    struct StructuredDataDefSetWire
    {
        std::uint32_t name;
        std::uint32_t defCount;
        std::uint32_t defs;
    };

    struct StructuredDataDefWire
    {
        std::uint32_t version;
        std::uint32_t formatChecksum;
        std::uint32_t enumCount;
        std::uint32_t enums;
        std::uint32_t structCount;
        std::uint32_t structs;
        std::uint32_t indexedArrayCount;
        std::uint32_t indexedArrays;
        std::uint32_t enumedArrayCount;
        std::uint32_t enumedArrays;
        std::uint32_t rootTypeType;
        std::uint32_t rootTypeU;
        std::uint32_t size;
    };

    struct StructuredDataEnumWire
    {
        std::uint32_t entryCount;
        std::uint32_t reservedEntryCount;
        std::uint32_t entries;
    };

    struct StructuredDataEnumEntryWire
    {
        std::uint32_t string;
        std::uint16_t index;
        std::uint16_t pad;
    };

    struct StructuredDataStructWire
    {
        std::uint32_t propertyCount;
        std::uint32_t properties;
        std::uint32_t size;
        std::uint32_t bitOffset;
    };

    struct StructuredDataStructPropertyWire
    {
        std::uint32_t name;
        std::uint32_t type;
        std::uint32_t typeU;
        std::uint32_t offset;
        std::uint32_t validation;
    };

    struct StructuredDataIndexedArrayWire
    {
        std::uint32_t arraySize;
        std::uint32_t elementType;
        std::uint32_t elementTypeU;
        std::uint32_t elementSize;
    };

    struct StructuredDataEnumedArrayWire
    {
        std::uint32_t enumIndex;
        std::uint32_t elementType;
        std::uint32_t elementTypeU;
        std::uint32_t elementSize;
    };

    static_assert(sizeof(StructuredDataDefSetWire) == 12u);
    static_assert(sizeof(StructuredDataDefWire) == 52u);
    static_assert(sizeof(StructuredDataEnumWire) == 12u);
    static_assert(sizeof(StructuredDataEnumEntryWire) == 8u);
    static_assert(sizeof(StructuredDataStructWire) == 16u);
    static_assert(sizeof(StructuredDataStructPropertyWire) == 20u);
    static_assert(sizeof(StructuredDataIndexedArrayWire) == 16u);
    static_assert(sizeof(StructuredDataEnumedArrayWire) == 16u);

    static_assert(offsetof(StructuredDataDefSetWire, defCount) == 0x04u);
    static_assert(offsetof(StructuredDataDefSetWire, defs) == 0x08u);
    static_assert(offsetof(StructuredDataDefWire, enumCount) == 0x08u);
    static_assert(offsetof(StructuredDataDefWire, enums) == 0x0Cu);
    static_assert(offsetof(StructuredDataDefWire, structCount) == 0x10u);
    static_assert(offsetof(StructuredDataDefWire, structs) == 0x14u);
    static_assert(offsetof(StructuredDataDefWire, indexedArrayCount) == 0x18u);
    static_assert(offsetof(StructuredDataDefWire, indexedArrays) == 0x1Cu);
    static_assert(offsetof(StructuredDataDefWire, enumedArrayCount) == 0x20u);
    static_assert(offsetof(StructuredDataDefWire, enumedArrays) == 0x24u);
    static_assert(offsetof(StructuredDataDefWire, rootTypeType) == 0x28u);
    static_assert(offsetof(StructuredDataDefWire, rootTypeU) == 0x2Cu);
    static_assert(offsetof(StructuredDataDefWire, size) == 0x30u);
    static_assert(offsetof(StructuredDataEnumEntryWire, index) == 0x04u);
    static_assert(offsetof(StructuredDataEnumEntryWire, pad) == 0x06u);
    static_assert(offsetof(StructuredDataStructPropertyWire, type) == 0x04u);
    static_assert(offsetof(StructuredDataStructPropertyWire, typeU) == 0x08u);
    static_assert(offsetof(StructuredDataStructPropertyWire, offset) == 0x0Cu);
    static_assert(offsetof(StructuredDataStructPropertyWire, validation) == 0x10u);

    // The pinned layout marks an inline pointer with 0xFFFFFFFF (FOLLOW) and
    // carries every count as a signed 32-bit value.
    static constexpr std::uint32_t STRUCTURED_DATA_FOLLOW = 0xFFFFFFFFu;
    static constexpr std::uint32_t STRUCTURED_DATA_MAX_COUNT = 20000u;

    // Boundary-exact reader for one StructuredDataDefSet (Xenon type 0x28) body.
    //
    // This reader deliberately stops at the body boundary. It reports what it
    // consumed, but it does not build a StructuredDataDefSet, does not resolve a
    // shared-pool string reference, and does not interpret StructuredDataType or
    // StructuredDataValidationType. Those semantics are explicitly unresolved by
    // the pinned wire note, so a typed loader/pool arm is out of scope here.
    class StructuredDataDefSetBoundaryReader final
    {
    public:
        struct Result
        {
            // First offset after the body.
            std::size_t end{};
            std::uint32_t defCount{};
            // Inline (FOLLOW) set name without its NUL; empty when the name is
            // absent or an external reference.
            std::string setName{};
            bool setNameInline{};
            std::uint64_t inlineStringCount{};
            std::uint64_t externalStringCount{};
            std::uint64_t enumCount{};
            std::uint64_t structCount{};
            std::uint64_t indexedArrayCount{};
            std::uint64_t enumedArrayCount{};
            std::uint64_t enumEntryCount{};
            std::uint64_t structPropertyCount{};
        };

        // Walks exactly one StructuredDataDefSet body starting at bodyOffset and
        // returns the offset just past it. The walk is bounded by size: any read,
        // count, or inline string that would cross it throws
        // InvalidAssetLengthException(ASSET_TYPE_STRUCTURED_DATA_DEF, ...).
        //
        // Wire order (pinned by the 8/8 exact closures):
        //   set header + inline name; then every def's 52-byte header; then each
        //   def in order: enum block, every enum's entries followed by its FOLLOW
        //   strings, struct block, every struct's properties followed by its
        //   FOLLOW strings, indexed-array block, enumed-array block. No alignment
        //   or padding is applied between records.
        //
        // Array extents are driven by their signed wire counts, matching the
        // authenticated decode rule. Only a FOLLOW string field consumes an inline
        // NUL-terminated string; every other value (0 or a shared-pool reference
        // such as 0x30026032) consumes no source bytes.
        static Result Read(const std::uint8_t* data, std::size_t size, std::size_t bodyOffset);

        // Sequential counterpart for the zone loader. Count and FOLLOW guards
        // keep consumption exact; underlying stream bounds detect truncation.
        static Result Consume(ZoneInputStream& stream);
    };
} // namespace IW5Xenon
