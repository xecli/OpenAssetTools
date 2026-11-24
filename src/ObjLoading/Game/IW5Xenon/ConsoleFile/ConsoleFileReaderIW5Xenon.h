#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace IW5Xenon
{
    class ConsoleFileError final : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Reads the console asset files the IW5 Xbox 360 dumpers write (see ConsoleFileWriterIW5Xenon.h): little-endian
    // integers and strings around records and buffers kept big-endian. A short file throws ConsoleFileError.
    class ConsoleFileReader
    {
    public:
        explicit ConsoleFileReader(std::istream& stream)
            : m_stream(stream)
        {
        }

        void Bytes(void* data, const std::size_t size)
        {
            if (size == 0u)
                return;
            m_stream.read(static_cast<char*>(data), static_cast<std::streamsize>(size));
            if (m_stream.gcount() != static_cast<std::streamsize>(size))
                throw ConsoleFileError("the file ends early");
        }

        std::vector<std::uint8_t> Bytes(const std::size_t size)
        {
            std::vector<std::uint8_t> bytes(size);
            Bytes(bytes.data(), size);
            return bytes;
        }

        std::uint8_t U8()
        {
            std::uint8_t value;
            Bytes(&value, 1u);
            return value;
        }

        std::uint16_t U16()
        {
            std::uint8_t bytes[2];
            Bytes(bytes, sizeof(bytes));
            return static_cast<std::uint16_t>(bytes[0] | bytes[1] << 8u);
        }

        std::uint32_t U32()
        {
            std::uint8_t bytes[4];
            Bytes(bytes, sizeof(bytes));
            return static_cast<std::uint32_t>(bytes[0]) | static_cast<std::uint32_t>(bytes[1]) << 8u | static_cast<std::uint32_t>(bytes[2]) << 16u
                   | static_cast<std::uint32_t>(bytes[3]) << 24u;
        }

        std::uint16_t Be16()
        {
            std::uint8_t bytes[2];
            Bytes(bytes, sizeof(bytes));
            return static_cast<std::uint16_t>(bytes[0] << 8u | bytes[1]);
        }

        std::uint32_t Be32()
        {
            std::uint8_t bytes[4];
            Bytes(bytes, sizeof(bytes));
            return static_cast<std::uint32_t>(bytes[0]) << 24u | static_cast<std::uint32_t>(bytes[1]) << 16u | static_cast<std::uint32_t>(bytes[2]) << 8u
                   | static_cast<std::uint32_t>(bytes[3]);
        }

        float BeFloat()
        {
            return std::bit_cast<float>(Be32());
        }

        std::optional<std::string> String()
        {
            const auto length = U16();
            if (length == 0xFFFFu)
                return std::nullopt;
            std::string value(length, '\0');
            Bytes(value.data(), length);
            return value;
        }

        void Magic(const char (&magic)[4], const std::uint32_t version)
        {
            char read[4];
            Bytes(read, sizeof(read));
            if (std::memcmp(read, magic, sizeof(read)) != 0)
                throw ConsoleFileError("the file does not start with its magic");
            if (const auto readVersion = U32(); readVersion != version)
                throw ConsoleFileError("unsupported version " + std::to_string(readVersion));
        }

        // The end of the data: nothing may follow.
        void End()
        {
            if (m_stream.peek() != std::char_traits<char>::eof())
                throw ConsoleFileError("data follows the end of the file");
        }

    private:
        std::istream& m_stream;
    };
} // namespace IW5Xenon
