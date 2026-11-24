#include "Writing/Processor/OutputProcessorLzx.h"

#include "Loading/Processor/ProcessorLzx.h"
#include "XMemDecompress.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace
{
    class VectorWritingStream final : public IWritingStream
    {
    public:
        void Write(const void* buffer, const size_t length) override
        {
            const auto* bytes = static_cast<const uint8_t*>(buffer);
            m_bytes.insert(m_bytes.end(), bytes, bytes + length);
        }

        void Flush() override
        {
            ++m_flush_count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(m_bytes.size());
        }

        std::vector<uint8_t> m_bytes;
        unsigned m_flush_count = 0u;
    };

    class VectorLoadingStream final : public ILoadingStream
    {
    public:
        explicit VectorLoadingStream(std::vector<uint8_t> bytes)
            : m_bytes(std::move(bytes))
        {
        }

        size_t Load(void* buffer, const size_t length) override
        {
            const auto count = std::min({length, m_bytes.size() - m_pos, size_t{4093}});
            if (count)
                std::memcpy(buffer, m_bytes.data() + m_pos, count);
            m_pos += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(m_pos);
        }

    private:
        std::vector<uint8_t> m_bytes;
        size_t m_pos = 0;
    };

    enum class Content : std::uint8_t
    {
        RANDOM,
        TEXT,
        ZEROS,
        LONG_DISTANCE,
        E8
    };

    std::vector<uint8_t> MakeContent(const Content content, const size_t length)
    {
        std::vector<uint8_t> result(length);
        uint32_t state = 0x2545F491u;
        const auto next = [&state]
        {
            state ^= state << 13u;
            state ^= state >> 17u;
            state ^= state << 5u;
            return state;
        };

        switch (content)
        {
        case Content::RANDOM:
            for (auto& value : result)
                value = static_cast<uint8_t>(next());
            break;

        case Content::TEXT:
        {
            static constexpr char WORDS[] = "the quick brown fox jumps over the lazy dog mp_dome weapon_ak47 material ";
            for (size_t i = 0; i < length; ++i)
                result[i] = static_cast<uint8_t>(WORDS[(i + (i / 977u) * 7u) % (sizeof(WORDS) - 1u)]);
            break;
        }

        case Content::ZEROS:
            break;

        case Content::LONG_DISTANCE:
        {
            // Repeats a random 64 KiB unit at distances near and beyond a 512 KiB window
            std::vector<uint8_t> unit(0x10000);
            for (auto& value : unit)
                value = static_cast<uint8_t>(next());
            for (size_t i = 0; i < length; ++i)
                result[i] = static_cast<uint8_t>(unit[i % unit.size()] ^ ((i / 0x7FFF0u) & 1u));
            break;
        }

        case Content::E8:
            for (size_t i = 0; i < length; ++i)
                result[i] = (i % 5u) == 0u ? 0xE8 : static_cast<uint8_t>(next() & 0x0Fu);
            break;
        }

        return result;
    }

    std::vector<uint8_t> Encode(const std::vector<uint8_t>& data, const unsigned windowBits, const size_t writeSize)
    {
        VectorWritingStream sink;
        OutputProcessorLzx lzx(windowBits);
        lzx.SetBaseStream(&sink);
        size_t offset = 0u;
        while (offset < data.size())
        {
            const auto count = std::min(writeSize, data.size() - offset);
            lzx.Write(data.data() + offset, count);
            offset += count;
        }
        lzx.Flush();
        REQUIRE(sink.m_flush_count == 1u);
        return sink.m_bytes;
    }

    // Checks the frame layout the encoder promises: full 32 KiB frames, one short final frame, the end marker.
    void RequireFrameLayout(const std::vector<uint8_t>& encoded, const size_t dataSize)
    {
        size_t offset = 0u;
        size_t output = 0u;
        while (true)
        {
            REQUIRE(encoded.size() - offset >= xmem::MAX_FRAME_HEADER_SIZE);
            const auto header = xmem::ParseFrameHeader(&encoded[offset]);
            if (header.m_type == xmem::FrameHeaderType::END)
            {
                REQUIRE(offset + xmem::MAX_FRAME_HEADER_SIZE == encoded.size());
                break;
            }

            REQUIRE(header.m_type == xmem::FrameHeaderType::FRAME);
            if (header.m_output_size != xmem::FRAME_SIZE)
                REQUIRE(output + header.m_output_size == dataSize);
            offset += header.m_header_size + header.m_compressed_size;
            output += header.m_output_size;
        }
        REQUIRE(output == dataSize);
    }

    void RequireRoundTrip(const std::vector<uint8_t>& data, const unsigned windowBits, const size_t writeSize)
    {
        CAPTURE(data.size(), windowBits, writeSize);
        const auto encoded = Encode(data, windowBits, writeSize);
        RequireFrameLayout(encoded, data.size());

        // Stream processor used by the zone loader
        {
            VectorLoadingStream source(encoded);
            auto processor = processor::CreateProcessorLzx(windowBits);
            processor->SetBaseStream(&source);
            std::vector<uint8_t> decoded(data.size());
            REQUIRE(processor->Load(decoded.data(), decoded.size()) == decoded.size());
            uint8_t tail = 0;
            REQUIRE(processor->Load(&tail, 1) == 0);
            REQUIRE(static_cast<size_t>(source.Pos()) == encoded.size());
            REQUIRE(decoded == data);
        }

        // In-memory decoder
        {
            const XMemDecompressContext context(windowBits, false);
            std::vector<uint8_t> decoded(data.size());
            REQUIRE(context.Process(encoded.data(), encoded.size(), decoded.data(), decoded.size()) == data.size());
            REQUIRE(decoded == data);
        }
    }

    TEST_CASE("LZX encoder round trips edge sizes", "[writing][lzx]")
    {
        const auto size = GENERATE(as<size_t>{}, 0u, 1u, 2u, 3u, 255u, 256u, 257u, 0x7FFFu, 0x8000u, 0x8001u, 0xFFFFu, 0x10000u, 0x10001u, 3u * 0x8000u + 5u);
        const auto content = GENERATE(Content::RANDOM, Content::TEXT, Content::ZEROS, Content::E8);
        RequireRoundTrip(MakeContent(content, size), 19, 0x8000);
    }

    TEST_CASE("LZX encoder round trips any write split", "[writing][lzx]")
    {
        const auto writeSize = GENERATE(as<size_t>{}, 1u, 7u, 4093u, 0x7FFFu, 0x8001u);
        RequireRoundTrip(MakeContent(Content::TEXT, 0x18003u), 19, writeSize);
    }

    TEST_CASE("LZX encoder round trips data longer than its window", "[writing][lzx]")
    {
        const auto windowBits = GENERATE(15u, 17u, 19u, 21u);
        RequireRoundTrip(MakeContent(Content::LONG_DISTANCE, 0x140123u), windowBits, 0x10000);
        RequireRoundTrip(MakeContent(Content::RANDOM, 0x48011u), windowBits, 0x10000);
    }

    TEST_CASE("LZX encoder compresses repetitive data", "[writing][lzx]")
    {
        const auto data = MakeContent(Content::ZEROS, 0x100000u);
        const auto encoded = Encode(data, 19, 0x8000);
        REQUIRE(encoded.size() < data.size() / 64u);
    }

    // Block type of the frame that starts at the given offset (the first frame has the one-bit E8 header first).
    unsigned FirstBlockType(const std::vector<uint8_t>& encoded, const size_t offset, const bool firstFrame)
    {
        const auto header = xmem::ParseFrameHeader(&encoded[offset]);
        const auto word = static_cast<unsigned>(encoded[offset + header.m_header_size] | encoded[offset + header.m_header_size + 1u] << 8u);
        return (word >> (firstFrame ? 12u : 13u)) & 7u;
    }

    TEST_CASE("LZX encoder stores a frame that does not compress below its size", "[writing][lzx]")
    {
        // A short frame of a few varied words: its compressed block (trees included) is not smaller than the data.
        std::vector<uint8_t> data(52u);
        data[3] = 0x10;
        data[9] = 0x10;
        data[39] = 0x01;
        data[40] = 0xFF;
        data[41] = 0xFF;
        data[42] = 0xFF;
        data[43] = 0xFF;
        const auto encoded = Encode(data, 19, 0x8000);
        const auto header = xmem::ParseFrameHeader(encoded.data());
        REQUIRE(header.m_output_size == data.size());
        REQUIRE(header.m_compressed_size == 4u + 12u + data.size());
        REQUIRE(FirstBlockType(encoded, 0u, true) == 3u);
        RequireRoundTrip(data, 19, 0x8000);
    }

    TEST_CASE("LZX encoder compresses a frame that compresses below its size", "[writing][lzx]")
    {
        const auto data = MakeContent(Content::TEXT, 4096u);
        const auto encoded = Encode(data, 19, 0x8000);
        REQUIRE(xmem::ParseFrameHeader(encoded.data()).m_compressed_size < data.size());
        REQUIRE(FirstBlockType(encoded, 0u, true) != 3u);
    }

    TEST_CASE("LZX encoder continues after a stored frame with the repeated offsets the block carries", "[writing][lzx]")
    {
        auto data = MakeContent(Content::RANDOM, 0x8000u);
        const auto text = MakeContent(Content::TEXT, 0x8000u + 77u);
        data.insert(data.end(), text.begin(), text.end());
        RequireRoundTrip(data, 19, 0x8000);
    }

    TEST_CASE("LZX encoder rejects unsupported window sizes", "[writing][lzx]")
    {
        REQUIRE_THROWS_AS(OutputProcessorLzx(14), std::invalid_argument);
        REQUIRE_THROWS_AS(OutputProcessorLzx(22), std::invalid_argument);
    }
} // namespace
