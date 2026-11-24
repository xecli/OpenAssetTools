#include "ProcessorLzx.h"

#include "Loading/Exception/InvalidCompressionException.h"
#include "Loading/Exception/UnexpectedEndOfFileException.h"
#include "XMemDecompress.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <new>
#include <stdexcept>

namespace
{
    class ProcessorLzx final : public StreamProcessor
    {
    public:
        explicit ProcessorLzx(const unsigned windowBits)
            : m_context(windowBits, false)
        {
            if (!m_context.IsValid())
                throw std::bad_alloc();
        }

        size_t Load(void* buffer, const size_t length) override
        {
            auto* output = static_cast<uint8_t*>(buffer);
            size_t loaded = 0;
            while (loaded < length)
            {
                if (m_frame_offset == m_frame_size && !NextFrame())
                    break;

                const auto count = std::min(length - loaded, m_frame_size - m_frame_offset);
                std::memcpy(output + loaded, m_output.data() + m_frame_offset, count);
                loaded += count;
                m_frame_offset += count;
            }
            return loaded;
        }

        int64_t Pos() override
        {
            return m_base_stream->Pos();
        }

    private:
        void ReadExact(void* buffer, const size_t length)
        {
            size_t loaded = 0;
            while (loaded < length)
            {
                const auto count = m_base_stream->Load(static_cast<uint8_t*>(buffer) + loaded, length - loaded);
                if (!count)
                    throw UnexpectedEndOfFileException();
                loaded += count;
            }
        }

        bool NextFrame()
        {
            if (m_finished)
                return false;

            std::array<uint8_t, xmem::MAX_FRAME_HEADER_SIZE> headerBytes{};
            ReadExact(headerBytes.data(), xmem::MIN_FRAME_HEADER_SIZE);
            const auto headerSize = xmem::FrameHeaderSize(headerBytes.data());
            ReadExact(headerBytes.data() + xmem::MIN_FRAME_HEADER_SIZE, headerSize - xmem::MIN_FRAME_HEADER_SIZE);

            const auto header = xmem::ParseFrameHeader(headerBytes.data());
            if (header.m_type == xmem::FrameHeaderType::END)
            {
                // Signed fastfiles can contain nonzero authentication-block padding after the end marker.
                m_finished = true;
                return false;
            }

            if (header.m_type != xmem::FrameHeaderType::FRAME)
                throw InvalidCompressionException();

            ReadExact(m_input.data(), header.m_compressed_size);
            if (!m_context.DecompressFrame(m_input.data(), header.m_compressed_size, m_output.data(), header.m_output_size))
                throw InvalidCompressionException();

            m_frame_offset = 0;
            m_frame_size = header.m_output_size;
            return true;
        }

        XMemDecompressContext m_context;
        std::array<uint8_t, xmem::MAX_COMPRESSED_FRAME_SIZE> m_input{};
        std::array<uint8_t, xmem::FRAME_SIZE> m_output{};
        size_t m_frame_offset = 0;
        size_t m_frame_size = 0;
        bool m_finished = false;
    };
} // namespace

namespace processor
{
    std::unique_ptr<StreamProcessor> CreateProcessorLzx(const unsigned windowBits)
    {
        if (windowBits < 15 || windowBits > 21)
            throw std::invalid_argument("LZX window bits must be between 15 and 21");
        return std::make_unique<ProcessorLzx>(windowBits);
    }
} // namespace processor
