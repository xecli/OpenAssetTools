#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace IW5Xenon
{
    // A value held as the fastfile stores it: big-endian, with no alignment of its own. A record made of these has the
    // stored layout on every host, so it is copied to and from the fastfile as it is and read through its fields.
    template<typename T> struct Stored
    {
        std::uint8_t bytes[sizeof(T)];

        [[nodiscard]] T Get() const
        {
            std::uint64_t bits = 0u;
            for (const auto byte : bytes)
                bits = bits << 8u | byte;
            if constexpr (sizeof(T) == 4u)
            {
                // A float is copied by its bits, so a value that is not a number is kept exactly.
                const auto word = static_cast<std::uint32_t>(bits);
                T value;
                std::memcpy(&value, &word, sizeof(value));
                return value;
            }
            else
            {
                return static_cast<T>(bits);
            }
        }

        void Set(const T value)
        {
            std::uint64_t bits;
            if constexpr (sizeof(T) == 4u)
            {
                std::uint32_t word;
                std::memcpy(&word, &value, sizeof(word));
                bits = word;
            }
            else
            {
                bits = static_cast<std::uint64_t>(value);
            }
            for (size_t i = 0; i < sizeof(T); ++i)
                bytes[i] = static_cast<std::uint8_t>(bits >> (8u * (sizeof(T) - 1u - i)));
        }

        operator T() const
        {
            return Get();
        }
    };

    using StoredU16 = Stored<std::uint16_t>;
    using StoredI16 = Stored<std::int16_t>;
    using StoredU32 = Stored<std::uint32_t>;
    using StoredI32 = Stored<std::int32_t>;
    using StoredFloat = Stored<float>;

    // A stored 32-bit pointer word: zero, a block offset, or the marker for data that follows in the stream.
    using StoredPointer = Stored<std::uint32_t>;

    static_assert(sizeof(StoredU16) == 2u && alignof(StoredU16) == 1u);
    static_assert(sizeof(StoredU32) == 4u && alignof(StoredU32) == 1u);
    static_assert(sizeof(StoredFloat) == 4u && alignof(StoredFloat) == 1u);

    // The bytes of a stored record.
    template<typename T> [[nodiscard]] std::uint8_t* StoredBytes(T& record)
    {
        return reinterpret_cast<std::uint8_t*>(&record);
    }

    template<typename T> [[nodiscard]] const std::uint8_t* StoredBytes(const T& record)
    {
        return reinterpret_cast<const std::uint8_t*>(&record);
    }

    // The record of a stored record type at an index of a byte buffer that holds an array of them.
    template<typename T> [[nodiscard]] T& StoredRecordAt(std::uint8_t* bytes, const size_t index)
    {
        static_assert(alignof(T) == 1u);
        return *reinterpret_cast<T*>(bytes + index * sizeof(T));
    }

    template<typename T> [[nodiscard]] const T& StoredRecordAt(const std::uint8_t* bytes, const size_t index)
    {
        static_assert(alignof(T) == 1u);
        return *reinterpret_cast<const T*>(bytes + index * sizeof(T));
    }
} // namespace IW5Xenon
