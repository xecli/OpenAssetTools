#include "Loading/Exception/InvalidCompressionException.h"
#include "Loading/Processor/ProcessorLzx.h"
#include "OatTestPaths.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <lzx.h>
#include <memory>
#include <string>
#include <vector>

namespace
{
    constexpr size_t FRAME_SIZE = 0x8000;

    class FixtureMemoryStream final : public ILoadingStream
    {
    public:
        explicit FixtureMemoryStream(std::vector<uint8_t> bytes, const size_t maxRead)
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

    std::vector<uint8_t> XorShiftBytes(const size_t length, uint32_t state)
    {
        std::vector<uint8_t> result(length);
        for (auto& value : result)
        {
            state ^= state << 13u;
            state ^= state >> 17u;
            state ^= state << 5u;
            value = static_cast<uint8_t>(state);
        }
        return result;
    }

    std::vector<uint8_t> StructuredBytes(const size_t length)
    {
        std::array<uint8_t, 257> motif{};
        for (size_t index = 0; index < motif.size(); ++index)
            motif[index] = static_cast<uint8_t>(index * 29u + (index >> 3u) * 7u);

        std::vector<uint8_t> result(length);
        for (size_t index = 0; index < length; ++index)
        {
            switch ((index / 4096u) % 4u)
            {
            case 0:
                result[index] = motif[index % motif.size()];
                break;
            case 1:
                result[index] = 0;
                break;
            case 2:
                result[index] = 0xff;
                break;
            default:
                result[index] = motif[(index / 3u) % motif.size()];
                break;
            }
        }
        return result;
    }

    std::vector<uint8_t> E8Bytes(const size_t length)
    {
        std::vector<uint8_t> result;
        result.reserve(length + 7);
        uint32_t record = 0;
        while (result.size() < length)
        {
            const auto target = 0x12345678u + record * 0x10101u;
            result.push_back(0xe8);
            result.push_back(static_cast<uint8_t>(target));
            result.push_back(static_cast<uint8_t>(target >> 8u));
            result.push_back(static_cast<uint8_t>(target >> 16u));
            result.push_back(static_cast<uint8_t>(target >> 24u));
            result.push_back(0x90);
            result.push_back(static_cast<uint8_t>(record));
            ++record;
        }
        result.resize(length);
        return result;
    }

    std::vector<uint8_t> LongDistanceBytes(const size_t length)
    {
        const auto dictionary = XorShiftBytes(0x30000, 0x13579bdfu);
        std::vector<uint8_t> result;
        result.reserve(length);
        while (result.size() < length)
            result.insert(result.end(), dictionary.begin(), dictionary.begin() + std::min(dictionary.size(), length - result.size()));
        return result;
    }

    void AppendBits(std::vector<bool>& bits, const uint32_t value, const unsigned count)
    {
        for (auto shift = count; shift > 0; --shift)
            bits.push_back(((value >> (shift - 1u)) & 1u) != 0);
    }

    void AppendBitWords(std::vector<uint8_t>& output, std::vector<bool> bits)
    {
        bits.resize((bits.size() + 15u) & ~size_t{15}, false);
        for (size_t position = 0; position < bits.size(); position += 16)
        {
            uint16_t word = 0;
            for (size_t bit = 0; bit < 16; ++bit)
                word |= static_cast<uint16_t>(bits[position + bit]) << (15u - bit);
            output.push_back(static_cast<uint8_t>(word));
            output.push_back(static_cast<uint8_t>(word >> 8u));
        }
    }

    void AppendStoredBlock(std::vector<uint8_t>& output, const std::vector<uint8_t>& data, const bool streamHeader)
    {
        std::vector<bool> bits;
        if (streamHeader)
            AppendBits(bits, 0, 1); // Intel transform disabled.
        AppendBits(bits, 3, 3);
        AppendBits(bits, static_cast<uint32_t>(data.size() >> 8u), 16);
        AppendBits(bits, static_cast<uint32_t>(data.size()), 8);
        AppendBitWords(output, std::move(bits));
        for (unsigned repeatOffset = 0; repeatOffset < 3; ++repeatOffset)
            output.insert(output.end(), {1, 0, 0, 0});
        output.insert(output.end(), data.begin(), data.end());
    }

    void AppendBigEndian16(std::vector<uint8_t>& output, const size_t value)
    {
        output.push_back(static_cast<uint8_t>(value >> 8u));
        output.push_back(static_cast<uint8_t>(value));
    }

    std::vector<uint8_t> EncodeOddStoredBlocksWithoutPadding(const std::vector<uint8_t>& first, const std::vector<uint8_t>& second)
    {
        std::vector<uint8_t> payload;
        AppendStoredBlock(payload, first, true);
        // XMem starts the next stored-block header immediately. CAB's LZX
        // framing inserts a pad byte after an odd stored block instead.
        AppendStoredBlock(payload, second, false);

        std::vector<uint8_t> encoded{0xff};
        AppendBigEndian16(encoded, first.size() + second.size());
        AppendBigEndian16(encoded, payload.size());
        encoded.insert(encoded.end(), payload.begin(), payload.end());
        encoded.insert(encoded.end(), 5, 0);
        return encoded;
    }

    struct RoundTripCase
    {
        const char* m_name;
        std::vector<uint8_t> (*m_generate)();
    };

    std::vector<uint8_t> GenerateRandom()
    {
        return XorShiftBytes(0x120025, 0xc0dec0deu);
    }

    std::vector<uint8_t> GenerateRepeated()
    {
        return StructuredBytes(0x140043);
    }

    std::vector<uint8_t> GenerateLongDistance()
    {
        return LongDistanceBytes(0x160081);
    }

