#include "Cryptography.h"
#include "Game/IW5Xenon/ContentLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/VehicleTypesIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/vehicle/vehicle_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Loading/Exception/InvalidOffsetBlockException.h"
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
#include <stdexcept>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    class VehicleInput final : public ILoadingStream
    {
    public:
        explicit VehicleInput(std::vector<std::uint8_t> bytes)
            : data(std::move(bytes))
        {
        }

        size_t Load(void* destination, const size_t count) override
        {
            if (count > data.size() - position)
                throw std::out_of_range("Vehicle fixture exhausted");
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

    struct VehicleContext
    {
        explicit VehicleContext(std::vector<std::uint8_t> bytes)
            : zone("vehicle_fixture", 0, GameId::IW5XENON, GamePlatform::XBOX),
              source(std::move(bytes))
        {
            static constexpr std::array<XBlockType, MAX_XFILE_COUNT> TYPES{
                XBlockType::BLOCK_TYPE_TEMP,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_RUNTIME,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_NORMAL,
                XBlockType::BLOCK_TYPE_NORMAL,
            };
            // The authenticated name pointer addresses VIRTUAL + 0x254A47, so the
            // virtual block must be larger than that offset.
            const std::array<size_t, MAX_XFILE_COUNT> sizes{0x1000u, 0x1000u, 0x1000u, 0x260000u, 0x1000u, 0x1000u, 0x1000u};
            for (unsigned index = 0u; index < MAX_XFILE_COUNT; ++index)
            {
                auto block = std::make_unique<XBlock>("vehicle", index, TYPES[index]);
                block->Alloc(sizes[index]);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, source, zone.Memory(), std::nullopt);
        }

        void SeedVirtual(const std::size_t offset, const char* value) const
        {
            std::memcpy(blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + offset, value, std::strlen(value) + 1u);
        }

        Zone zone;
        LoadContext load;
        VehicleInput source;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    // Authenticated immediate successor root + inline name prefix at decoded
    // offset 50,064,336: rawfile index 8454, words FFFFFFFF 000015F0 000063CB
    // FFFFFFFF, then "animtrees/vehicles.atr" and a NUL. 16 + 22 + 1 = 39 bytes.
    constexpr std::array<std::uint8_t, 39u> SUCCESSOR_PREFIX{0xFFu, 0xFFu, 0xFFu, 0xFFu, 0x00u, 0x00u, 0x15u, 0xF0u, 0x00u, 0x00u, 0x63u, 0xCBu, 0xFFu,
                                                             0xFFu, 0xFFu, 0xFFu, 'a',   'n',   'i',   'm',   't',   'r',   'e',   'e',   's',   '/',
                                                             'v',   'e',   'h',   'i',   'c',   'l',   'e',   's',   '.',   'a',   't',   'r',   0x00u};

    void Be16(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint16_t value)
    {
        bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value & 0xFFu);
    }

    void Be32(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint32_t value)
    {
        for (size_t index = 0u; index < 4u; ++index)
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (24u - index * 8u));
    }

    void AppendName(std::vector<std::uint8_t>& bytes, const char* name)
    {
        bytes.insert(bytes.end(), name, name + std::strlen(name) + 1u);
    }

    void AppendBe32(std::vector<std::uint8_t>& bytes, const std::uint32_t value)
    {
        const auto offset = bytes.size();
        bytes.resize(offset + 4u);
        Be32(bytes, offset, value);
    }

    // One FOLLOWING SndAliasCustom inline record: the nested four-byte selector
    // followed by the NUL-terminated sound name.
    void AppendFollowingSound(std::vector<std::uint8_t>& bytes, const char* name)
    {
        AppendBe32(bytes, 0xFFFFFFFFu);
        AppendName(bytes, name);
    }

    std::vector<std::uint8_t> Record(const std::uint32_t nameSelector = 0x30000001u)
    {
        std::vector<std::uint8_t> bytes(VEHICLE_WIRE_SIZE, 0u);
        Be32(bytes, offsetof(VehicleWire, name), nameSelector);
        Be32(bytes, offsetof(VehicleWire, type), 1u);
        return bytes;
    }

    Vehicle* Following()
    {
        return reinterpret_cast<Vehicle*>(static_cast<std::uintptr_t>(0xFFFFFFFFu));
    }

    void RequireSuccessorIntact(VehicleContext& context)
    {
        REQUIRE(context.source.position == VEHICLE_WIRE_SIZE);
        std::array<std::uint8_t, SUCCESSOR_PREFIX.size()> successor{};
        REQUIRE(context.source.Load(successor.data(), successor.size()) == successor.size());
        REQUIRE(successor == SUCCESSOR_PREFIX);
        REQUIRE(context.source.position == VEHICLE_WIRE_SIZE + SUCCESSOR_PREFIX.size());
    }

    void RequireSuccessorAt(VehicleContext& context, const std::size_t expectedPosition)
    {
        REQUIRE(context.source.position == expectedPosition);
        std::array<std::uint8_t, SUCCESSOR_PREFIX.size()> successor{};
        REQUIRE(context.source.Load(successor.data(), successor.size()) == successor.size());
        REQUIRE(successor == SUCCESSOR_PREFIX);
        REQUIRE(context.source.position == expectedPosition + SUCCESSOR_PREFIX.size());
    }

    // Registers a packed (block 3) alias for the raw direct-asset selector so
    // the established child loaders resolve it. The host pointer is also
    // written into the virtual block so the native x86 resolution path sees the
    // same value as the x64 lookup path.
    void AddPackedLookup(VehicleContext& context, void* const pointerSlot, const std::uint32_t selector)
    {
        REQUIRE((selector & 0xF0000000u) == 0x30000000u);
        const auto offset = static_cast<std::size_t>((selector - 1u) & 0x0FFFFFFFu);
        auto* buffer = context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get();
        REQUIRE(offset + sizeof(void*) <= context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer_size);
        std::memcpy(buffer + offset, pointerSlot, sizeof(void*));
        context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
        context.stream->AddPointerLookup(pointerSlot, buffer + offset);
        context.stream->PopBlock();
    }

    constexpr std::size_t WEAPON_MINIMAL_ROOT_SIZE = 184u;
    constexpr std::size_t WEAPON_DEF_WIRE_SIZE = 1956u;
    constexpr std::size_t PHYSPRESET_WIRE_SIZE_MIN = 68u;

    // Compact all-null Weapon child: internal name and definition are FOLLOWING;
    // the 1,956-byte definition body has only null selectors.
    std::vector<std::uint8_t> MinimalWeapon(const std::string& name)
    {
        std::vector<std::uint8_t> bytes(WEAPON_MINIMAL_ROOT_SIZE, 0u);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        Be32(bytes, 4u, 0xFFFFFFFFu);
        bytes.insert(bytes.end(), name.begin(), name.end());
        bytes.push_back(0u);
        bytes.resize(bytes.size() + WEAPON_DEF_WIRE_SIZE, 0u);
        return bytes;
    }

    // Compact PhysPreset child: inline FOLLOWING name, null sndAliasPrefix and
    // otherwise zero scalars.
    std::vector<std::uint8_t> MinimalPhysPreset(const std::string& name)
    {
        std::vector<std::uint8_t> bytes(PHYSPRESET_WIRE_SIZE_MIN, 0u);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        bytes.insert(bytes.end(), name.begin(), name.end());
        bytes.push_back(0u);
        return bytes;
    }

    constexpr std::size_t MATERIAL_WIRE_SIZE_MIN = 0x58u;

    // Compact Material child: FOLLOWING inline name at +0, null techniqueSet and
    // empty texture/constant/state/sub-material arrays. The material body reads
    // the inline name, so the record occupies 0x58 + name + NUL source bytes.
    std::vector<std::uint8_t> MinimalMaterial(const std::string& name)
    {
        std::vector<std::uint8_t> bytes(MATERIAL_WIRE_SIZE_MIN, 0u);
        Be32(bytes, 0u, 0xFFFFFFFFu);
        bytes.insert(bytes.end(), name.begin(), name.end());
        bytes.push_back(0u);
        return bytes;
    }

    void RequireRejectedBeforeChildren(const std::vector<std::uint8_t>& record)
    {
        VehicleContext context(record);
        Loader_Vehicle loader(context.zone, *context.stream, context.load);
        auto* vehicle = Following();
        REQUIRE_THROWS_AS(loader.Load(&vehicle), InvalidAssetLengthException);
        REQUIRE(context.source.position == VEHICLE_WIRE_SIZE);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
} // namespace

TEST_CASE("IW5 Xenon Vehicle wire records retain the TU24 fixed sizes and offsets", "[iw5][xbox][parser]")
{
    STATIC_REQUIRE(VEHICLE_WIRE_SIZE == 0x3FCu);
    STATIC_REQUIRE(VEHICLE_PHYS_DEF_WIRE_SIZE == 0xB4u);
    STATIC_REQUIRE(VEHICLE_SURFACE_SND_COUNT == 31u);
    STATIC_REQUIRE(VEHICLE_SOUND_SLOT_COUNT == 53u);
    STATIC_REQUIRE(SUCCESSOR_PREFIX.size() == 39u);
    STATIC_REQUIRE(sizeof(VehicleWire) == 0x3FCu);
    STATIC_REQUIRE(sizeof(VehiclePhysDefWire) == 0xB4u);
    STATIC_REQUIRE(offsetof(VehicleWire, name) == 0x000u);
    STATIC_REQUIRE(offsetof(VehicleWire, type) == 0x004u);
    STATIC_REQUIRE(offsetof(VehicleWire, useHintString) == 0x008u);
    STATIC_REQUIRE(offsetof(VehicleWire, vehPhysDef) == 0x0ACu);
    STATIC_REQUIRE(offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, physPresetName) == 0x0B0u);
    STATIC_REQUIRE(offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, physPreset) == 0x0B4u);
    STATIC_REQUIRE(offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, accelGraphName) == 0x0B8u);
    STATIC_REQUIRE(offsetof(VehicleWire, turretWeaponName) == 0x280u);
    STATIC_REQUIRE(offsetof(VehicleWire, turretWeapon) == 0x284u);
    STATIC_REQUIRE(offsetof(VehicleWire, turretSpinSnd) == 0x2ACu);
    STATIC_REQUIRE(offsetof(VehicleWire, turretStopSnd) == 0x2B0u);
    STATIC_REQUIRE(offsetof(VehicleWire, trophyTags) == 0x2C8u);
    STATIC_REQUIRE(offsetof(VehicleWire, trophyExplodeFx) == 0x2D0u);
    STATIC_REQUIRE(offsetof(VehicleWire, trophyFlashFx) == 0x2D4u);
    STATIC_REQUIRE(offsetof(VehicleWire, compassFriendlyIcon) == 0x2D8u);
    STATIC_REQUIRE(offsetof(VehicleWire, compassEnemyIcon) == 0x2DCu);
    STATIC_REQUIRE(offsetof(VehicleWire, compassFriendlyAltIcon) == 0x2E0u);
    STATIC_REQUIRE(offsetof(VehicleWire, compassEnemyAltIcon) == 0x2E4u);
    STATIC_REQUIRE(offsetof(VehicleWire, idleLowSnd) == 0x2F0u);
    STATIC_REQUIRE(offsetof(VehicleWire, engineHighSnd) == 0x2FCu);
    STATIC_REQUIRE(offsetof(VehicleWire, audioOriginTag) == 0x304u);
    STATIC_REQUIRE(offsetof(VehicleWire, idleLowSndAlt) == 0x308u);
    STATIC_REQUIRE(offsetof(VehicleWire, engineHighSndAlt) == 0x314u);
    STATIC_REQUIRE(offsetof(VehicleWire, audioOriginTagAlt) == 0x31Cu);
    STATIC_REQUIRE(offsetof(VehicleWire, turretSpinSndAlt) == 0x320u);
    STATIC_REQUIRE(offsetof(VehicleWire, engineStartUpSnd) == 0x328u);
    STATIC_REQUIRE(offsetof(VehicleWire, engineShutdownSnd) == 0x330u);
    STATIC_REQUIRE(offsetof(VehicleWire, engineRampDownSnd) == 0x344u);
    STATIC_REQUIRE(offsetof(VehicleWire, suspensionSoftSnd) == 0x34Cu);
    STATIC_REQUIRE(offsetof(VehicleWire, collisionSnd) == 0x35Cu);
    STATIC_REQUIRE(offsetof(VehicleWire, speedSnd) == 0x364u);
    STATIC_REQUIRE(offsetof(VehicleWire, surfaceSndPrefix) == 0x36Cu);
    STATIC_REQUIRE(offsetof(VehicleWire, surfaceSnds) == 0x370u);
    STATIC_REQUIRE(offsetof(Vehicle, source) == 0u);
    STATIC_REQUIRE(Vehicle{}.source.size() == 0x3FCu);
}

