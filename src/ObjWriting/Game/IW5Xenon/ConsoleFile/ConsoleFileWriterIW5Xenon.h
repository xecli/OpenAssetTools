#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>

namespace IW5Xenon
{
    // Writes the console asset files (xanim/<name>.xbox360.xanim, xmodel/<name>.xbox360.xmodel,
    // xmodelsurfs/<name>.xbox360.xmodelsurfs): little-endian integers and strings around records and buffers kept
    // big-endian as the fastfile stores them.
    class ConsoleFileWriter
    {
    public:
        explicit ConsoleFileWriter(std::ostream& stream)
            : m_stream(stream)
        {
        }

        void Bytes(const void* data, const std::size_t size)
        {
            if (size > 0u)
                m_stream.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        }

        void U8(const std::uint8_t value)
        {
            Bytes(&value, 1u);
        }

        void U16(const std::uint16_t value)
        {
            const std::uint8_t bytes[2]{static_cast<std::uint8_t>(value), static_cast<std::uint8_t>(value >> 8u)};
            Bytes(bytes, sizeof(bytes));
        }

        void U32(const std::uint32_t value)
        {
            const std::uint8_t bytes[4]{static_cast<std::uint8_t>(value),
                                        static_cast<std::uint8_t>(value >> 8u),
                                        static_cast<std::uint8_t>(value >> 16u),
                                        static_cast<std::uint8_t>(value >> 24u)};
            Bytes(bytes, sizeof(bytes));
        }

        void Be16(const std::uint16_t value)
        {
            const std::uint8_t bytes[2]{static_cast<std::uint8_t>(value >> 8u), static_cast<std::uint8_t>(value)};
            Bytes(bytes, sizeof(bytes));
        }

        void Be32(const std::uint32_t value)
        {
            const std::uint8_t bytes[4]{static_cast<std::uint8_t>(value >> 24u),
                                        static_cast<std::uint8_t>(value >> 16u),
                                        static_cast<std::uint8_t>(value >> 8u),
                                        static_cast<std::uint8_t>(value)};
            Bytes(bytes, sizeof(bytes));
        }

        void BeFloat(const float value)
        {
            Be32(std::bit_cast<std::uint32_t>(value));
        }

        // A 16-bit length and the bytes; no string is written as the length 0xFFFF.
        void String(const char* value)
        {
            if (!value)
            {
                U16(0xFFFFu);
                return;
            }
            const std::string text(value);
            U16(static_cast<std::uint16_t>(text.size()));
            Bytes(text.data(), text.size());
        }

        // A record with the given pointer words written as zero.
        template<std::size_t N> void Record(const std::uint8_t* record, const std::size_t size, const std::size_t (&pointers)[N])
        {
            std::string copy(reinterpret_cast<const char*>(record), size);
            for (const auto offset : pointers)
            {
                for (auto i = 0u; i < 4u; i++)
                    copy[offset + i] = 0;
            }
            Bytes(copy.data(), copy.size());
        }

    private:
        std::ostream& m_stream;
    };
} // namespace IW5Xenon
