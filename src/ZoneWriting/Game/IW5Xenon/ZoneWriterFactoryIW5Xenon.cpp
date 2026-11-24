#include "ZoneWriterFactoryIW5Xenon.h"

#include "ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/GameIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Utils/ClassUtils.h"
#include "Utils/Endianness.h"
#include "Writing/IWritingStream.h"
#include "Writing/Processor/OutputProcessorLzx.h"
#include "Writing/Steps/StepWriteZoneContentToMemory.h"
#include "Writing/Steps/StepWriteZoneHeader.h"
#include "Writing/WritingException.h"
#include "Writing/ZoneWriter.h"

#include <bit>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <vector>

using namespace IW5Xenon;

namespace
{
    void SetupBlocks(ZoneWriter& writer)
    {
#define XBLOCK_DEF(name, type) std::make_unique<XBlock>(STR(name), name, type)

        writer.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_TEMP, XBlockType::BLOCK_TYPE_TEMP));
        writer.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_PHYSICAL, XBlockType::BLOCK_TYPE_NORMAL));
        writer.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_RUNTIME, XBlockType::BLOCK_TYPE_RUNTIME));
        writer.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_VIRTUAL, XBlockType::BLOCK_TYPE_NORMAL));
        writer.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_LARGE, XBlockType::BLOCK_TYPE_NORMAL));
        writer.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_CALLBACK, XBlockType::BLOCK_TYPE_NORMAL));
        writer.AddXBlock(XBLOCK_DEF(XFILE_BLOCK_SCRIPT, XBlockType::BLOCK_TYPE_NORMAL));

