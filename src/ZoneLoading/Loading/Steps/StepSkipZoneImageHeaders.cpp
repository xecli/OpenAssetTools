#include "StepSkipZoneImageHeaders.h"

#include "Loading/Exception/UnexpectedEndOfFileException.h"
#include "Utils/Endianness.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace
{
    void ReadExact(ILoadingStream& stream, void* buffer, const size_t size)
    {
        auto* bytes = static_cast<std::uint8_t*>(buffer);
        size_t read = 0u;
        while (read < size)
        {
            const auto count = stream.Load(bytes + read, size - read);
            if (count == 0u)
                throw UnexpectedEndOfFileException();
            read += count;
        }
    }

    class StepSkipZoneImageHeaders final : public ILoadingStep
    {
    public:
        explicit StepSkipZoneImageHeaders(std::function<void(std::uint32_t)> onLanguageFlags, std::function<void(ZoneImageHeaders&&)> onHeaders = {})
            : m_on_language_flags(std::move(onLanguageFlags)),
              m_on_headers(std::move(onHeaders))
        {
        }

        void PerformStep(ZoneLoader& zoneLoader, ILoadingStream& stream) override
        {
            // BE language flags, BE image count, 12 bytes per image/language,
            // then two unknown four-byte words.
            std::uint32_t languageFlags;
            ReadExact(stream, &languageFlags, sizeof(languageFlags));
            languageFlags = endianness::FromBigEndian(languageFlags);
            std::uint32_t imageCount;
            ReadExact(stream, &imageCount, sizeof(imageCount));
            imageCount = endianness::FromBigEndian(imageCount);
            const auto languageCount = std::popcount(languageFlags & 0x7FFFu);

            // Keep the product wide on both hosts. A 32-bit intermediate can
            // wrap to zero and mistake image descriptors for the next header.
            auto remaining = std::uint64_t{12u} * imageCount * static_cast<unsigned>(languageCount);
            ZoneImageHeaders headers;
            headers.languageFlags = languageFlags;
            headers.imageCount = imageCount;
            std::array<std::uint8_t, 8192u> buffer{};
            while (remaining)
            {
                const auto count = static_cast<size_t>(std::min(remaining, std::uint64_t{buffer.size()}));
                ReadExact(stream, buffer.data(), count);
                if (m_on_headers)
                    headers.records.insert(headers.records.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(count));
                remaining -= count;
            }

            ReadExact(stream, headers.tail.data(), headers.tail.size());
            if (m_on_language_flags)
                m_on_language_flags(languageFlags);
            if (m_on_headers)
                m_on_headers(std::move(headers));
        }

    private:
        std::function<void(std::uint32_t)> m_on_language_flags;
        std::function<void(ZoneImageHeaders&&)> m_on_headers;
    };
} // namespace

namespace step
{
    std::unique_ptr<ILoadingStep> CreateStepSkipZoneImageHeaders(std::function<void(std::uint32_t)> onLanguageFlags)
    {
        return std::make_unique<StepSkipZoneImageHeaders>(std::move(onLanguageFlags));
    }

    std::unique_ptr<ILoadingStep> CreateStepReadZoneImageHeaders(std::function<void(ZoneImageHeaders&&)> onHeaders)
    {
        return std::make_unique<StepSkipZoneImageHeaders>(std::function<void(std::uint32_t)>{}, std::move(onHeaders));
    }
} // namespace step