TEST_CASE("IW5 Xenon Vehicle consumes exactly 0x3FC for a packed-name null-child record", "[iw5][xbox][parser]")
{
    auto bytes = Record(0x30000001u);
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    context.SeedVirtual(0u, "vehs/test");

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(info->Asset() == vehicle);
    REQUIRE(vehicle->name == reinterpret_cast<const char*>(context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get()));
    REQUIRE(std::string(vehicle->name) == "vehs/test");
    REQUIRE(vehicle->type == 1);
    REQUIRE(vehicle->trophyTags[0] == 0u);
    REQUIRE(vehicle->trophyTags[1] == 0u);
    REQUIRE(vehicle->trophyTags[2] == 0u);
    REQUIRE(vehicle->trophyTags[3] == 0u);
    REQUIRE(vehicle->audioOriginTag == 0u);
    REQUIRE(vehicle->audioOriginTagAlt == 0u);
    REQUIRE(info->m_used_script_strings == std::vector<scr_string_t>(6u, 0u));
    REQUIRE(vehicle->useHintString == nullptr);
    REQUIRE(vehicle->physPresetName == nullptr);
    REQUIRE(vehicle->physPreset == nullptr);
    REQUIRE(vehicle->accelGraphName == nullptr);
    REQUIRE(vehicle->turretWeaponName == nullptr);
    REQUIRE(vehicle->turretWeapon == nullptr);
    REQUIRE(vehicle->surfaceSndPrefix == nullptr);
    for (const auto* sound : {&vehicle->turretSpinSnd, &vehicle->turretStopSnd, &vehicle->engineHighSnd, &vehicle->surfaceSnds[0]})
        REQUIRE(sound->name == nullptr);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "vehs/test") == info);

    // The successor sentinel starts immediately at root + 0x3FC and is unread.
    RequireSuccessorIntact(context);
}

