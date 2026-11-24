#include "XMemDecompress.h"

#include "Utils/Logging/Log.h"

#include <format>
#include <lzx.h>
#include <utility>

namespace
{
    size_t ReadBigEndian16(const std::uint8_t* bytes)
    {
        return (static_cast<size_t>(bytes[0]) << 8u) | static_cast<size_t>(bytes[1]);
    }
} // namespace

namespace xmem
{
    size_t FrameHeaderSize(const std::uint8_t* firstBytes)
    {
        if (firstBytes[0] == 0xFF)
            return MAX_FRAME_HEADER_SIZE;

        // End marker
        if (firstBytes[0] == 0 && firstBytes[1] == 0)
            return MAX_FRAME_HEADER_SIZE;

        return MIN_FRAME_HEADER_SIZE;
    }

    FrameHeader ParseFrameHeader(const std::uint8_t* header)
    {
        const auto headerSize = FrameHeaderSize(header);
        FrameHeader result{FrameHeaderType::INVALID, headerSize, 0u, 0u};

        if (header[0] == 0xFF)
        {
            result.m_output_size = ReadBigEndian16(header + 1);
            result.m_compressed_size = ReadBigEndian16(header + 3);
            if (result.m_output_size > 0u && result.m_output_size <= FRAME_SIZE && result.m_compressed_size > 0u)
                result.m_type = FrameHeaderType::FRAME;
            return result;
        }

        if (headerSize == MAX_FRAME_HEADER_SIZE)
        {
            if (header[2] == 0 && header[3] == 0 && header[4] == 0)
                result.m_type = FrameHeaderType::END;
            return result;
        }

        result.m_output_size = FRAME_SIZE;
        result.m_compressed_size = ReadBigEndian16(header);
        result.m_type = FrameHeaderType::FRAME;
        return result;
    }
} // namespace xmem

XMemDecompressContext::XMemDecompressContext()
    : XMemDecompressContext(17u, true)
{
}

XMemDecompressContext::XMemDecompressContext(const unsigned windowBits, const bool padUncompressedBlocks)
    : m_lzx_state(padUncompressedBlocks ? lzx_init(static_cast<int>(windowBits)) : lzx_init_xmem(static_cast<int>(windowBits)))
{
}

XMemDecompressContext::~XMemDecompressContext()
{
    if (m_lzx_state)
        lzx_teardown(static_cast<lzx_state*>(m_lzx_state));
}

XMemDecompressContext::XMemDecompressContext(XMemDecompressContext&& other) noexcept
    : m_lzx_state(std::exchange(other.m_lzx_state, nullptr))
{
}

XMemDecompressContext& XMemDecompressContext::operator=(XMemDecompressContext&& other) noexcept
{
    if (this != &other)
    {
        if (m_lzx_state)
            lzx_teardown(static_cast<lzx_state*>(m_lzx_state));
        m_lzx_state = std::exchange(other.m_lzx_state, nullptr);
    }

    return *this;
}

bool XMemDecompressContext::IsValid() const
{
    return m_lzx_state != nullptr;
}

void XMemDecompressContext::Reset() const
{
    if (m_lzx_state)
        lzx_reset(static_cast<lzx_state*>(m_lzx_state));
}

bool XMemDecompressContext::DecompressFrame(const std::uint8_t* input, const size_t inputLength, std::uint8_t* output, const size_t outputLength) const
{
    if (!m_lzx_state || inputLength == 0u || inputLength > xmem::MAX_COMPRESSED_FRAME_SIZE || outputLength == 0u || outputLength > xmem::FRAME_SIZE)
        return false;

    return lzx_decompress(static_cast<lzx_state*>(m_lzx_state), input, output, static_cast<int>(inputLength), static_cast<int>(outputLength)) == DECR_OK;
}

std::optional<size_t>
    XMemDecompressContext::Process(const std::uint8_t* input, const size_t inputLength, std::uint8_t* output, const size_t outputBufferSize) const
{
    size_t inputOffset = 0uz;
    size_t outputOffset = 0uz;

    while (inputOffset < inputLength)
    {
        const auto remainingInput = inputLength - inputOffset;
        if (remainingInput < xmem::MIN_FRAME_HEADER_SIZE || remainingInput < xmem::FrameHeaderSize(&input[inputOffset]))
        {
            con::error("XMemDecompress: Not enough data for header: {}", remainingInput);
            return std::nullopt;
        }

        const auto header = xmem::ParseFrameHeader(&input[inputOffset]);
        if (header.m_type == xmem::FrameHeaderType::END)
            break;

        if (header.m_type != xmem::FrameHeaderType::FRAME)
        {
            con::error("XMemDecompress: invalid frame header");
            return std::nullopt;
        }

        inputOffset += header.m_header_size;
        if (header.m_compressed_size > inputLength - inputOffset)
        {
            con::error("XMemDecompress: block size bigger than remaining data: {} > {}", header.m_compressed_size, inputLength - inputOffset);
            return std::nullopt;
        }

        if (header.m_output_size > outputBufferSize - outputOffset)
        {
            con::error("XMemDecompress: output size bigger than remaining space: {} > {}", header.m_output_size, outputBufferSize - outputOffset);
            return std::nullopt;
        }

        if (!DecompressFrame(&input[inputOffset], header.m_compressed_size, &output[outputOffset], header.m_output_size))
        {
            con::error("XMemDecompress: lzx decompression failed");
            return std::nullopt;
        }

        inputOffset += header.m_compressed_size;
        outputOffset += header.m_output_size;
    }

    return outputOffset;
}
