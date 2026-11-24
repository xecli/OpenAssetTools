#include "Game/IW5Xenon/FileLanguageContextIW5Xenon.h"

#include "Cryptography.h"
#include "Game/IW5/ZoneConstantsIW5.h"
#include "Game/IW5/ZoneLoaderFactoryIW5.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Game/IW5Xenon/ZoneLoaderFactoryIW5Xenon.h"
#include "Loading/Exception/UnexpectedEndOfFileException.h"
#include "Loading/Steps/StepSkipZoneImageHeaders.h"
#include "Loading/ZoneDataPeeking.h"
#include "Utils/Endianness.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>
#include <vector>

namespace
{
    class HeaderInput final : public ILoadingStream
    {
    public:
        HeaderInput(std::vector<std::uint8_t> bytes, size_t chunk)
            : data(std::move(bytes)),
              chunkSize(chunk)
        {
        }

        size_t Load(void* dst, size_t size) override
        {
            const auto count = std::min({size, data.size() - pos, chunkSize});
            if (count)
                std::memcpy(dst, data.data() + pos, count);
            pos += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(pos);
        }

        std::vector<std::uint8_t> data;
        size_t pos = 0u, chunkSize;
    };

    void Set32(std::vector<std::uint8_t>& data, size_t pos, std::uint32_t value)
    {
        for (size_t i = 0u; i < 4u; ++i)
            data[pos + i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
    }

    std::vector<std::uint8_t> XenonZoneHeader()
    {
        std::vector<std::uint8_t> bytes(sizeof(ZoneHeader), 0u);
        std::memcpy(bytes.data(), IW5Xenon::ZoneConstants::MAGIC_UNSIGNED, 8u);
        Set32(bytes, 8u, static_cast<std::uint32_t>(IW5Xenon::ZoneConstants::ZONE_VERSION));
        return bytes;
    }

    std::vector<std::uint8_t> Header(std::uint32_t flags, std::uint32_t images, size_t descriptorBytes)
    {
        std::vector<std::uint8_t> bytes(16u + descriptorBytes, 0xA5u);
        Set32(bytes, 0u, flags);
        Set32(bytes, 4u, images);
        return bytes;
    }

    std::vector<std::uint8_t> StoredZoneFrame(const std::vector<std::uint8_t>& decoded)
    {
        REQUIRE(decoded.size() < 0x8000u);
        const auto bits = 0x30000000u | (static_cast<std::uint32_t>(decoded.size()) << 4u);
        std::vector<std::uint8_t> framed{0xFFu,
                                         static_cast<std::uint8_t>(decoded.size() >> 8u),
                                         static_cast<std::uint8_t>(decoded.size()),
                                         static_cast<std::uint8_t>((decoded.size() + 16u) >> 8u),
                                         static_cast<std::uint8_t>(decoded.size() + 16u),
                                         static_cast<std::uint8_t>(bits >> 16u),
                                         static_cast<std::uint8_t>(bits >> 24u),
                                         static_cast<std::uint8_t>(bits),
                                         static_cast<std::uint8_t>(bits >> 8u)};
        for (unsigned i = 0u; i < 3u; ++i)
            framed.insert(framed.end(), {1u, 0u, 0u, 0u});
        framed.insert(framed.end(), decoded.begin(), decoded.end());
        framed.insert(framed.end(), 5u, 0u);
        return framed;
    }

    std::vector<std::uint8_t> EmptyZoneFrame()
    {
        // Original synthetic stored LZX block: sizes, seven blocks, empty asset table.
        std::vector<std::uint8_t> decoded(52u, 0u);
        for (size_t i = 0u; i < 7u; ++i)
            Set32(decoded, 8u + 4u * i, 512u);
        Set32(decoded, 0u, 16u);
        return StoredZoneFrame(decoded);
    }
} // namespace

TEST_CASE("Xbox image headers retain full flags and count only the low fifteen bits", "[iw5][xbox][parser]")
{
    for (const auto flags : {0u, 1u, 0x1FFu, 0x7FFFu, 0xFFFF8000u, 0x800001FFu})
    {
        INFO(flags);
        const IW5Xenon::FileLanguageContext expected(flags);
        const auto descriptorBytes = size_t{12u} * 83u * expected.VariantCount();
        auto bytes = Header(flags, 83u, descriptorBytes);
        const auto headerSize = bytes.size();
        bytes.push_back(0xCCu);
        for (const auto chunk : {1u, 3u, 8192u})
        {
            HeaderInput input(bytes, chunk);
            ZoneLoader loader(nullptr);
            std::optional<std::uint32_t> observed;
            unsigned calls = 0u;
            auto step = step::CreateStepSkipZoneImageHeaders(
                [&](std::uint32_t value)
                {
                    observed = value;
                    ++calls;
                });
            REQUIRE_NOTHROW(step->PerformStep(loader, input));
            REQUIRE(observed == flags);
            REQUIRE(calls == 1u);
            REQUIRE(input.pos == headerSize);
            REQUIRE(input.data.at(input.pos) == 0xCCu);
        }
    }
    STATIC_REQUIRE(IW5Xenon::FileLanguageContext(0x800001FFu).VariantCount() == 9u);
    STATIC_REQUIRE(IW5Xenon::FileLanguageContext(0xFFFF8000u).VariantCount() == 0u);
    STATIC_REQUIRE(IW5Xenon::FileLanguageContext(0x7FFFu).VariantCount() == 15u);
}

TEST_CASE("Xbox image header truncations never expose incomplete language context", "[iw5][xbox][parser]")
{
    const auto complete = Header(0x1FFu, 1u, 108u);
    for (size_t cut = 0u; cut < complete.size(); ++cut)
    {
        INFO(cut);
        HeaderInput input(std::vector<std::uint8_t>(complete.begin(), complete.begin() + cut), 3u);
        ZoneLoader loader(nullptr);
        bool called = false;
        auto step = step::CreateStepSkipZoneImageHeaders(
            [&](std::uint32_t)
            {
                called = true;
            });
        REQUIRE_THROWS_AS(step->PerformStep(loader, input), UnexpectedEndOfFileException);
        REQUIRE_FALSE(called);
        REQUIRE(input.pos == cut);
    }
}

TEST_CASE("Xbox image header size products cannot wrap into a successful short header", "[iw5][xbox][parser]")
{
    for (const auto images : {0x40000000u, 0xFFFFFFFFu})
    {
        HeaderInput input(Header(15u, images, 0u), 8192u);
        ZoneLoader loader(nullptr);
        bool called = false;
        auto step = step::CreateStepSkipZoneImageHeaders(
            [&](std::uint32_t)
            {
                called = true;
            });
        REQUIRE_THROWS_AS(step->PerformStep(loader, input), UnexpectedEndOfFileException);
        REQUIRE_FALSE(called);
    }
    // Existing callers can still omit a callback.
    HeaderInput input(Header(1u, 0u, 0u), 1u);
    ZoneLoader loader(nullptr);
    auto step = step::CreateStepSkipZoneImageHeaders();
    REQUIRE_NOTHROW(step->PerformStep(loader, input));
    REQUIRE(input.pos == 16u);
}

TEST_CASE("IW5 Xbox factory loads zones with any image header language flags", "[iw5][xbox][parser]")
{
    IW5Xenon::ZoneLoaderFactory factory;
    for (const auto flags : {0x800001FFu, 1u, 0u})
    {
        INFO(flags);
        auto bytes = XenonZoneHeader();
        bytes.insert(bytes.end(), 9u, 0u);
        const auto imageHeader = Header(flags, 0u, 0u);
        const auto frame = EmptyZoneFrame();
        bytes.insert(bytes.end(), imageHeader.begin(), imageHeader.end());
        bytes.insert(bytes.end(), frame.begin(), frame.end());
        std::istringstream input(std::string(bytes.begin(), bytes.end()), std::ios::binary);
        ZoneDataPeeking peek(input);
        REQUIRE(factory.InspectZoneHeader(peek).has_value());
        auto loader = factory.CreateLoaderForHeader(peek, "language_fixture_" + std::to_string(flags), std::nullopt);
        REQUIRE(loader != nullptr);
        input.seekg(0, std::ios::beg);
        auto zone = loader->LoadZone(input);
        REQUIRE(zone != nullptr);
        REQUIRE(zone->m_game_id == GameId::IW5XENON);
        REQUIRE(zone->m_platform == GamePlatform::XBOX);
        REQUIRE(zone->m_pools.GetTotalAssetCount() == 0u);
    }
    // The PC factory must not claim the big-endian Xbox header.
    {
        const auto bytes = XenonZoneHeader();
        std::istringstream input(std::string(bytes.begin(), bytes.end()), std::ios::binary);
        ZoneDataPeeking peek(input);
        REQUIRE_FALSE(IW5::ZoneLoaderFactory().InspectZoneHeader(peek).has_value());
    }
    IW5Xenon::LoadContext context;
    REQUIRE_FALSE(context.m_file_language_context.has_value());
}

TEST_CASE("IW5 Xbox factory rejects valid LZX termination inside an unfinished audio asset", "[iw5][xbox][parser]")
{
    IW5Xenon::ZoneLoaderFactory factory;
    std::vector<std::uint8_t> decoded(198u, 0u);
    Set32(decoded, 0u, 162u);
    for (size_t i = 0u; i < 7u; ++i)
        Set32(decoded, 8u + 4u * i, 512u);
    Set32(decoded, 44u, 1u);
    Set32(decoded, 48u, 0xFFFFFFFFu);
    Set32(decoded, 52u, 10u);
    Set32(decoded, 56u, 0xFFFFFFFFu);
    Set32(decoded, 60u, 0xFFFFFFFFu);
    decoded[196u] = 'c';
    for (const auto size : {194u, 198u})
    {
        INFO(size);
        const auto frame = StoredZoneFrame(std::vector<std::uint8_t>(decoded.begin(), decoded.begin() + size));
        auto bytes = XenonZoneHeader();
        bytes.insert(bytes.end(), 9u, 0u);
        const auto imageHeader = Header(1u, 0u, 0u);
        bytes.insert(bytes.end(), imageHeader.begin(), imageHeader.end());
        bytes.insert(bytes.end(), frame.begin(), frame.end());
        std::istringstream input(std::string(bytes.begin(), bytes.end()), std::ios::binary);
        ZoneDataPeeking peek(input);
        auto loader = factory.CreateLoaderForHeader(peek, "audio_eof_fixture", std::nullopt);
        REQUIRE(loader != nullptr);
        input.seekg(0, std::ios::beg);
        auto zone = loader->LoadZone(input);
        if (size < decoded.size())
            REQUIRE(zone == nullptr);
        else
        {
            REQUIRE(zone != nullptr);
            REQUIRE(zone->m_pools.GetTotalAssetCount() == 1u);
            REQUIRE(zone->m_pools.GetAsset(IW5Xenon::ASSET_TYPE_SOUND_CURVE, "c") != nullptr);
        }
    }
}