    std::vector<uint8_t> GenerateE8()
    {
        return E8Bytes(0x13001d);
    }

    TEST_CASE("LZX byte-exact round trips Microsoft XMem fixtures", "[loading][lzx][xmem-roundtrip]")
    {
        constexpr std::array<size_t, 9> outputReadSizes{1, 2, 3, 7, 31, 113, 1024, 4093, 32767};
        constexpr std::array<RoundTripCase, 4> cases{
            {
             {"deterministic-random", GenerateRandom},
             {"repeated-pattern", GenerateRepeated},
             {"long-distance-repeat", GenerateLongDistance},
             {"dense-e8", GenerateE8},
             }
        };

        for (const auto& testCase : cases)
        {
            DYNAMIC_SECTION(testCase.m_name)
            {
                const auto expected = testCase.m_generate();
                auto encoded = ReadFixture(testCase.m_name);
                const auto encodedSize = encoded.size();
                FixtureMemoryStream source(std::move(encoded), 11);
                auto processor = processor::CreateProcessorLzx(19);
                processor->SetBaseStream(&source);

                std::vector<uint8_t> actual(expected.size());
                size_t position = 0;
                size_t readIndex = 0;
                while (position < actual.size())
                {
                    const auto count = std::min(outputReadSizes[readIndex++ % outputReadSizes.size()], actual.size() - position);
                    CAPTURE(position, count, source.Pos());
                    REQUIRE(processor->Load(actual.data() + position, count) == count);
                    position += count;
                }

                REQUIRE(actual == expected);
                uint8_t tail = 0;
                REQUIRE(processor->Load(&tail, 1) == 0);
                REQUIRE(static_cast<size_t>(source.Pos()) == encodedSize);
            }
        }
    }

    TEST_CASE("XMem LZX does not pad between odd stored blocks", "[loading][lzx][xmem-roundtrip]")
    {
        const std::vector<uint8_t> first{0x10, 0xe8, 0x20, 0x30, 0x40};
        const std::vector<uint8_t> second{0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb};
        auto encoded = EncodeOddStoredBlocksWithoutPadding(first, second);
        FixtureMemoryStream source(std::move(encoded), 3);
        auto processor = processor::CreateProcessorLzx(19);
        processor->SetBaseStream(&source);

        std::vector<uint8_t> expected(first);
        expected.insert(expected.end(), second.begin(), second.end());
        std::vector<uint8_t> actual(expected.size());
        REQUIRE(processor->Load(actual.data(), actual.size()) == actual.size());
        REQUIRE(actual == expected);
        uint8_t tail = 0;
        REQUIRE(processor->Load(&tail, 1) == 0);
    }

    TEST_CASE("default LZX retains CAB padding between odd stored blocks", "[loading][lzx][cab-padding]")
    {
        const std::vector<uint8_t> first{0x10, 0x20, 0x30, 0x40, 0x50};
        const std::vector<uint8_t> second{0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc};
        std::vector<uint8_t> encoded;
        AppendStoredBlock(encoded, first, true);
        encoded.push_back(0); // CAB aligns after an odd uncompressed block.
        AppendStoredBlock(encoded, second, false);
        const auto encodedSize = encoded.size();

        std::vector<uint8_t> expected(first);
        expected.insert(expected.end(), second.begin(), second.end());
        std::vector<uint8_t> actual(expected.size());
        const std::unique_ptr<lzx_state, decltype(&lzx_teardown)> state(lzx_init(19), lzx_teardown);
        REQUIRE(state != nullptr);
        REQUIRE(lzx_decompress(state.get(), encoded.data(), actual.data(), static_cast<int>(encodedSize), static_cast<int>(actual.size())) == DECR_OK);
        REQUIRE(actual == expected);
    }

    TEST_CASE("LZX rejects invalid direct-call lengths", "[loading][lzx][bounds]")
    {
        std::array<uint8_t, 3> input{};
        std::array<uint8_t, 1> output{};
        const std::unique_ptr<lzx_state, decltype(&lzx_teardown)> state(lzx_init(19), lzx_teardown);
        REQUIRE(state != nullptr);
        REQUIRE(lzx_decompress(state.get(), input.data(), output.data(), -1, 1) == DECR_ILLEGALDATA);
        REQUIRE(lzx_decompress(state.get(), input.data(), output.data(), 1, -1) == DECR_ILLEGALDATA);
        REQUIRE(lzx_decompress(nullptr, input.data(), output.data(), 1, 1) == DECR_ILLEGALDATA);
        REQUIRE(lzx_decompress(state.get(), nullptr, output.data(), 1, 1) == DECR_ILLEGALDATA);
        REQUIRE(lzx_decompress(state.get(), input.data(), nullptr, 1, 1) == DECR_ILLEGALDATA);
    }

    TEST_CASE("XMem LZX rejects an empty main Huffman tree", "[loading][lzx][invalid-huffman]")
    {
        // Original synthetic payload: stream header 0, a one-byte verbatim
        // block, and code-length streams that leave all Huffman trees empty.
        std::vector<uint8_t> payload{0x00, 0x10, 0x10, 0x00};
        payload.insert(payload.end(), 40, 0);
        std::vector<uint8_t> encoded{0xff, 0x00, 0x01, 0x00, 0x2c};
        encoded.insert(encoded.end(), payload.begin(), payload.end());
        encoded.insert(encoded.end(), 5, 0);

        FixtureMemoryStream source(std::move(encoded), 5);
        auto processor = processor::CreateProcessorLzx(19);
        processor->SetBaseStream(&source);
        uint8_t output = 0;
        REQUIRE_THROWS_AS(processor->Load(&output, 1), InvalidCompressionException);
    }
} // namespace
