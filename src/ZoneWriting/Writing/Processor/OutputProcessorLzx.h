#pragma once
#include "Writing/OutputStreamProcessor.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

class LzxFrameEncoder;

// Xbox 360 XMemCompress-style LZX output: 32 KiB frames, each one LZX block
// (verbatim, or stored when it would not shrink), with the XMem frame headers
// and the five-byte terminator.
class OutputProcessorLzx final : public OutputStreamProcessor
{
    static constexpr size_t FRAME_SIZE = 0x8000;

    std::unique_ptr<LzxFrameEncoder> m_encoder;
    std::vector<uint8_t> m_pending;

    void WriteFrame(const uint8_t* data, size_t length);

public:
    explicit OutputProcessorLzx(unsigned windowBits);
    ~OutputProcessorLzx() override;

    OutputProcessorLzx(const OutputProcessorLzx& other) = delete;
    OutputProcessorLzx(OutputProcessorLzx&& other) noexcept;
    OutputProcessorLzx& operator=(const OutputProcessorLzx& other) = delete;
    OutputProcessorLzx& operator=(OutputProcessorLzx&& other) noexcept;

    void Write(const void* buffer, size_t length) override;
    void Flush() override;
    int64_t Pos() override;
};