TEST_CASE("IW5 Xenon Vehicle resolves an inline FOLLOWING name and preserves the sentinel", "[iw5][xbox][parser]")
{
    auto bytes = Record(0xFFFFFFFFu);
    AppendName(bytes, "vehicles/inline"); // 16 bytes (15 + NUL)
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(std::string(vehicle->name) == "vehicles/inline");
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "vehicles/inline") == info);

    // Exactly the 0x3FC root plus the 16-byte inline name were consumed.
    REQUIRE(context.source.position == VEHICLE_WIRE_SIZE + 16u);
    std::array<std::uint8_t, SUCCESSOR_PREFIX.size()> successor{};
    REQUIRE(context.source.Load(successor.data(), successor.size()) == successor.size());
    REQUIRE(successor == SUCCESSOR_PREFIX);
    REQUIRE(context.source.position == VEHICLE_WIRE_SIZE + 16u + SUCCESSOR_PREFIX.size());
}

TEST_CASE("IW5 Xenon Vehicle rejects a null root name before child consumption", "[iw5][xbox][parser]")
{
    RequireRejectedBeforeChildren(Record(0u));
}

TEST_CASE("IW5 Xenon Vehicle loads four consecutive inline sounds at 0x2F0 in machine order", "[iw5][xbox][parser]")
{
    // The authenticated index 8472 record has four consecutive FOLLOWING sound
    // slots at 0x2F0..0x2FC. Each one reads exactly one nested four-byte
    // selector followed by its inline NUL-terminated name, in root order.
    constexpr std::uint32_t NAME_SELECTOR = 0x30200001u; // VIRTUAL + 0x200000
    constexpr const char* SOUND_NAMES[4] = {"idle_low", "idle_high", "engine_low", "engine_high"};

    auto bytes = Record(NAME_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, idleLowSnd), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, idleHighSnd), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, engineLowSnd), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, engineHighSnd), 0xFFFFFFFFu);
    for (const auto* name : SOUND_NAMES)
        AppendFollowingSound(bytes, name);
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    context.SeedVirtual(0x200000u, "vehs/four_sounds");
    Sound sounds[4]{};
    for (std::size_t index = 0u; index < 4u; ++index)
        context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, SOUND_NAMES[index], &sounds[index], {}, {}, {});

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(std::string(vehicle->name) == "vehs/four_sounds");

    const SoundAliasCustom* loaded[4] = {&vehicle->idleLowSnd, &vehicle->idleHighSnd, &vehicle->engineLowSnd, &vehicle->engineHighSnd};
    for (std::size_t index = 0u; index < 4u; ++index)
    {
        INFO("index=" << index);
        REQUIRE(loaded[index]->name != nullptr);
        REQUIRE(loaded[index]->name->soundName != nullptr);
        REQUIRE(std::string(loaded[index]->name->soundName) == SOUND_NAMES[index]);
        REQUIRE(loaded[index]->sound == &sounds[index]);
    }

    // Four records of 4-byte nested selector + name; nothing else consumes.
    std::size_t expected = VEHICLE_WIRE_SIZE;
    for (const auto* name : SOUND_NAMES)
        expected += 4u + std::strlen(name) + 1u;
    REQUIRE(expected == VEHICLE_WIRE_SIZE + 58u);

    REQUIRE(info->m_dependencies.size() == 4u);
    REQUIRE(info->m_indirect_asset_references.size() == 4u);
    for (std::size_t index = 0u; index < 4u; ++index)
        REQUIRE(info->m_indirect_asset_references[index] == IndirectAssetReference(ASSET_TYPE_SOUND, SOUND_NAMES[index]));

    RequireSuccessorAt(context, expected);
}

