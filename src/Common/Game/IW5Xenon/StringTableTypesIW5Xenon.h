#pragma once

#include "Game/IW5/IW5_Assets.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // Retail TU24 serializes StringTable independently of the host pointer
    // width: name, columnCount, rowCount and values are four-byte fields.
    struct StringTableWire
    {
        std::uint32_t name;
        std::int32_t columnCount;
        std::int32_t rowCount;
        std::uint32_t values;
    };

    struct StringTableCellWire
    {
        std::uint32_t string;
        std::int32_t hash;
    };

    static_assert(sizeof(StringTableWire) == 16u);
    static_assert(offsetof(StringTableWire, name) == 0u);
    static_assert(offsetof(StringTableWire, columnCount) == 4u);
    static_assert(offsetof(StringTableWire, rowCount) == 8u);
    static_assert(offsetof(StringTableWire, values) == 12u);
    static_assert(sizeof(StringTableCellWire) == 8u);
} // namespace IW5Xenon
