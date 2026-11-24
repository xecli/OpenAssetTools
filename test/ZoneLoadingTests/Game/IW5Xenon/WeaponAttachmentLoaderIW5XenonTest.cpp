#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/WeaponTypesIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/weaponattachment/weaponattachment_load_db.h"
#include "Loading/Exception/LoadingException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class AttachmentInput final : public ILoadingStream
    {
    public:
        explicit AttachmentInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* destination, const size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("attachment fixture exhausted");
            std::memcpy(destination, data.data() + position, count);
            position += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(position);
        }

        std::vector<std::uint8_t> data;
        size_t position{};
    };

    struct AttachmentContext
    {
        explicit AttachmentContext(std::vector<std::uint8_t> bytes)
            : zone("attachment_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            for (unsigned index = 0u; index < MAX_XFILE_COUNT; ++index)
            {
                const auto type = index == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : index == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                                 : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("attachment", index, type);
                const auto blockSize = index == XFILE_BLOCK_VIRTUAL ? std::max<std::size_t>(4u * 1024u * 1024u, 0x335244u + source.data.size() + 4096u)
                                                                    : (index == XFILE_BLOCK_TEMP ? 4096u : 16384u);
                block->Alloc(blockSize);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        void PrimeVirtual(const std::size_t offset)
        {
            auto* block = blocks[XFILE_BLOCK_VIRTUAL];
            const auto originalType = block->m_type;
            // Runtime blocks advance their cursor while zero-filling, which
            // lets the extracted fixture retain its original input position.
            block->m_type = XBlockType::BLOCK_TYPE_RUNTIME;
            stream->PushBlock(XFILE_BLOCK_VIRTUAL);
            auto* prefix = static_cast<std::uint8_t*>(stream->Alloc(1u));
            stream->LoadPartial(prefix, offset);
            stream->PopBlock();
            block->m_type = originalType;
        }

        Zone zone;
        LoadContext load;
        AttachmentInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    void Be32(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint32_t value)
    {
        for (size_t index = 0u; index < 4u; ++index)
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (24u - index * 8u));
    }

    WeaponAttachment* Following()
    {
        return reinterpret_cast<WeaponAttachment*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    }

    std::vector<std::uint8_t> Root()
    {
        std::vector<std::uint8_t> bytes(0xA4u, 0u);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        return bytes;
    }

} // namespace

TEST_CASE("IW5 Xenon attachment wire records retain the TU24 fixed sizes", "[iw5][xbox][parser]")
{
    STATIC_REQUIRE(WEAPON_ATTACHMENT_WIRE_SIZE == 0xA4u);
    STATIC_REQUIRE(ATT_PROJECTILE_WIRE_SIZE == 0x5Cu);
    STATIC_REQUIRE(AttAmmoGeneral{}.source.size() == 0x18u);
    STATIC_REQUIRE(AttADSOverlay{}.source.size() == 0x28u);
    STATIC_REQUIRE(AttRumbles{}.source.size() == 0x08u);
    STATIC_REQUIRE(WeaponAttachment{}.source.size() == 0xA4u);
}

TEST_CASE("IW5 Xenon attachment consumes a fixed body for every nonzero optional child selector", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    Be32(bytes, 0x24u, 0x12345678u);
    bytes.insert(bytes.end(), {'a', 't', 't', 0});
    bytes.insert(bytes.end(), 7u, 0xA5u);

    AttachmentContext context(bytes);
    Loader_WeaponAttachment loader(context.zone, *context.stream, context.load);
    auto* attachment = Following();
    const auto* info = loader.Load(&attachment);

    REQUIRE(info != nullptr);
    REQUIRE(attachment->sight != nullptr);
    REQUIRE(attachment->sight->source[0] == 0xA5u);
    REQUIRE(context.source.position == bytes.size());
}

TEST_CASE("IW5 Xenon attachment sound union reads nested four bytes before XString", "[iw5][xbox][parser]")
{
    auto bytes = Root();
    Be32(bytes, 0x68u, 0x12345678u);
    bytes.insert(bytes.end(), {'a', 't', 't', 0});
    std::vector<std::uint8_t> projectile(0x5Cu, 0u);
    Be32(projectile, 0x30u, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), projectile.begin(), projectile.end());
    bytes.insert(bytes.end(), {0xFFu, 0xFFu, 0xFFu, 0xFFu, 's', 'h', 'o', 't', 0});

    AttachmentContext context(bytes);
    Loader_WeaponAttachment loader(context.zone, *context.stream, context.load);
    auto* attachment = Following();
    const auto* info = loader.Load(&attachment);

    REQUIRE(info != nullptr);
    REQUIRE(attachment->projectile != nullptr);
    REQUIRE(attachment->projectile->projExplosionSound.name != nullptr);
    REQUIRE(std::string(attachment->projectile->projExplosionSound.name->soundName) == "shot");
    REQUIRE(info->m_indirect_asset_references.size() == 1u);
    REQUIRE(info->m_indirect_asset_references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "shot"));
    REQUIRE(context.source.position == bytes.size());
}