TEST_CASE("IW5 Xenon Vehicle sound selectors follow the TU24 union rule", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t NAME_SELECTOR = 0x30200001u; // VIRTUAL + 0x200000

    SECTION("null selector resolves null and consumes no stream bytes")
    {
        auto bytes = Record(NAME_SELECTOR);
        bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

        VehicleContext context(bytes);
        context.SeedVirtual(0x200000u, "vehs/null_sound");
        Loader_Vehicle loader(context.zone, *context.stream, context.load);
        auto* vehicle = Following();
        const auto* info = loader.Load(&vehicle);

        REQUIRE(info != nullptr);
        REQUIRE(vehicle->turretSpinSnd.name == nullptr);
        REQUIRE(vehicle->turretSpinSnd.sound == nullptr);
        REQUIRE(info->m_dependencies.empty());
        REQUIRE(info->m_indirect_asset_references.empty());
        RequireSuccessorAt(context, VEHICLE_WIRE_SIZE);
    }

    SECTION("FOLLOWING reads one nested selector and the inline XString")
    {
        auto bytes = Record(NAME_SELECTOR);
        Be32(bytes, offsetof(VehicleWire, turretSpinSnd), 0xFFFFFFFFu);
        AppendFollowingSound(bytes, "spin");
        bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

        VehicleContext context(bytes);
        context.SeedVirtual(0x200000u, "vehs/following_sound");
        Sound sound{};
        context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, "spin", &sound, {}, {}, {});

        Loader_Vehicle loader(context.zone, *context.stream, context.load);
        auto* vehicle = Following();
        const auto* info = loader.Load(&vehicle);

        REQUIRE(info != nullptr);
        REQUIRE(vehicle->turretSpinSnd.name != nullptr);
        REQUIRE(vehicle->turretSpinSnd.name->soundName != nullptr);
        REQUIRE(std::string(vehicle->turretSpinSnd.name->soundName) == "spin");
        REQUIRE(vehicle->turretSpinSnd.sound == &sound);
        REQUIRE(info->m_dependencies.size() == 1u);
        REQUIRE(info->m_indirect_asset_references.size() == 1u);
        REQUIRE(info->m_indirect_asset_references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "spin"));
        RequireSuccessorAt(context, VEHICLE_WIRE_SIZE + 4u + std::strlen("spin") + 1u);
    }

    SECTION("packed selector resolves through the lookup and reads nothing")
    {
        auto bytes = Record(NAME_SELECTOR);
        Be32(bytes, offsetof(VehicleWire, turretSpinSnd), 0x30000401u); // packed -> VIRTUAL + 0x400
        bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

        VehicleContext context(bytes);
        context.SeedVirtual(0x200000u, "vehs/packed_sound");
        SoundAliasCustomName packedName{};
        packedName.soundName = "packed";
        context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
        context.stream->AddPointerLookup(&packedName, context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + 0x400u);
        context.stream->PopBlock();
        Sound sound{};
        context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, "packed", &sound, {}, {}, {});

        Loader_Vehicle loader(context.zone, *context.stream, context.load);
        auto* vehicle = Following();
        const auto* info = loader.Load(&vehicle);

        REQUIRE(info != nullptr);
        REQUIRE(vehicle->turretSpinSnd.name == &packedName);
        REQUIRE(vehicle->turretSpinSnd.sound == &sound);
        REQUIRE(info->m_dependencies.size() == 1u);
        REQUIRE(info->m_indirect_asset_references.size() == 1u);
        REQUIRE(info->m_indirect_asset_references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "packed"));
        RequireSuccessorAt(context, VEHICLE_WIRE_SIZE);
    }

    SECTION("INSERT selector is packed and consumes no stream bytes")
    {
        auto bytes = Record(NAME_SELECTOR);
        Be32(bytes, offsetof(VehicleWire, turretSpinSnd), 0xFFFFFFFEu);
        bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

        VehicleContext context(bytes);
        context.SeedVirtual(0x200000u, "vehs/insert_sound");
        Loader_Vehicle loader(context.zone, *context.stream, context.load);
        auto* vehicle = Following();

        REQUIRE_THROWS_AS(loader.Load(&vehicle), InvalidOffsetBlockException);
        REQUIRE(context.source.position == VEHICLE_WIRE_SIZE);
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        RequireSuccessorIntact(context);
    }
}

