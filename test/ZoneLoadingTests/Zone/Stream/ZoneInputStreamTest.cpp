#include "Zone/Stream/ZoneInputStream.h"

#include "Loading/Exception/BlockOverflowException.h"
#include "Loading/ILoadingStream.h"
#include "Utils/MemoryManager.h"
#include "Zone/XBlock.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

namespace
{
    class CountingStream final : public ILoadingStream
    {
    public:
        explicit CountingStream(std::vector<uint8_t> bytes)
            : m_bytes(std::move(bytes))
        {
        }

        size_t Load(void* buffer, const size_t length) override
        {
            const auto count = std::min(length, m_bytes.size() - m_pos);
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

    struct StreamContext
    {
        explicit StreamContext(const size_t blockSize)
            : source(std::vector<uint8_t>(0x1000, 0x5A))
        {
            block = std::make_unique<XBlock>("normal", 0u, XBlockType::BLOCK_TYPE_NORMAL);
            block->Alloc(blockSize);
            blocks.push_back(block.get());
            stream = ZoneInputStream::Create(32u, 4u, blocks, 0, source, memory, std::nullopt);
            stream->PushBlock(0);
        }

        MemoryManager memory;
        CountingStream source;
        std::unique_ptr<XBlock> block;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    TEST_CASE("ZoneInputStream appends to a fill inside its block", "[zone][stream]")
    {
        StreamContext context(32u);
        static_cast<void>(context.stream->LoadWithFill(8u));
        const auto fill = context.stream->AppendToFill(24u);

        REQUIRE(fill.BlockBuffer(0u) == context.block->m_buffer.get());
        REQUIRE(context.source.Pos() == 32);
    }

    TEST_CASE("ZoneInputStream refuses a fill append past its block", "[zone][stream]")
    {
        // A dynamic array appends count * element size; the counts come from the zone.
        const auto count = GENERATE(as<size_t>{}, 2u, 0x10000000u, std::numeric_limits<uint32_t>::max(), std::numeric_limits<size_t>::max() / 16u);
        constexpr size_t ELEMENT_SIZE = 16u;
        // With a 32-bit size_t the product can exceed the address space; clamp it instead of letting it wrap to a small request.
        const size_t byteCount = count > std::numeric_limits<size_t>::max() / ELEMENT_SIZE ? std::numeric_limits<size_t>::max() : count * ELEMENT_SIZE;

        StreamContext context(32u);
        static_cast<void>(context.stream->LoadWithFill(8u));
        REQUIRE(context.source.Pos() == 8);

        REQUIRE_THROWS_AS(context.stream->AppendToFill(byteCount), BlockOverflowException);
        REQUIRE(context.source.Pos() == 8);
    }

    TEST_CASE("ZoneInputStream refuses a fill append at the end of its block", "[zone][stream]")
    {
        StreamContext context(8u);
        static_cast<void>(context.stream->LoadWithFill(8u));

        REQUIRE_THROWS_AS(context.stream->AppendToFill(1u), BlockOverflowException);
        REQUIRE(context.source.Pos() == 8);
        REQUIRE(context.stream->AppendToFill(0u).BlockBuffer(0u) == context.block->m_buffer.get());
    }
} // namespace