#undef XBLOCK_DEF
    }

    ZoneHeader CreateHeaderForParams()
    {
        ZoneHeader header{};
        header.m_version = endianness::ToBigEndian(static_cast<uint32_t>(ZoneConstants::ZONE_VERSION));
        memcpy(header.m_magic, ZoneConstants::MAGIC_UNSIGNED, std::char_traits<char>::length(ZoneConstants::MAGIC_UNSIGNED));
        return header;
    }

    // TU24 reads the fastfile header in sub_821A72E8. Fields it checks or uses:
    //  - language flags: must overlap the console language or the game stops with
    //    "Language mismatch on download content"; each set bit is one language block of
    //    the streamed-image table and one SoundFile variant per sound alias;
    //  - streamed-image record count per language: at most 0x4300;
    //  - two trailing words: the first is not used (stock: the file size), the second is the
    //    load-progress total (sub_821A7728 divides bytes read by it, clamped; 0 disables).
    // The one-byte field after the version and the eight bytes after it are read and ignored.
    constexpr uint32_t MAX_STREAM_RECORDS = 0x4300u;
    constexpr size_t STREAM_RECORD = 12u, STREAM_PARTS = 4u;

    // IW5 language bit = 1 << (GameLanguage - 1): base zones are 0x1 (english), the
    // british_so_* DLC zones 0x20 (british), the nine-language DLC zones 0x4FF.
    uint32_t LanguageBit(const GameLanguage language)
    {
        const auto index = static_cast<int>(language) - 1;
        if (index < 0 || index >= 15)
            throw WritingException("IW5 Xenon zone language has no fastfile language bit");
        return 1u << index;
    }

    // Language flags come from the assets that were loaded with them (sounds carry one
    // SoundFile variant per language, streamed images one record block per language); a zone
    // with neither must declare its language (">language,english" in the zone definition).
    uint32_t ZoneLanguageFlags(const Zone& zone, const ContentWriter& content)
    {
        std::optional<uint32_t> flags;
        const auto take = [&flags](const uint32_t value)
        {
            if (flags && *flags != value)
                throw WritingException("IW5 Xenon assets in one zone carry different language flags");
            flags = value;
        };
        // A referenced sound is not written into the zone and carries no language.
        for (const auto* info : zone.m_pools)
            if (info->m_type == ASSET_TYPE_SOUND && !info->IsReference())
                take(static_cast<const Sound*>(info->m_ptr)->languageFlags);
        for (const auto* image : content.StreamedImages())
            take(image->streamLanguageFlags);

        if (zone.m_language != GameLanguage::LANGUAGE_NONE)
        {
            const auto declared = LanguageBit(zone.m_language);
            if (flags && (*flags & declared) == 0u)
                throw WritingException("IW5 Xenon zone language is not among the languages its assets were built for");
            if (!flags)
                flags = declared;
        }
        if (!flags || (*flags & 0x7FFFu) == 0u)
            throw WritingException("IW5 Xenon zone has no language: add \">language,<name>\" to the zone definition");
        return *flags;
    }

    class MemoryWritingStream final : public IWritingStream
    {
    public:
        std::vector<uint8_t> m_data;

        void Write(const void* buffer, const size_t length) override
        {
            const auto* bytes = static_cast<const uint8_t*>(buffer);
            m_data.insert(m_data.end(), bytes, bytes + length);
        }

        void Flush() override {}

        int64_t Pos() override
        {
            return static_cast<int64_t>(m_data.size());
        }
    };

    class StepWriteZoneSizesBigEndian final : public IWritingStep
    {
        StepWriteZoneContentToMemory* m_memory;

    public:
        explicit StepWriteZoneSizesBigEndian(StepWriteZoneContentToMemory* memory)
            : m_memory(memory)
        {
        }

        void PerformStep(ZoneWriter* zoneWriter, IWritingStream* stream) override
        {
            const auto totalSize = endianness::ToBigEndian(static_cast<uint32_t>(m_memory->GetData()->m_total_size));
            const auto externalSize = endianness::ToBigEndian(static_cast<uint32_t>(0));
            stream->Write(&totalSize, sizeof(totalSize));
            stream->Write(&externalSize, sizeof(externalSize));
        }
    };

    class StepWriteXBlockSizesBigEndian final : public IWritingStep
    {
    public:
        void PerformStep(ZoneWriter* zoneWriter, IWritingStream* stream) override
        {
            for (const auto& block : zoneWriter->m_blocks)
            {
                auto blockSize = endianness::ToBigEndian(static_cast<xblock_size_t>(block->m_buffer_size));
                stream->Write(&blockSize, sizeof(blockSize));
            }
        }
    };

    // Builds the compressed body (XFile sizes, block sizes, content through the XMem LZX
    // encoder) in memory, then writes the header, whose trailing words need the final file
    // size, followed by that body.
    class StepWriteFastFile final : public IWritingStep
    {
        const Zone& m_zone;
        const ContentWriter* m_content;
        StepWriteZoneContentToMemory* m_memory;

    public:
        StepWriteFastFile(const Zone& zone, const ContentWriter* content, StepWriteZoneContentToMemory* memory)
            : m_zone(zone),
              m_content(content),
              m_memory(memory)
        {
        }

        void PerformStep(ZoneWriter* zoneWriter, IWritingStream* stream) override
        {
            MemoryWritingStream body;
            {
                OutputProcessorLzx lzx(ZoneConstants::LZX_WINDOW_BITS);
                lzx.SetBaseStream(&body);
                StepWriteZoneSizesBigEndian(m_memory).PerformStep(zoneWriter, &lzx);
                StepWriteXBlockSizesBigEndian().PerformStep(zoneWriter, &lzx);
                for (const auto& buffer : m_memory->GetData()->m_buffers)
                    lzx.Write(buffer.m_data.get(), buffer.m_size);
                lzx.Flush();
            }

            const auto flags = ZoneLanguageFlags(m_zone, *m_content);
            const auto languages = static_cast<unsigned>(std::popcount(flags & 0x7FFFu));
            const auto& images = m_content->StreamedImages();
            const auto records = images.size() * STREAM_PARTS;
            if (records > MAX_STREAM_RECORDS)
                throw WritingException("IW5 Xenon zone has more streamed images than the game's table holds (0x4300 records)");

            std::vector<uint8_t> header;
            const auto put = [&header](const void* data, const size_t size)
            {
                const auto* bytes = static_cast<const uint8_t*>(data);
                header.insert(header.end(), bytes, bytes + size);
            };
            const auto put32 = [&put](const uint32_t value)
            {
                const auto be = endianness::ToBigEndian(value);
                put(&be, sizeof(be));
            };

            const auto zoneHeader = CreateHeaderForParams();
            put(&zoneHeader, sizeof(zoneHeader));
            // Read and ignored by the game; every stock zone holds 1.
            const uint8_t ignoredByte = 1u;
            put(&ignoredByte, 1u);
            // FILETIME of the build, ignored by the game: the zone's build time when it has one, else now.
            const auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
            const auto fileTime = endianness::ToBigEndian(m_zone.m_build_time.value_or((static_cast<uint64_t>(now) + 11644473600ull) * 10000000ull));
            put(&fileTime, sizeof(fileTime));

            put32(flags);
            put32(static_cast<uint32_t>(records));
            uint64_t firstParts = 0u;
            for (unsigned language = 0u; language < languages; ++language)
            {
                for (const auto* image : images)
                {
                    if (image->streamLanguageFlags != flags)
                        throw WritingException("IW5 Xenon streamed image language flags differ from the zone language flags");
                    const auto* block = image->streamFileNames + language * STREAM_RECORD * STREAM_PARTS;
                    put(block, STREAM_RECORD * STREAM_PARTS);
                    if (language == 0u)
                    {
                        uint32_t start, end;
                        std::memcpy(&start, block + 4u, sizeof(start));
                        std::memcpy(&end, block + 8u, sizeof(end));
                        start = endianness::FromBigEndian(start);
                        end = endianness::FromBigEndian(end);
                        if (end < start)
                            throw WritingException("IW5 Xenon streamed image record ends before it starts");
                        firstParts += end - start;
                    }
                }
            }

            // Trailing words: the file size, then the progress total = file size + the bytes of
            // each streamed image's first part (the data read with the zone). The stock linker's
            // exact formula is not in the game; this total is never below the stock value, so
            // the clamped progress fraction cannot overshoot.
            const auto fileSize = static_cast<uint64_t>(header.size()) + 8u + body.m_data.size();
            if (fileSize + firstParts > 0xFFFFFFFFull)
                throw WritingException("IW5 Xenon fastfile is too large for its header size fields");
            put32(static_cast<uint32_t>(fileSize));
            put32(static_cast<uint32_t>(fileSize + firstParts));

            stream->Write(header.data(), header.size());
            stream->Write(body.m_data.data(), body.m_data.size());
        }
    };
} // namespace

std::unique_ptr<ZoneWriter> ZoneWriterFactory::CreateWriter(const Zone& zone) const
{
    auto writer = std::make_unique<ZoneWriter>();

    SetupBlocks(*writer);

    auto contentWriter = std::make_unique<ContentWriter>(zone);
    const auto* contentWriterPtr = contentWriter.get();
    auto contentInMemory = std::make_unique<StepWriteZoneContentToMemory>(
        std::move(contentWriter), zone, 32u, ZoneConstants::OFFSET_BLOCK_BIT_COUNT, ZoneConstants::INSERT_BLOCK, true);
    auto* contentInMemoryPtr = contentInMemory.get();
    writer->AddWritingStep(std::move(contentInMemory));

    // Header, streamed-image table and the compressed body (see StepWriteFastFile)
    writer->AddWritingStep(std::make_unique<StepWriteFastFile>(zone, contentWriterPtr, contentInMemoryPtr));

    return std::move(writer);
}