TEST_CASE("IW5 Xenon Vehicle keeps the TEMP sound slot out of the VIRTUAL nested registration", "[iw5][xbox][parser]")
{
    // The outer slot lives in the TEMP root while the helper runs with VIRTUAL
    // current. The parent must not register the TEMP slot; the helper registers
    // only the nested record it allocates in VIRTUAL. A second packed selector
    // in the same TEMP root therefore has to resolve that VIRTUAL registration.
    constexpr std::uint32_t NAME_SELECTOR = 0x30200001u; // VIRTUAL + 0x200000
    auto bytes = Record(NAME_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, turretSpinSnd), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, turretStopSnd), 0x30000001u); // packed -> VIRTUAL + 0
    AppendFollowingSound(bytes, "tank_idle");
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    context.SeedVirtual(0x200000u, "vehs/temp_slot");
    Sound sound{};
    context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, "tank_idle", &sound, {}, {}, {});

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(vehicle->turretSpinSnd.name != nullptr);
    REQUIRE(vehicle->turretStopSnd.name == vehicle->turretSpinSnd.name);
    REQUIRE(std::string(vehicle->turretStopSnd.name->soundName) == "tank_idle");
    REQUIRE(vehicle->turretStopSnd.sound == &sound);

    // Two slots resolved the same nested record: one dependency, one reference.
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_indirect_asset_references.size() == 1u);
    REQUIRE(info->m_indirect_asset_references[0] == IndirectAssetReference(ASSET_TYPE_SOUND, "tank_idle"));

    RequireSuccessorAt(context, VEHICLE_WIRE_SIZE + 4u + std::strlen("tank_idle") + 1u);
}

TEST_CASE("IW5 Xenon Vehicle preserves all six zone-local ScriptString IDs and metadata order", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t NAME_SELECTOR = 0x30200001u; // VIRTUAL + 0x200000

    struct ScriptStringCase
    {
        std::size_t offset;
        const char* field;
    };

    constexpr std::array<ScriptStringCase, 6u> CASES{
        {
         {0x2C8u, "trophyTags[0]"},
         {0x2CAu, "trophyTags[1]"},
         {0x2CCu, "trophyTags[2]"},
         {0x2CEu, "trophyTags[3]"},
         {0x304u, "audioOriginTag"},
         {0x31Cu, "audioOriginTagAlt"},
         }
    };

    constexpr std::array<std::uint16_t, 6u> IDS{0u, 1u, 2u, 3u, 4u, 6u};
    constexpr std::array<scr_string_t, 6u> EXPECTED_IDS{0u, 1u, 2u, 3u, 4u, 6u};
    auto bytes = Record(NAME_SELECTOR);
    for (std::size_t index = 0u; index < CASES.size(); ++index)
        Be16(bytes, CASES[index].offset, IDS[index]);
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    for (std::size_t index = 1u; index <= 6u; ++index)
        context.zone.m_script_strings.AddScriptString("vehicle_script_" + std::to_string(index));
    REQUIRE(context.zone.m_script_strings.Count() == 7u);
    context.SeedVirtual(0x200000u, "vehs/script_string");

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(vehicle->trophyTags[0] == IDS[0]);
    REQUIRE(vehicle->trophyTags[1] == IDS[1]);
    REQUIRE(vehicle->trophyTags[2] == IDS[2]);
    REQUIRE(vehicle->trophyTags[3] == IDS[3]);
    REQUIRE(vehicle->audioOriginTag == IDS[4]);
    REQUIRE(vehicle->audioOriginTagAlt == IDS[5]); // Count - 1 is valid.
    REQUIRE(info->m_used_script_strings == std::vector<scr_string_t>(EXPECTED_IDS.begin(), EXPECTED_IDS.end()));
    REQUIRE(context.source.position == VEHICLE_WIRE_SIZE);
    RequireSuccessorIntact(context);
}

