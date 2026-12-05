#include "LoaderLoadedSoundIW5Xenon.h"

#include "Game/IW5Xenon/Sound/LoadedSoundFileIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <cstring>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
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

    // The bits of the XMA data (packet headers included) where its frames start, in stream order: each 2048-byte packet
    // starts with a 32-bit header giving where its first frame starts, each frame with its 15-bit length in bits; a
    // length too short for a frame (0) or 0x7FFF ends the frames of a packet.
    std::vector<std::uint32_t> XmaFrameBits(const std::uint8_t* data, const std::size_t size)
    {
        std::vector<std::uint32_t> frames;
        const auto packetBits = static_cast<std::uint64_t>(XMA_PACKET_SIZE) * 8u;
        const auto frameBits = packetBits - XMA_PACKET_HEADER_BITS;
        const auto packets = size / XMA_PACKET_SIZE;
        if (!packets)
            return frames;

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

        // Each packet header gives where the first frame that starts in it begins (bits 25..11; 0x7FFF: none). The walk
        // restarts there in every packet, so it covers both layouts: stock sounds, whose frames run on from packet to
        // packet, and xma2encode's 2 KB blocks, where every packet ends with padding. Walking on from the first packet
        // alone stopped at that padding, so a looped 2 KB-block sound replayed its first packet (~0.2 s; seen on a console on 2026-12-04).
        for (std::size_t p = 0u; p < packets; p++)
        {
            const auto offset = (Be32(data + p * XMA_PACKET_SIZE) >> 11u) & 0x7FFFu;
            if (offset >= frameBits)
                continue;
            const auto end = (p + 1u) * frameBits;
            auto position = p * frameBits + offset;
            while (position < end && position + XMA_FRAME_LENGTH_BITS <= packets * frameBits)
            {
                const auto length = frameLength(position);
                if (length == XMA_FRAME_END || length < XMA_FRAME_LENGTH_BITS || position + length > packets * frameBits)
                    break;
                frames.push_back(static_cast<std::uint32_t>(absolute(position)));
                position += length;
            }
        }
        return frames;
    }

    // The packet's loop end (the frame where the loop region ends) and loop subframe end (the subframes of that frame
    // played, less one) for a sound of playLength samples. Every frame decodes to 512 samples (4 subframes of 128), and the
    // decoder's output runs 384 samples (3 subframes, the stock loop subframe skip) behind the source. Stock records end
    // their loop region so: at the subframe holding source sample playLength - 1 plus 384 (1165 of the 1375 common_mp
    // loaded sounds exactly, the rest one subframe off, by their length in ms). Without a length, or past the last frame,
    // the region ends with all of the last frame.
    std::pair<std::uint32_t, std::uint8_t> XmaLoopEnd(const std::uint8_t* data, const std::size_t size, const std::uint32_t playLength)
    {
        const auto frames = XmaFrameBits(data, size);
        if (frames.empty())
            return {XMA_PACKET_HEADER_BITS, 3u};
        const auto last = static_cast<std::uint64_t>(playLength) + 384u - 1u;
        const auto frame = last / 512u;
        if (!playLength || frame >= frames.size())
            return {frames.back(), 3u};
        return {frames[frame], static_cast<std::uint8_t>(last % 512u / 128u)};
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
            // A file without the record and without data is an empty record, as a few stock loaded sounds are (no data, no
            // packet, an all-zero format); any other file without the record is checked.
            const auto empty = !record && !dataSize;
            if (!record && !empty && !ValidateXma(assetName, format, seek, seekSize, data, dataSize))
                return AssetCreationResult::Failure();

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
            if (!record && !empty && Le32(format + 28u) == XMA_PACKET_SIZE)
            {
                // The game seeks (a sound started at an offset: sub_823542C8 -> sub_82500E70) with the stock table: it reads
                // the packet count at word 1 and the sample each packet starts at from word 2. xma2encode's 2 KB-block table
                // holds the samples decoded at the end of each block (= the start of the next packet), with no count, so it
                // is rewritten to the stock form: 1, the packet count, 0, then the encoder's words but the last.
                const auto packets = static_cast<std::uint32_t>(dataSize / XMA_PACKET_SIZE);
                sound->wordCount98 = packets + 2u;
                sound->words9C = m_memory.Alloc<std::uint32_t>(sound->wordCount98);
                sound->words9C[0] = 1u;
                sound->words9C[1] = packets;
                sound->words9C[2] = 0u;
                for (auto p = 1u; p < packets; p++)
                    sound->words9C[2u + p] = Be32(seek + (p - 1u) * 4u);
            }
            else if (sound->wordCount98)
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
            else if (!empty && !DeriveRecord(assetName, *sound, format))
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

        // Checks a file without the record chunk (an encoder file, or a dumped stock sound whose record was left out)
        // against the layouts the console is known to play. XMA2 format chunk (XMA2WAVEFORMATEX): channels +2, sample
        // rate +4, streams +18, samples encoded +24, bytes per block +28, loop length +44, block count +50. Each
        // 2048-byte packet starts with a 32-bit header whose bits 25..11 give where its first frame starts.
        //
        // Two layouts are taken, and only what no stock loaded sound has is refused:
        // - 2 KB blocks, as xma2encode writes with /BlockSize 2: every packet is a block of its own, so no packet starts
        //   mid-frame, and the seek table has the encoder's one ascending entry per block, ending at the samples encoded.
        // - the stock layout: one block that the data fills (bytes per block the data rounded up to a packet), in which
        //   frames run on from packet to packet, and the stock seek table (1, the packet count, then the sample each
        //   packet starts at, from 0). Every stock loaded sound has this layout.
        // xma2encode's larger blocks (its default is 64 KB) give neither: a block the data does not fill or several
        // blocks, and the encoder's seek table. The console froze on a looped weapon sound encoded like that.
        static bool ValidateXma(const std::string& assetName,
                                const std::uint8_t* format,
                                const std::uint8_t* seek,
                                const std::size_t seekSize,
                                const std::uint8_t* data,
                                const std::size_t dataSize)
        {
            const auto channels = Le16(format + 2u);
            const auto sampleRate = Le32(format + 4u);
            const auto streams = Le16(format + 18u);
            const auto samplesEncoded = Le32(format + 24u);
            const auto bytesPerBlock = Le32(format + 28u);
            const auto loopLength = Le32(format + 44u);
            const auto blockCount = Le16(format + 50u);
            const auto packets = (dataSize + XMA_PACKET_SIZE - 1u) / XMA_PACKET_SIZE;
            // Loaded sound names keep the source file's .wav; the encoder writes sound/<name without it>.xma.
            const auto base = assetName.ends_with(".wav") ? assetName.substr(0u, assetName.size() - 4u) : assetName;
            const auto fix = std::format("re-encode it: xma2encode {}.wav /TargetFile {}.xma /Quality 60 /BlockSize 2", base, base);
            auto ok = true;
            const auto error = [&](const std::string_view code, const std::string& text)
            {
                con::error(R"([sound.{}] Loaded sound "{}": {})", code, assetName, text);
                ok = false;
            };

            const auto oneBlock = blockCount == 1u && packets && bytesPerBlock == packets * XMA_PACKET_SIZE;
            if (bytesPerBlock != XMA_PACKET_SIZE && !oneBlock)
                error("blockSize",
                      std::format("{} block{} of {} bytes for {} bytes of data; blocks larger than 2 KB are taken only as one block the data fills, as in "
                                  "stock sounds (64 KB blocks froze the console on a looped sound); {}",
                                  blockCount,
                                  blockCount == 1u ? "" : "s",
                                  bytesPerBlock,
                                  dataSize,
                                  fix));
            if (!dataSize || dataSize % XMA_PACKET_SIZE)
                error("dataSize", std::format("{} bytes of data, not a whole number of 2048-byte packets", dataSize));
            else if (bytesPerBlock && (static_cast<std::uint64_t>(blockCount) * bytesPerBlock < dataSize || static_cast<std::uint64_t>(blockCount - 1u) * bytesPerBlock >= dataSize))
                error("dataSize", std::format("{} bytes of data do not fill the {} blocks of {} bytes the format names", dataSize, blockCount, bytesPerBlock));
            else if (bytesPerBlock % XMA_PACKET_SIZE == 0u)
            {
                // Frames run on from packet to packet inside a block, never into the next block.
                for (std::size_t packet = bytesPerBlock; packet + 4u <= dataSize; packet += bytesPerBlock)
                {
                    if ((Be32(data + packet) >> 11u) & 0x7FFFu)
                    {
                        error("packetChain", std::format("frames run on from one block into the next (packet {}); {}", packet / XMA_PACKET_SIZE, fix));
                        break;
                    }
                }
            }

            const auto entries = seekSize / 4u;
            const auto word = [seek](const std::size_t i)
            {
                return Be32(seek + i * 4u);
            };
            const auto ascendingFrom = [&](const std::size_t first)
            {
                for (auto i = first + 1u; i < entries; i++)
                {
                    if (word(i) <= word(i - 1u))
                        return false;
                }
                return true;
            };
            const auto encoderSeek =
                bytesPerBlock == XMA_PACKET_SIZE && seek && entries && entries == blockCount && ascendingFrom(0u) && word(entries - 1u) == samplesEncoded;
            const auto stockSeek = oneBlock && seek && entries == packets + 2u && word(0u) == 1u && word(1u) == packets && word(2u) == 0u && ascendingFrom(2u);
            if (!encoderSeek && !stockSeek)
                error("seek",
                      std::format("the seek table has {} entr{} for {} block{} of {} packets; give one ascending entry per 2 KB block ending at the samples "
                                  "encoded, or for one block the stock table (1, the packet count, then the sample each packet starts at, from 0); {}",
                                  entries,
                                  entries == 1u ? "y" : "ies",
                                  blockCount,
                                  blockCount == 1u ? "" : "s",
                                  packets,
                                  fix));

            if (streams > 1u || channels > 2u)
                con::warn(R"([sound.streams] Loaded sound "{}": {} streams, {} channels; no stock loaded sound has more than 1 stream of 2 channels (not tested on the console))",
                          assetName,
                          streams,
                          channels);
            if (sampleRate < 7988u || sampleRate > 48617u)
                con::warn(R"([sound.sampleRate] Loaded sound "{}": {} Hz is outside the stock range (7988 to 48617 Hz))", assetName, sampleRate);
            if (dataSize > 1054u * 1024u)
                con::warn(R"([sound.size] Loaded sound "{}": {} KB, larger than any stock loaded sound (1054 KB); long sounds are streamed in the stock game)",
                          assetName,
                          dataSize / 1024u);
            if (loopLength)
                con::warn(R"([sound.loopPoints] Loaded sound "{}": the file has loop points; they are not used (a looped sound plays from the first frame to the last))", assetName);
            return ok;
        }

        // Without the record chunk the packet's loop region runs from the first frame to the subframe where the play length
        // ends (XmaLoopEnd, the stock rule), and the source format follows the XMA2 format: the streams carry two channels
        // each, the last one the rest, and the length is the play length. The game uses the loop region only for aliases
        // with the looping flag (sub_823542C8 clears it for the others). Stock lengths in ms do not always give their loop
        // end to the subframe, so dumps keep the record chunk.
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
            const auto [loopEnd, subframeEnd] = XmaLoopEnd(sound.payload, sound.payloadSize, playLength);
            PutBe32(packet + 8u, sound.payload ? loopEnd : 0u);
            packet[12] = sound.payload ? subframeEnd : 3u;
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
