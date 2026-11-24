/*
This makes sure that the asset list of a zone without assets points at an empty asset array, as the game's linker writes
the TU24 patch zones that change nothing.

- A zone without assets and script strings is written to memory
- Its asset list holds no script strings (null) and no assets, with the asset array marked as following (-1)
*/

#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Zone/Stream/InMemoryZoneData.h"
#include "Zone/Stream/ZoneOutputStream.h"
#include "Zone/XBlock.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

using namespace IW5Xenon;

namespace
{
    std::uint32_t ReadBigEndian32(const std::vector<std::uint8_t>& bytes, const size_t offset)
    {
        return static_cast<std::uint32_t>(bytes[offset]) << 24u | static_cast<std::uint32_t>(bytes[offset + 1u]) << 16u
               | static_cast<std::uint32_t>(bytes[offset + 2u]) << 8u | bytes[offset + 3u];
    }

    TEST_CASE("IW5 Xenon gives the asset list of a zone without assets an empty asset array", "[iw5][xbox][system]")
    {
        Zone zone("EmptyAssetListIW5Xenon", 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_script_strings.InitializeForExistingZone(nullptr, 0u);

        std::vector<std::unique_ptr<XBlock>> owned;
        owned.emplace_back(std::make_unique<XBlock>("temp", XFILE_BLOCK_TEMP, XBlockType::BLOCK_TYPE_TEMP));
        owned.emplace_back(std::make_unique<XBlock>("physical", XFILE_BLOCK_PHYSICAL, XBlockType::BLOCK_TYPE_NORMAL));
        owned.emplace_back(std::make_unique<XBlock>("runtime", XFILE_BLOCK_RUNTIME, XBlockType::BLOCK_TYPE_RUNTIME));
        owned.emplace_back(std::make_unique<XBlock>("virtual", XFILE_BLOCK_VIRTUAL, XBlockType::BLOCK_TYPE_NORMAL));
        owned.emplace_back(std::make_unique<XBlock>("large", XFILE_BLOCK_LARGE, XBlockType::BLOCK_TYPE_NORMAL));
        owned.emplace_back(std::make_unique<XBlock>("callback", XFILE_BLOCK_CALLBACK, XBlockType::BLOCK_TYPE_NORMAL));
        owned.emplace_back(std::make_unique<XBlock>("script", XFILE_BLOCK_SCRIPT, XBlockType::BLOCK_TYPE_NORMAL));
        std::vector<XBlock*> blocks;
        for (const auto& block : owned)
            blocks.emplace_back(block.get());

        InMemoryZoneData data;
        const auto stream = ZoneOutputStream::Create(32u, ZoneConstants::OFFSET_BLOCK_BIT_COUNT, blocks, ZoneConstants::INSERT_BLOCK, data, true);
        ContentWriter writer(zone);
        writer.WriteContent(*stream);

        std::vector<std::uint8_t> bytes;
        for (const auto& buffer : data.m_buffers)
            bytes.insert(bytes.end(), buffer.m_data.get(), buffer.m_data.get() + buffer.m_size);
        REQUIRE(bytes.size() >= 16u);
        CHECK(ReadBigEndian32(bytes, 0u) == 0u);           // script string count
        CHECK(ReadBigEndian32(bytes, 4u) == 0u);           // no script strings
        CHECK(ReadBigEndian32(bytes, 8u) == 0u);           // asset count
        CHECK(ReadBigEndian32(bytes, 12u) == 0xFFFFFFFFu); // the empty asset array follows
    }
} // namespace