TEST_CASE("IW5 Xenon Vehicle rejects a ScriptString equal to Count at every machine field", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t NAME_SELECTOR = 0x30200001u; // VIRTUAL + 0x200000

    struct ScriptStringCase
    {
        std::size_t offset;
        const char* field;
    };

    constexpr std::array<ScriptStringCase, 6u> CASES{
        {
         {0x2C8u, "trophyTags[0]"},
         {0x2CAu, "trophyTags[1]"},
         {0x2CCu, "trophyTags[2]"},
         {0x2CEu, "trophyTags[3]"},
         {0x304u, "audioOriginTag"},
         {0x31Cu, "audioOriginTagAlt"},
         }
    };

    for (const auto& entry : CASES)
    {
        INFO("offset=" << entry.offset);
        auto bytes = Record(NAME_SELECTOR);
        bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

        VehicleContext context(bytes);
        context.SeedVirtual(0x200000u, "vehs/script_string_oob");
        const auto invalidIndex = context.zone.m_script_strings.Count();
        REQUIRE(invalidIndex == 1u); // The default table contains only its null entry.
        Be16(context.source.data, entry.offset, static_cast<std::uint16_t>(invalidIndex));

        Loader_Vehicle loader(context.zone, *context.stream, context.load);
        auto* vehicle = Following();
        try
        {
            loader.Load(&vehicle);
            FAIL("out-of-range ScriptString was accepted");
        }
        catch (InvalidAssetLengthException& error)
        {
            REQUIRE(context.source.position == VEHICLE_WIRE_SIZE);
            REQUIRE(error.DetailedMessage() == "Asset type 42 has invalid " + std::string(entry.field) + " 1.");
        }
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
        RequireSuccessorIntact(context);
    }
}

TEST_CASE("IW5 Xenon Vehicle loads an INSERT weapon child and preserves exact consumption", "[iw5][xbox][parser]")
{
    // Keep the packed name clear of the virtual region the inline weapon child
    // allocates (the INSERT alias slot, its internal name and definition body).
    constexpr std::uint32_t NAME_SELECTOR = 0x30200001u; // VIRTUAL + 0x200000
    auto bytes = Record(NAME_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, turretWeapon), 0xFFFFFFFEu);
    const auto weapon = MinimalWeapon("vehicles/turret");
    bytes.insert(bytes.end(), weapon.begin(), weapon.end());
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    context.SeedVirtual(0x200000u, "vehs/insert_weapon");

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(info->Asset() == vehicle);
    REQUIRE(std::string(vehicle->name) == "vehs/insert_weapon");
    REQUIRE(vehicle->turretWeapon != nullptr);
    REQUIRE(std::string(vehicle->turretWeapon->szInternalName) == "vehicles/turret");

    // The child loader owns the INSERT alias slot and records the weapon
    // dependency; the Vehicle root slot itself is never registered.
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0]->m_type == ASSET_TYPE_WEAPON);
    REQUIRE(info->m_dependencies[0]->m_ptr == static_cast<void*>(vehicle->turretWeapon));
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "vehicles/turret") == info->m_dependencies[0]);

    // Exactly the 0x3FC root plus the inline weapon bytes were consumed.
    RequireSuccessorAt(context, VEHICLE_WIRE_SIZE + weapon.size());
}

TEST_CASE("IW5 Xenon Vehicle interleaves physPreset XStrings and child in machine order", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t NAME_SELECTOR = 0x30000101u; // VIRTUAL + 0x100
    auto bytes = Record(NAME_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, physPresetName), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, physPreset), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, accelGraphName), 0xFFFFFFFFu);
    AppendName(bytes, "preset_name");
    const auto preset = MinimalPhysPreset("phys_inline");
    bytes.insert(bytes.end(), preset.begin(), preset.end());
    AppendName(bytes, "accel_graph");
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    // The Vehicle name is a packed pointer, so it must not sit at VIRTUAL + 0:
    // the inline PhysPreset XStrings and child name allocate there first.
    context.SeedVirtual(0x100u, "vehs/following_phys");

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(std::string(vehicle->name) == "vehs/following_phys");
    REQUIRE(vehicle->physPresetName != nullptr);
    REQUIRE(std::string(vehicle->physPresetName) == "preset_name");
    REQUIRE(vehicle->physPreset != nullptr);
    REQUIRE(std::string(vehicle->physPreset->name) == "phys_inline");
    REQUIRE(vehicle->physPreset->sndAliasPrefix == nullptr);
    REQUIRE(vehicle->accelGraphName != nullptr);
    REQUIRE(std::string(vehicle->accelGraphName) == "accel_graph");

    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0]->m_type == ASSET_TYPE_PHYSPRESET);
    REQUIRE(info->m_dependencies[0]->m_ptr == static_cast<void*>(vehicle->physPreset));

    // physPresetName string, then the inline child, then accelGraphName string.
    const auto consumed = (std::strlen("preset_name") + 1u) + preset.size() + (std::strlen("accel_graph") + 1u);
    RequireSuccessorAt(context, VEHICLE_WIRE_SIZE + consumed);
}

