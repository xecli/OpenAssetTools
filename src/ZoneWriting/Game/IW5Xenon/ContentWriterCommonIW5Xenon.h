#pragma once

#include "Game/IW5/IW5.h"
#include "Utils/Endianness.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace IW5Xenon::WriterCommon
{
    inline void WriteBE32(void* dest, const size_t offset, const uint32_t value)
    {
        const auto be = endianness::ToBigEndian(value);
        std::memcpy(static_cast<char*>(dest) + offset, &be, 4);
    }

    inline void WriteBE32S(void* dest, const size_t offset, const int32_t value)
    {
        WriteBE32(dest, offset, static_cast<uint32_t>(value));
    }

    inline void WriteBE16(void* dest, const size_t offset, const uint16_t value)
    {
        const auto be = endianness::ToBigEndian(value);
        std::memcpy(static_cast<char*>(dest) + offset, &be, 2);
    }

    inline void WriteBEFloat(void* dest, const size_t offset, const float value)
    {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        WriteBE32(dest, offset, bits);
    }

    // Writes the bits of a stored float without passing it by value, so a value that is not a number is kept exactly.
    inline void WriteBEFloatBits(void* dest, const size_t offset, const float& value)
    {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        WriteBE32(dest, offset, bits);
    }

    inline void ZeroPtrs(void* dest, std::initializer_list<size_t> offsets)
    {
        for (auto off : offsets)
            WriteBE32(dest, off, 0u);
    }
} // namespace IW5Xenon::WriterCommon
