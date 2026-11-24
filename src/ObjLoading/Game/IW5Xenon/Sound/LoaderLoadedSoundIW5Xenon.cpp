#include "LoaderLoadedSoundIW5Xenon.h"

#include "Game/IW5Xenon/Sound/LoadedSoundFileIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <cstring>
#include <format>
#include <iterator>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::size_t XMA_PACKET_SIZE = 2048u;
    constexpr unsigned XMA_PACKET_HEADER_BITS = 32u;
    constexpr unsigned XMA_FRAME_LENGTH_BITS = 15u;
    constexpr unsigned XMA_FRAME_END = 0x7FFFu;
    constexpr unsigned MAX_STREAMS = 6u;

    std::uint32_t Le32(const std::uint8_t* p)
    {
        return p[0] | (static_cast<std::uint32_t>(p[1]) << 8u) | (static_cast<std::uint32_t>(p[2]) << 16u) | (static_cast<std::uint32_t>(p[3]) << 24u);
    }

    std::uint16_t Le16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>(p[0] | (p[1] << 8u));
    }

    std::uint32_t Be32(const std::uint8_t* p)
    {
        return (static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3];
    }

    void PutBe32(std::uint8_t* out, const std::uint32_t value)
    {
        out[0] = static_cast<std::uint8_t>(value >> 24u);
        out[1] = static_cast<std::uint8_t>(value >> 16u);
        out[2] = static_cast<std::uint8_t>(value >> 8u);
        out[3] = static_cast<std::uint8_t>(value);
    }

    // The bit of the XMA data (packet headers included) where its last frame starts: each 2048-byte packet starts with
    // a 32-bit header giving where its first frame starts, each frame with its 15-bit length in bits; a length too short
    // for a frame (0) or 0x7FFF ends the stream.
    std::uint32_t XmaLastFrameBit(const std::uint8_t* data, const std::size_t size)
    {
        const auto packetBits = static_cast<std::uint64_t>(XMA_PACKET_SIZE) * 8u;
        const auto frameBits = packetBits - XMA_PACKET_HEADER_BITS;
        const auto packets = size / XMA_PACKET_SIZE;
        if (!packets)
            return XMA_PACKET_HEADER_BITS;

        // Positions count the bits of frames only; the absolute bit adds the headers of the packets up to it.
        const auto absolute = [packetBits, frameBits](const std::uint64_t position)
        {
            return position / frameBits * packetBits + XMA_PACKET_HEADER_BITS + position % frameBits;
        };
        const auto frameLength = [&](const std::uint64_t position)
        {
            std::uint32_t value = 0u;
            for (auto i = 0u; i < XMA_FRAME_LENGTH_BITS; i++)
            {
                const auto bit = absolute(position + i);
                value = (value << 1u) | ((data[bit / 8u] >> (7u - bit % 8u)) & 1u);
            }
            return value;
        };

        std::uint64_t position = (Be32(data) >> 11u) & 0x7FFFu;
        auto last = position;
        while (position + XMA_FRAME_LENGTH_BITS <= packets * frameBits)
        {
            const auto length = frameLength(position);
            if (length == XMA_FRAME_END || length < XMA_FRAME_LENGTH_BITS || position + length > packets * frameBits)
                break;
            last = position;
            position += length;
        }
        return static_cast<std::uint32_t>(absolute(last));
    }

    class LoaderLoadedSound final : public AssetCreator<AssetLoadedSound>
    {
    public:
        LoaderLoadedSound(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(GetLoadedSoundFileName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(*file.m_stream)), std::istreambuf_iterator<char>());
            if (bytes.size() < 12u || std::memcmp(bytes.data(), "RIFF", 4u) != 0 || std::memcmp(bytes.data() + 8u, "WAVE", 4u) != 0)
                return Fail(assetName, "the file is not a RIFF WAVE file");

            const std::uint8_t* format = nullptr;
            std::size_t formatSize = 0u;
            const std::uint8_t* seek = nullptr;
            const std::uint8_t* record = nullptr;
            const std::uint8_t* data = nullptr;
            std::size_t seekSize = 0u, dataSize = 0u;
            for (std::size_t offset = 12u; offset + 8u <= bytes.size();)
            {
                const auto* chunk = bytes.data() + offset;
                const auto size = static_cast<std::size_t>(Le32(chunk + 4u));
                if (offset + 8u + size > bytes.size())
                    return Fail(assetName, "a chunk runs past the end of the file");
                if (std::memcmp(chunk, "fmt ", 4u) == 0 && size >= 16u)
                {
                    format = chunk + 8u;
                    formatSize = size;
                }
                else if (std::memcmp(chunk, "seek", 4u) == 0)
                {
                    seek = chunk + 8u;
                    seekSize = size;
                }
                else if (std::memcmp(chunk, LOADED_SOUND_RECORD_CHUNK, 4u) == 0 && size == LOADED_SOUND_RECORD_CHUNK_SIZE)
                    record = chunk + 8u;
                else if (std::memcmp(chunk, "data", 4u) == 0)
                {
                    data = chunk + 8u;
                    dataSize = size;
                }
                offset += 8u + size + (size & 1u);
            }
            if (!format)
                return Fail(assetName, "the file has no format chunk");
            if (Le16(format) != 0x0166u || formatSize < 52u)
                return Fail(
                    assetName,
                    std::format("the game plays loaded sounds only as XMA (the format chunk has tag 0x{:04X}); give an XMA2 RIFF WAVE file", Le16(format)));
            if (!data)
                return Fail(assetName, "the file has no data");

            auto* sound = m_memory.Alloc<LoadedSound>();
            std::memset(sound, 0, sizeof(*sound));
            sound->name = m_memory.Dup(assetName.c_str());
            sound->payloadSize = static_cast<std::uint32_t>(dataSize);
            if (dataSize)
            {
                sound->payload = m_memory.Alloc<std::uint8_t>(dataSize);
                std::memcpy(sound->payload, data, dataSize);
            }
            sound->wordCount98 = static_cast<std::uint32_t>(seekSize / 4u);
            if (sound->wordCount98)
            {
                sound->words9C = m_memory.Alloc<std::uint32_t>(sound->wordCount98);
                for (auto i = 0u; i < sound->wordCount98; i++)
                    sound->words9C[i] = Be32(seek + i * 4u);
            }

            if (record)
            {
                std::memcpy(sound->opaque0C, record, LOADED_SOUND_PACKET_SIZE);
                std::memcpy(sound->opaque5C, record + LOADED_SOUND_PACKET_SIZE, LOADED_SOUND_FORMAT_SIZE);
                if (record[LOADED_SOUND_PACKET_SIZE + LOADED_SOUND_FORMAT_SIZE])
                {
                    sound->marker = m_memory.Alloc<std::uint8_t>(1u);
                    *sound->marker = record[LOADED_SOUND_PACKET_SIZE + LOADED_SOUND_FORMAT_SIZE + 1u];
                }
            }
            else if (!DeriveRecord(assetName, *sound, format))
                return AssetCreationResult::Failure();

            // The game creates the voice of a loaded sound as XMA whatever the record says, so a record with data in another
            // format is invalid. Empty records (no data) keep whatever format bytes they have.
            if (sound->payloadSize && sound->opaque5C[0] != LOADED_SOUND_SAMPLE_TYPE_XMA)
                return Fail(
                    assetName,
                    std::format("the game plays loaded sounds only as XMA (the record stores sample type {}, not {}); give an XMA2 record",
                                sound->opaque5C[0],
                                LOADED_SOUND_SAMPLE_TYPE_XMA));

            return AssetCreationResult::Success(context.AddAsset<AssetLoadedSound>(assetName, sound));
        }

    private:
        static AssetCreationResult Fail(const std::string& assetName, const std::string& message)
        {
            con::error("Loaded sound \"{}\": {}", assetName, message);
            return AssetCreationResult::Failure();
        }

        // Without the record chunk the packet's loop region runs from the first frame to the start of the last one, all
        // of whose subframes play, and the source format follows the XMA2 format: the streams carry two channels each,
        // the last one the rest, and the length is the play length. Stock records are not all derived like this (their
        // loop region ends at the encoder's last frame and subframe), so dumps keep the record chunk.
        static bool DeriveRecord(const std::string& assetName, LoadedSound& sound, const std::uint8_t* format)
        {
            const auto channels = Le16(format + 2u);
            const auto sampleRate = Le32(format + 4u);
            const auto streams = Le16(format + 18u);
            const auto playLength = Le32(format + 36u);
            if (!streams || streams > MAX_STREAMS || channels <= (streams - 1u) * 2u || channels > streams * 2u || !sampleRate)
            {
                con::error("Loaded sound \"{}\": the XMA2 format has {} streams of {} channels at {} Hz", assetName, streams, channels, sampleRate);
                return false;
            }

            auto* packet = sound.opaque0C;
            PutBe32(packet, 0xFFFFFFFFu);
            PutBe32(packet + 4u, XMA_PACKET_HEADER_BITS);
            PutBe32(packet + 8u, sound.payload ? XmaLastFrameBit(sound.payload, sound.payloadSize) : 0u);
            packet[12] = 3u;
            packet[13] = 3u;

            auto* source = sound.opaque5C;
            source[0] = LOADED_SOUND_SAMPLE_TYPE_XMA;
            source[4] = static_cast<std::uint8_t>(streams);
            auto left = static_cast<unsigned>(channels);
            for (auto i = 0u; i < streams; i++)
            {
                auto* stream = source + 8u + i * 8u;
                PutBe32(stream, sampleRate);
                stream[4] = static_cast<std::uint8_t>(i + 1u == streams ? left : 2u);
                left -= stream[4];
            }
            PutBe32(source + 0x38u, static_cast<std::uint32_t>(static_cast<std::uint64_t>(playLength) * 1000u / sampleRate));
            return true;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace sound
{
    std::unique_ptr<AssetCreator<AssetLoadedSound>> CreateLoadedSoundLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<LoaderLoadedSound>(memory, searchPath);
    }
} // namespace sound