TEST_CASE("IW5 Xenon Vehicle routes every direct asset field and deduplicates dependencies", "[iw5][xbox][parser]")
{
    IW5::PhysPreset physStorage{};
    WeaponCompleteDef weaponStorage{};
    FxEffectDef fxStorageA{};
    FxEffectDef fxStorageB{};
    Material matStorageA{};
    Material matStorageB{};

    IW5::PhysPreset* phys = &physStorage;
    WeaponCompleteDef* weapon = &weaponStorage;
    FxEffectDef* fxA = &fxStorageA;
    FxEffectDef* fxB = &fxStorageB;
    Material* matA = &matStorageA;
    Material* matB = &matStorageB;

    constexpr std::uint32_t PHYS_SELECTOR = 0x30000401u;   // 0x400
    constexpr std::uint32_t WEAPON_SELECTOR = 0x30000411u; // 0x410
    constexpr std::uint32_t FX_A_SELECTOR = 0x30000421u;   // 0x420
    constexpr std::uint32_t FX_B_SELECTOR = 0x30000431u;   // 0x430
    constexpr std::uint32_t MAT_A_SELECTOR = 0x30000441u;  // 0x440
    constexpr std::uint32_t MAT_B_SELECTOR = 0x30000451u;  // 0x450

    auto bytes = Record(0x30000001u);
    Be32(bytes, offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, physPreset), PHYS_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, turretWeapon), WEAPON_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, trophyExplodeFx), FX_A_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, trophyFlashFx), FX_B_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, compassFriendlyIcon), MAT_A_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, compassEnemyIcon), MAT_A_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, compassFriendlyAltIcon), MAT_B_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, compassEnemyAltIcon), MAT_B_SELECTOR);
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    context.SeedVirtual(0u, "vehs/routing");
    AddPackedLookup(context, &phys, PHYS_SELECTOR);
    AddPackedLookup(context, &weapon, WEAPON_SELECTOR);
    AddPackedLookup(context, &fxA, FX_A_SELECTOR);
    AddPackedLookup(context, &fxB, FX_B_SELECTOR);
    AddPackedLookup(context, &matA, MAT_A_SELECTOR);
    AddPackedLookup(context, &matB, MAT_B_SELECTOR);

    auto* physInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_PHYSPRESET, "phys_routing", &physStorage, {}, {}, {});
    auto* weaponInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_WEAPON, "weapon_routing", &weaponStorage, {}, {}, {});
    auto* fxAInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_FX, "fx_routing_a", &fxStorageA, {}, {}, {});
    auto* fxBInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_FX, "fx_routing_b", &fxStorageB, {}, {}, {});
    auto* matAInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_MATERIAL, "mat_routing_a", &matStorageA, {}, {}, {});
    auto* matBInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_MATERIAL, "mat_routing_b", &matStorageB, {}, {}, {});

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    // Each class is routed to its own loader/field.
    REQUIRE(vehicle->physPreset == &physStorage);
    REQUIRE(vehicle->turretWeapon == &weaponStorage);
    REQUIRE(vehicle->trophyExplodeFx == &fxStorageA);
    REQUIRE(vehicle->trophyFlashFx == &fxStorageB);
    REQUIRE(vehicle->compassFriendlyIcon == &matStorageA);
    REQUIRE(vehicle->compassEnemyIcon == &matStorageA);
    REQUIRE(vehicle->compassFriendlyAltIcon == &matStorageB);
    REQUIRE(vehicle->compassEnemyAltIcon == &matStorageB);

    // Two fields resolving to the same asset contribute exactly one dependency.
    REQUIRE(info->m_dependencies.size() == 6u);
    for (auto* expected : {physInfo, weaponInfo, fxAInfo, fxBInfo, matAInfo, matBInfo})
        REQUIRE(std::find(info->m_dependencies.begin(), info->m_dependencies.end(), expected) != info->m_dependencies.end());

    // Packed aliases consume no child bytes.
    RequireSuccessorAt(context, VEHICLE_WIRE_SIZE);
}

