#include "../Fixtures/GuardedBuffer.h"
#include "Loading/Exception/InvalidCompressionException.h"
#include "Loading/Processor/ProcessorLzx.h"
#include "OatTestPaths.h"
#include "XMemDecompress.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace
{
    class VectorStream final : public ILoadingStream
    {
    public:
        explicit VectorStream(std::vector<uint8_t> bytes, const size_t maxRead = std::numeric_limits<size_t>::max())
            : m_bytes(std::move(bytes)),
              m_max_read(maxRead)
        {
        }

        size_t Load(void* buffer, const size_t length) override
        {
            const auto count = std::min({length, m_bytes.size() - m_pos, m_max_read});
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
        size_t m_max_read;
    };

    // Writes LZX bitstream fields: most significant bit first, in little-endian 16-bit words.
    class BitWriter
    {
    public:
        explicit BitWriter(std::vector<uint8_t>& output)
            : m_output(output)
        {
        }

        void Write(const uint32_t value, const unsigned bitCount)
        {
            for (auto bit = bitCount; bit > 0; --bit)
            {
                m_word = static_cast<uint16_t>((m_word << 1u) | ((value >> (bit - 1u)) & 1u));
                if (++m_bits == 16u)
                    FlushWord();
            }
        }

        // The decoder discards the rest of the current word, or a whole word when aligned, before stored-block data.
        void AlignForStoredBlock()
        {
            if (m_bits == 0u)
                Write(0u, 16u);
            else
                Write(0u, 16u - m_bits);
        }

    private:
        void FlushWord()
        {
            m_output.push_back(static_cast<uint8_t>(m_word));
            m_output.push_back(static_cast<uint8_t>(m_word >> 8u));
            m_word = 0u;
            m_bits = 0u;
        }

        std::vector<uint8_t>& m_output;
        uint16_t m_word = 0u;
        unsigned m_bits = 0u;
    };

    void AppendStoredBlock(std::vector<uint8_t>& payload, const std::vector<uint8_t>& data, const bool streamStart)
    {
        BitWriter bits(payload);
        if (streamStart)
            bits.Write(0u, 1u); // No E8 translation
        bits.Write(3u, 3u);     // Uncompressed block
        bits.Write(static_cast<uint32_t>(data.size()), 24u);
        bits.AlignForStoredBlock();
        for (auto i = 0u; i < 3u; ++i)
            payload.insert(payload.end(), {1, 0, 0, 0});
        payload.insert(payload.end(), data.begin(), data.end());
    }

    void AppendFrame(std::vector<uint8_t>& stream, const std::vector<uint8_t>& payload, const size_t outputSize)
    {
        if (outputSize != xmem::FRAME_SIZE)
            stream.insert(stream.end(), {0xFF, static_cast<uint8_t>(outputSize >> 8u), static_cast<uint8_t>(outputSize)});
        stream.push_back(static_cast<uint8_t>(payload.size() >> 8u));
        stream.push_back(static_cast<uint8_t>(payload.size()));
        stream.insert(stream.end(), payload.begin(), payload.end());
    }

    std::vector<uint8_t> Pattern(const size_t length, const uint32_t seed)
    {
        std::vector<uint8_t> result(length);
        auto state = seed;
        for (auto& value : result)
        {
            state = state * 1103515245u + 12345u;
            value = static_cast<uint8_t>(state >> 16u);
        }
        return result;
    }

    std::vector<uint8_t> ReadFixture(const std::string& name)
    {
        const auto path = oat::paths::GetTestDirectory() / "ZoneLoadingTests" / "Fixtures" / "XMemRoundTrip" / (name + ".xmem");
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        REQUIRE(stream.is_open());
        const auto size = stream.tellg();
        REQUIRE(size >= 0);
        std::vector<uint8_t> result(static_cast<size_t>(size));
        stream.seekg(0);
        REQUIRE(stream.read(reinterpret_cast<char*>(result.data()), size).good());
        return result;
    }

    std::vector<uint8_t> DecodeWithProcessor(std::vector<uint8_t> encoded, const unsigned windowBits, const size_t expectedSize)
    {
        VectorStream source(std::move(encoded), 13);
        auto processor = processor::CreateProcessorLzx(windowBits);
        processor->SetBaseStream(&source);
        std::vector<uint8_t> result(expectedSize);
        REQUIRE(processor->Load(result.data(), result.size()) == result.size());
        uint8_t tail = 0;
        REQUIRE(processor->Load(&tail, 1) == 0);
        return result;
    }

    struct WrapStream
    {
        std::vector<uint8_t> m_encoded;
        std::vector<uint8_t> m_expected;
    };

    // A 32 KiB window, short frames mid-stream, and full frames whose output starts before the window wraps
    // and ends after it: each such frame ends at a window position smaller than its length.
    WrapStream MakeWrapStream()
    {
        constexpr size_t WINDOW = 0x8000;
        WrapStream result;
        const auto addFrame = [&result](const std::vector<std::vector<uint8_t>>& blocks, const bool streamStart)
        {
            std::vector<uint8_t> payload;
            size_t outputSize = 0u;
            for (size_t i = 0u; i < blocks.size(); ++i)
            {
                AppendStoredBlock(payload, blocks[i], streamStart && i == 0u);
                result.m_expected.insert(result.m_expected.end(), blocks[i].begin(), blocks[i].end());
                outputSize += blocks[i].size();
            }
            AppendFrame(result.m_encoded, payload, outputSize);
        };

        addFrame({Pattern(100u, 1u)}, true);                              // short: window 0..100
        addFrame({Pattern(WINDOW - 100u, 2u), Pattern(100u, 3u)}, false); // full: 100..32768, 0..100
        addFrame({Pattern(50u, 4u)}, false);                              // short: 100..150
        addFrame({Pattern(WINDOW - 150u, 5u), Pattern(150u, 6u)}, false); // full: 150..32768, 0..150
        addFrame({Pattern(7u, 7u)}, false);                               // short, odd: 150..157
        addFrame({Pattern(WINDOW - 157u, 8u), Pattern(157u, 9u)}, false); // full: 157..32768, 0..157
        result.m_encoded.insert(result.m_encoded.end(), 5, 0);
        return result;
    }

    std::vector<uint8_t> WithoutEndMarker(std::vector<uint8_t> encoded)
    {
        REQUIRE(encoded.size() >= 5u);
        REQUIRE(std::all_of(encoded.end() - 5,
                            encoded.end(),
                            [](const uint8_t value)
                            {
                                return value == 0;
                            }));
        encoded.resize(encoded.size() - 5u);
        return encoded;
    }

    TEST_CASE("XMem frames that wrap the LZX window decode in order", "[loading][lzx][xmem]")
    {
        const auto stream = MakeWrapStream();

        SECTION("stream processor")
        {
            REQUIRE(DecodeWithProcessor(stream.m_encoded, 15, stream.m_expected.size()) == stream.m_expected);
        }

        SECTION("in-memory decoder")
        {
            const XMemDecompressContext context(15, false);
            std::vector<uint8_t> actual(stream.m_expected.size());
            REQUIRE(context.Process(stream.m_encoded.data(), stream.m_encoded.size(), actual.data(), actual.size()) == actual.size());
            REQUIRE(actual == stream.m_expected);
        }
    }

    TEST_CASE("XMem decoding reads no byte past an exact-size input", "[loading][lzx][xmem]")
    {
        for (const auto* name : {"repeated-pattern", "long-distance-repeat", "dense-e8", "deterministic-random"})
        {
            DYNAMIC_SECTION(name)
            {
                const auto encoded = ReadFixture(name);
                const XMemDecompressContext reference(19, false);
                std::vector<uint8_t> expected(0x200000);
                const auto expectedSize = reference.Process(encoded.data(), encoded.size(), expected.data(), expected.size());
                REQUIRE(expectedSize.has_value());
                expected.resize(*expectedSize);

                // Each frame alone, its compressed data ending at an inaccessible page
                const XMemDecompressContext frames(19, false);
                std::vector<uint8_t> actual;
                size_t offset = 0u;
                while (true)
                {
                    REQUIRE(encoded.size() - offset >= xmem::MAX_FRAME_HEADER_SIZE);
                    const auto header = xmem::ParseFrameHeader(&encoded[offset]);
                    if (header.m_type == xmem::FrameHeaderType::END)
                        break;
                    REQUIRE(header.m_type == xmem::FrameHeaderType::FRAME);
                    offset += header.m_header_size;

                    const std::vector<uint8_t> compressed(encoded.begin() + static_cast<std::ptrdiff_t>(offset),
                                                          encoded.begin() + static_cast<std::ptrdiff_t>(offset + header.m_compressed_size));
                    const test_fixture::GuardedBuffer guarded(compressed);
                    std::vector<uint8_t> output(header.m_output_size);
                    REQUIRE(frames.DecompressFrame(guarded.Data(), compressed.size(), output.data(), output.size()));
                    actual.insert(actual.end(), output.begin(), output.end());
                    offset += header.m_compressed_size;
                }
                REQUIRE(actual == expected);

                // The whole stream without its end marker, ending at an inaccessible page
                const auto unterminated = WithoutEndMarker(encoded);
                const test_fixture::GuardedBuffer guardedStream(unterminated);
                const XMemDecompressContext whole(19, false);
                std::vector<uint8_t> wholeOutput(expected.size());
                REQUIRE(whole.Process(guardedStream.Data(), unterminated.size(), wholeOutput.data(), wholeOutput.size()) == expected.size());
                REQUIRE(wholeOutput == expected);
            }
        }
    }

    TEST_CASE("XMem stream processor and in-memory decoder agree", "[loading][lzx][xmem]")
    {
        for (const auto* name : {"repeated-pattern", "long-distance-repeat", "dense-e8", "deterministic-random"})
        {
            DYNAMIC_SECTION(name)
            {
                const auto encoded = ReadFixture(name);
                const XMemDecompressContext context(19, false);
                std::vector<uint8_t> inMemory(0x200000);
                const auto size = context.Process(encoded.data(), encoded.size(), inMemory.data(), inMemory.size());
                REQUIRE(size.has_value());
                inMemory.resize(*size);

                REQUIRE(DecodeWithProcessor(encoded, 19, inMemory.size()) == inMemory);
            }
        }
    }

    TEST_CASE("XMem in-memory decoder checks its output space per frame", "[loading][lzx][xmem]")
    {
        const auto stream = MakeWrapStream();
        const XMemDecompressContext context(15, false);
        std::vector<uint8_t> output(stream.m_expected.size() - 1u);
        REQUIRE_FALSE(context.Process(stream.m_encoded.data(), stream.m_encoded.size(), output.data(), output.size()).has_value());
    }

    TEST_CASE("XMem frame headers", "[loading][lzx][xmem]")
    {
        SECTION("full frame")
        {
            constexpr std::array<uint8_t, 2> bytes{0x12, 0x34};
            REQUIRE(xmem::FrameHeaderSize(bytes.data()) == 2u);
            const auto header = xmem::ParseFrameHeader(bytes.data());
            REQUIRE(header.m_type == xmem::FrameHeaderType::FRAME);
            REQUIRE(header.m_compressed_size == 0x1234u);
            REQUIRE(header.m_output_size == xmem::FRAME_SIZE);
        }

        SECTION("short frame")
        {
            constexpr std::array<uint8_t, 5> bytes{0xFF, 0x01, 0x00, 0x00, 0x20};
            REQUIRE(xmem::FrameHeaderSize(bytes.data()) == 5u);
            const auto header = xmem::ParseFrameHeader(bytes.data());
            REQUIRE(header.m_type == xmem::FrameHeaderType::FRAME);
            REQUIRE(header.m_compressed_size == 0x20u);
            REQUIRE(header.m_output_size == 0x100u);
        }

        SECTION("end marker")
        {
            constexpr std::array<uint8_t, 5> bytes{0, 0, 0, 0, 0};
            REQUIRE(xmem::FrameHeaderSize(bytes.data()) == 5u);
            REQUIRE(xmem::ParseFrameHeader(bytes.data()).m_type == xmem::FrameHeaderType::END);
        }

        SECTION("invalid headers")
        {
            constexpr std::array<std::array<uint8_t, 5>, 4> invalid{
                {
                 {0, 0, 0, 1, 0},          // nonzero end marker
                    {0xFF, 0x80, 0x01, 0, 1}, // output larger than a frame
                    {0xFF, 0, 0, 0, 1},       // empty output
                    {0xFF, 0, 1, 0, 0},       // empty input
                }
            };
            for (const auto& bytes : invalid)
                REQUIRE(xmem::ParseFrameHeader(bytes.data()).m_type == xmem::FrameHeaderType::INVALID);
        }
    }

    TEST_CASE("XMem stream processor rejects a frame header it cannot parse", "[loading][lzx][xmem]")
    {
        VectorStream source({0xFF, 0x80, 0x01, 0x00, 0x01, 0x00});
        auto processor = processor::CreateProcessorLzx(19);
        processor->SetBaseStream(&source);
        uint8_t output = 0;
        REQUIRE_THROWS_AS(processor->Load(&output, 1), InvalidCompressionException);
    }
} // namespace
