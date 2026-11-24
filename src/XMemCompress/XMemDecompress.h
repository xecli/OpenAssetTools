#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

// The XMem LZX stream is a sequence of frames, each one call of the LZX decoder, which keeps its dictionary:
// - two bytes: the compressed size (big endian, nonzero, first byte not 0xFF), for 0x8000 bytes of output;
// - 0xFF, then the output size (at most 0x8000) and the compressed size, both big endian;
// - five zero bytes end the stream.
namespace xmem
{
    constexpr size_t FRAME_SIZE = 0x8000;
    constexpr size_t MIN_FRAME_HEADER_SIZE = 2;
    constexpr size_t MAX_FRAME_HEADER_SIZE = 5;
    constexpr size_t MAX_COMPRESSED_FRAME_SIZE = 0xFFFF;

    enum class FrameHeaderType : std::uint8_t
    {
        FRAME,
        END,
        INVALID
    };

    struct FrameHeader
    {
        FrameHeaderType m_type;
        size_t m_header_size;
        size_t m_compressed_size;
        size_t m_output_size;
    };

    // The full header size, from the first MIN_FRAME_HEADER_SIZE bytes of a header.
    size_t FrameHeaderSize(const std::uint8_t* firstBytes);

    // Parses a header of FrameHeaderSize(header) bytes.
    FrameHeader ParseFrameHeader(const std::uint8_t* header);
} // namespace xmem

class XMemDecompressContext
{
public:
    // T6 layout: 128 KiB window, cabinet padding of odd-sized uncompressed blocks.
    XMemDecompressContext();
    // padUncompressedBlocks: true for the cabinet layout, false for the Xbox 360 XMem layout.
    XMemDecompressContext(unsigned windowBits, bool padUncompressedBlocks);
    ~XMemDecompressContext();
    XMemDecompressContext(const XMemDecompressContext& other) = delete;
    XMemDecompressContext(XMemDecompressContext&& other) noexcept;
    XMemDecompressContext& operator=(const XMemDecompressContext& other) = delete;
    XMemDecompressContext& operator=(XMemDecompressContext&& other) noexcept;

    [[nodiscard]] bool IsValid() const;
    void Reset() const;

    // Decodes the compressed data of one frame. Reads exactly inputLength bytes.
    [[nodiscard]] bool DecompressFrame(const std::uint8_t* input, size_t inputLength, std::uint8_t* output, size_t outputLength) const;

    // Decodes a stream held in memory. The stream ends with its end marker or exactly at the end of the input;
    // bytes after the end marker are ignored.
    std::optional<size_t> Process(const std::uint8_t* input, size_t inputLength, std::uint8_t* output, size_t outputBufferSize) const;

private:
    void* m_lzx_state;
};