TEST_CASE("IW5 Xenon Vehicle follows machine order for an index8472-shaped record", "[iw5][xbox][parser]")
{
    // Constructed from the authenticated common_mp index 8472 root selector
    // shape (name and turretWeaponName FOLLOWING, turretWeapon FFFFFFFE, compass
    // materials, four FOLLOWING idle/engine sounds). The payloads are synthetic
    // and this is NOT the authenticated replay.
    //
    // One compass material is deliberately made FOLLOWING instead of packed so
    // the material-before-sound order is observable in the stream position:
    // packed selectors consume no bytes, so without an inline Material child the
    // exact-consumption assertion could not distinguish materials-before-sounds
    // from sounds-before-materials. It pins the consumption order: the two inline
    // name strings, then the turretWeapon INSERT record, then the inline Material
    // record, and only then the four inline sounds, even though the sounds sit
    // earlier than the material selectors in the root.
    constexpr std::uint32_t MAT_A_SELECTOR = 0x30080001u; // VIRTUAL + 0x80000
    constexpr std::uint32_t MAT_B_SELECTOR = 0x30080011u; // VIRTUAL + 0x80010
    constexpr const char* SOUND_NAMES[4] = {"idle_low", "idle_high", "engine_low", "engine_high"};

    auto bytes = Record(0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, type), 5u); // VEH_HELICOPTER
    Be32(bytes, offsetof(VehicleWire, turretWeaponName), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, turretWeapon), 0xFFFFFFFEu);
    Be32(bytes, offsetof(VehicleWire, compassFriendlyIcon), 0xFFFFFFFFu); // inline Material child
    Be32(bytes, offsetof(VehicleWire, compassEnemyIcon), MAT_A_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, compassFriendlyAltIcon), MAT_B_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, compassEnemyAltIcon), MAT_B_SELECTOR);
    Be32(bytes, offsetof(VehicleWire, idleLowSnd), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, idleHighSnd), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, engineLowSnd), 0xFFFFFFFFu);
    Be32(bytes, offsetof(VehicleWire, engineHighSnd), 0xFFFFFFFFu);

    AppendName(bytes, "cobra_mp");
    AppendName(bytes, "mp/cobra_20mm_mp");
    const auto weapon = MinimalWeapon("vehicles/cobra_turret");
    bytes.insert(bytes.end(), weapon.begin(), weapon.end());
    const auto material = MinimalMaterial("mat_inline");
    bytes.insert(bytes.end(), material.begin(), material.end());
    for (const auto* name : SOUND_NAMES)
        AppendFollowingSound(bytes, name);
    bytes.insert(bytes.end(), SUCCESSOR_PREFIX.begin(), SUCCESSOR_PREFIX.end());

    VehicleContext context(bytes);
    Material matA{};
    Material matB{};
    Material* matAPtr = &matA;
    Material* matBPtr = &matB;
    AddPackedLookup(context, &matAPtr, MAT_A_SELECTOR);
    AddPackedLookup(context, &matBPtr, MAT_B_SELECTOR);
    auto* matAInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_MATERIAL, "mat_a", &matA, {}, {}, {});
    auto* matBInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_MATERIAL, "mat_b", &matB, {}, {}, {});
    Sound sounds[4]{};
    for (std::size_t index = 0u; index < 4u; ++index)
        context.zone.m_pools.AddAsset(ASSET_TYPE_SOUND, SOUND_NAMES[index], &sounds[index], {}, {}, {});

    Loader_Vehicle loader(context.zone, *context.stream, context.load);
    auto* vehicle = Following();
    const auto* info = loader.Load(&vehicle);

    REQUIRE(info != nullptr);
    REQUIRE(vehicle->type == 5);
    REQUIRE(std::string(vehicle->name) == "cobra_mp");
    REQUIRE(std::string(vehicle->turretWeaponName) == "mp/cobra_20mm_mp");
    REQUIRE(vehicle->turretWeapon != nullptr);
    REQUIRE(std::string(vehicle->turretWeapon->szInternalName) == "vehicles/cobra_turret");
    REQUIRE(vehicle->compassFriendlyIcon != nullptr);
    REQUIRE(std::string(vehicle->compassFriendlyIcon->name) == "mat_inline");
    REQUIRE(vehicle->compassEnemyIcon == &matA);
    REQUIRE(vehicle->compassFriendlyAltIcon == &matB);
    REQUIRE(vehicle->compassEnemyAltIcon == &matB);

    const SoundAliasCustom* loaded[4] = {&vehicle->idleLowSnd, &vehicle->idleHighSnd, &vehicle->engineLowSnd, &vehicle->engineHighSnd};
    for (std::size_t index = 0u; index < 4u; ++index)
    {
        INFO("index=" << index);
        REQUIRE(loaded[index]->name != nullptr);
        REQUIRE(loaded[index]->name->soundName != nullptr);
        REQUIRE(std::string(loaded[index]->name->soundName) == SOUND_NAMES[index]);
        REQUIRE(loaded[index]->sound == &sounds[index]);
    }

    // turretWeapon + inline Material + matA + matB + four distinct sounds.
    REQUIRE(info->m_dependencies.size() == 8u);
    auto* inlineMatInfo = context.zone.m_pools.GetAsset(ASSET_TYPE_MATERIAL, "mat_inline");
    REQUIRE(inlineMatInfo != nullptr);
    REQUIRE(inlineMatInfo->m_ptr == static_cast<void*>(vehicle->compassFriendlyIcon));
    REQUIRE(std::find(info->m_dependencies.begin(), info->m_dependencies.end(), inlineMatInfo) != info->m_dependencies.end());
    REQUIRE(std::find(info->m_dependencies.begin(), info->m_dependencies.end(), matAInfo) != info->m_dependencies.end());
    REQUIRE(std::find(info->m_dependencies.begin(), info->m_dependencies.end(), matBInfo) != info->m_dependencies.end());
    int soundDependencies = 0;
    bool hasWeaponDependency = false;
    for (const auto* dependency : info->m_dependencies)
    {
        if (dependency->m_type == ASSET_TYPE_SOUND)
            ++soundDependencies;
        if (dependency->m_type == ASSET_TYPE_WEAPON && dependency->m_ptr == static_cast<void*>(vehicle->turretWeapon))
            hasWeaponDependency = true;
    }
    REQUIRE(soundDependencies == 4);
    REQUIRE(hasWeaponDependency);

    // Four sound indirect references, in machine order.
    REQUIRE(info->m_indirect_asset_references.size() == 4u);
    for (std::size_t index = 0u; index < 4u; ++index)
        REQUIRE(info->m_indirect_asset_references[index] == IndirectAssetReference(ASSET_TYPE_SOUND, SOUND_NAMES[index]));

    // name + turretWeaponName + weapon INSERT record + inline Material record +
    // four inline sounds.
    std::size_t expected = VEHICLE_WIRE_SIZE + (std::strlen("cobra_mp") + 1u) + (std::strlen("mp/cobra_20mm_mp") + 1u) + weapon.size() + material.size();
    for (const auto* name : SOUND_NAMES)
        expected += 4u + std::strlen(name) + 1u;
    RequireSuccessorAt(context, expected);
}

TEST_CASE("IW5 Xenon asset table dispatch handles Vehicle at ID 0x2A", "[iw5][xbox][parser]")
{
    auto record = Record(0xFFFFFFFFu);
    AppendName(record, "vehicles/dispatch");

    std::vector<std::uint8_t> bytes(16u, 0u);
    Be32(bytes, 8u, 1u);
    Be32(bytes, 12u, 0xFFFFFFFFu);
    const auto tableEntry = bytes.size();
    bytes.resize(tableEntry + 8u, 0u);
    Be32(bytes, tableEntry, static_cast<std::uint32_t>(ASSET_TYPE_VEHICLE));
    Be32(bytes, tableEntry + 4u, 0xFFFFFFFFu);
    bytes.insert(bytes.end(), record.begin(), record.end());

    VehicleContext context(bytes);
    ContentLoader loader(context.zone, *context.stream, context.load);
    REQUIRE_NOTHROW(loader.Load());
    REQUIRE(context.source.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 1u);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "vehicles/dispatch") != nullptr);
}
