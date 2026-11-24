#include "Game/IW5Xenon/IW5Xenon.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

namespace
{
    std::uint32_t ReadBE32(const std::string& data, const size_t offset)
    {
        std::uint32_t value = 0;
        for (size_t i = 0; i < 4u; ++i)
            value = (value << 8u) | static_cast<std::uint8_t>(data.at(offset + i));
        return value;
    }

    bool WriteLocalizeZone(const GameLanguage language, std::string& output, const std::optional<std::uint64_t> buildTime = std::nullopt)
    {
        Zone zone("FastFileHeaderIW5Xenon", 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_language = language;
        zone.m_build_time = buildTime;
        auto* entry = zone.Memory().Alloc<IW5::LocalizeEntry>();
        entry->name = "HEADER_TEST";
        entry->value = "value";
        zone.m_pools.AddAsset<IW5Xenon::AssetLocalize>(
            std::make_unique<XAssetInfo<IW5::LocalizeEntry>>(IW5Xenon::ASSET_TYPE_LOCALIZE_ENTRY, entry->name, entry));
        std::ostringstream stream(std::ios::binary);
        const auto result = ZoneWriting::WriteZone(stream, zone);
        output = stream.str();
        return result;
    }

    // The game's fastfile header reader checks the magic and version, takes the language flags and
    // the streamed-image record count per language, skips the records and reads two size words.
    TEST_CASE("IW5 Xenon fastfile header carries language flags, record count and size words", "[iw5][xbox][system]")
    {
        constexpr size_t LANGUAGE_FLAGS_OFFSET = 0x15u;
        constexpr size_t RECORD_COUNT_OFFSET = 0x19u;
        constexpr size_t SIZE_WORDS_OFFSET = 0x1Du; // no streamed images: the size words follow the count

        std::string file;
        REQUIRE(WriteLocalizeZone(GameLanguage::LANGUAGE_FRENCH, file));
        REQUIRE(file.size() > SIZE_WORDS_OFFSET + 8u);
        REQUIRE(std::memcmp(file.data(), "IWffu100", 8u) == 0);
        REQUIRE(ReadBE32(file, 8u) == 0x70u);
        // Language bit = 1 << (language - 1): french is the second language.
        REQUIRE(ReadBE32(file, LANGUAGE_FLAGS_OFFSET) == 0x2u);
        REQUIRE(ReadBE32(file, RECORD_COUNT_OFFSET) == 0u);
        // First word: the file size. Second word: the load-progress total, which is the file size
        // plus the first part of every streamed image; this zone has none.
        REQUIRE(ReadBE32(file, SIZE_WORDS_OFFSET) == file.size());
        REQUIRE(ReadBE32(file, SIZE_WORDS_OFFSET + 4u) == file.size());
    }

    // After the magic and version: a byte the game reads and ignores, which every stock zone sets, and the build time
    // (FILETIME, big-endian), which the game ignores as well.
    TEST_CASE("IW5 Xenon fastfile header holds the stock flag byte and the zone's build time", "[iw5][xbox][system]")
    {
        std::string file;
        REQUIRE(WriteLocalizeZone(GameLanguage::LANGUAGE_ENGLISH, file, 0x0123456789ABCDEFull));
        REQUIRE(file.size() > 0x15u);
        CHECK(static_cast<std::uint8_t>(file[0x0C]) == 1u);
        CHECK(ReadBE32(file, 0x0Du) == 0x01234567u);
        CHECK(ReadBE32(file, 0x11u) == 0x89ABCDEFu);
    }

    TEST_CASE("IW5 Xenon fastfile header takes the current time without a build time", "[iw5][xbox][system]")
    {
        std::string file;
        REQUIRE(WriteLocalizeZone(GameLanguage::LANGUAGE_ENGLISH, file));
        // FILETIME of a time after 2020 (0x01D5C0..) and before 2100.
        const auto high = ReadBE32(file, 0x0Du);
        CHECK(high > 0x01D5C000u);
        CHECK(high < 0x02400000u);
    }

    // The game stops with a language mismatch when the header flags do not overlap the console
    // language, so a zone that cannot derive its language from sounds or streamed images and does
    // not declare one is not written.
    TEST_CASE("IW5 Xenon zone without a language is not written", "[iw5][xbox][system]")
    {
        std::string file;
        REQUIRE_FALSE(WriteLocalizeZone(GameLanguage::LANGUAGE_NONE, file));
    }
} // namespace
