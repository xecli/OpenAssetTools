#include "Cryptography.h"
#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/weapon/weapon_load_db.h"
#include "Loading/Exception/InvalidLookupPositionException.h"
#include "Loading/Exception/InvalidOffsetBlockException.h"
#include "Loading/Exception/InvalidOffsetBlockOffsetException.h"
#include "Loading/Exception/LoadingException.h"
#include "Loading/ILoadingStream.h"
#include "Zone/Stream/ZoneInputStream.h"
#include "Zone/XBlock.h"
#include "Zone/Zone.h"

#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::uint32_t FOLLOWING = 0xFFFFFFFFu;

    class Input final : public ILoadingStream
    {
    public:
        explicit Input(std::vector<std::uint8_t> bytes)
            : bytes(std::move(bytes))
        {
        }

        size_t Load(void* destination, size_t count) override
        {
            if (count > bytes.size() - position)
                throw std::out_of_range("weapon fixture exhausted");
            std::memcpy(destination, bytes.data() + position, count);
            position += count;
            return count;
        }

        int64_t Pos() override
        {
            return static_cast<int64_t>(position);
        }

        std::vector<std::uint8_t> bytes;
        size_t position = 0u;
    };

    struct Context
    {
        explicit Context(std::vector<std::uint8_t> bytes)
            : zone("weapon", 0, GameId::IW5XENON, GamePlatform::XBOX),
              input(std::move(bytes))
        {
            for (unsigned i = 0; i < MAX_XFILE_COUNT; ++i)
            {
                const auto type = i == XFILE_BLOCK_TEMP      ? XBlockType::BLOCK_TYPE_TEMP
                                  : i == XFILE_BLOCK_RUNTIME ? XBlockType::BLOCK_TYPE_RUNTIME
                                                             : XBlockType::BLOCK_TYPE_NORMAL;
                auto block = std::make_unique<XBlock>("weapon", i, type);
                const auto blockSize = i == XFILE_BLOCK_VIRTUAL ? std::max<size_t>(4u * 1024u * 1024u, input.bytes.size() + 4096u) : 131072u;
                block->Alloc(blockSize);
                blocks.push_back(block.get());
                zone.Memory().AddBlock(std::move(block));
            }
            stream = ZoneInputStream::Create(32u, XENON_OFFSET_BLOCK_BIT_COUNT, blocks, XFILE_BLOCK_VIRTUAL, input, zone.Memory(), std::nullopt);
        }

        Zone zone;
        LoadContext load;
        Input input;
        std::vector<XBlock*> blocks;
        std::unique_ptr<ZoneInputStream> stream;
    };

    struct PriorWeaponAliases
    {
        // These fields preserve the host types emitted by the loaders which
        // originally occupied the packed virtual addresses below.  The weapon
        // record only aliases these already-loaded values; it does not read or
        // mutate their payloads during this replay.
        std::array<const char*, 42u> leftHandAnims{};
        std::array<IW5::ScriptString, 24u> notetrackSoundValues{};
        std::array<IW5::ScriptString, 16u> notetrackRumbleValues{};
        std::array<float, 31u> perpendicularBounce{};
        IW5Xenon::Material killIconStorage{};
        IW5Xenon::Material* killIcon{&killIconStorage};
        IW5Xenon::FxEffectDef viewFlashStorage{};
        IW5Xenon::FxEffectDef* viewFlash{&viewFlashStorage};
        IW5Xenon::FxEffectDef worldFlashStorage{};
        IW5Xenon::FxEffectDef* worldFlash{&worldFlashStorage};
        IW5Xenon::TechniqueSet materialTechniqueStorage{};
        IW5Xenon::TechniqueSet* materialTechnique{&materialTechniqueStorage};
        IW5Xenon::XModel worldModelStorage{};
        std::array<IW5Xenon::XModel*, 16u> worldModels{};

        PriorWeaponAliases()
        {
            worldModels.fill(&worldModelStorage);
        }
    };

    void AddPackedLookup(Context& context, void* const target, const std::uint32_t selector)
    {
        REQUIRE((selector & 0xF0000000u) == 0x30000000u);
        const auto offset = static_cast<size_t>((selector - 1u) & 0x0FFFFFFFu);
        REQUIRE(offset + sizeof(void*) <= context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer_size);
        context.stream->PushBlock(XFILE_BLOCK_VIRTUAL);
        context.stream->AddPointerLookup(target, context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + offset);
        context.stream->PopBlock();
    }

    void Be32(std::vector<std::uint8_t>& bytes, size_t at, std::uint32_t value)
    {
        bytes[at] = static_cast<std::uint8_t>(value >> 24u);
        bytes[at + 1u] = static_cast<std::uint8_t>(value >> 16u);
        bytes[at + 2u] = static_cast<std::uint8_t>(value >> 8u);
        bytes[at + 3u] = static_cast<std::uint8_t>(value);
    }

    std::vector<std::uint8_t> Minimal(std::string_view name = "synthetic_weapon")
    {
        // The source body immediately follows the NUL-terminated name. The
        // loader aligns only the VIRTUAL cursor before reading that body; TU24
        // does not consume source padding here.
        std::vector<std::uint8_t> bytes(184u, 0u);
        Be32(bytes, 0u, FOLLOWING);
        Be32(bytes, 4u, FOLLOWING);
        bytes.insert(bytes.end(), name.begin(), name.end());
        bytes.push_back(0u);
        bytes.resize(bytes.size() + 1956u, 0u);
        return bytes;
    }

    WeaponCompleteDef* Following()
    {
        return reinterpret_cast<WeaponCompleteDef*>(static_cast<std::uintptr_t>(FOLLOWING));
    }

} // namespace

TEST_CASE("IW5 Xenon Weapon decodes the complete root and consumes its wire records", "[iw5][xbox][parser]")
{
    auto bytes = Minimal();
    Context context(bytes);
    auto* asset = Following();
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(std::string(asset->szInternalName) == "synthetic_weapon");
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon rejects truncation while reading a fixed root", "[iw5][xbox][parser]")
{
    auto bytes = Minimal();
    bytes.pop_back();
    Context context(bytes);
    auto* asset = Following();
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    REQUIRE_THROWS(loader.Load(&asset));
}

TEST_CASE("IW5 Xenon Weapon rejects an unresolved following array selector", "[iw5][xbox][parser]")
{
    auto bytes = Minimal();
    Be32(bytes, 184u + std::string_view("synthetic_weapon").size() + 1u + 1352u, FOLLOWING);
    Context context(bytes);
    auto* asset = Following();
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    REQUIRE_THROWS(loader.Load(&asset));
}

namespace
{
    constexpr std::uint32_t INSERT = 0xFFFFFFFEu;
    constexpr size_t COMPLETE_SIZE = 184u;
    constexpr size_t WEAPON_SIZE = 1956u;

    void Be16(std::vector<std::uint8_t>& b, const size_t at, const std::uint16_t v)
    {
        b[at] = static_cast<std::uint8_t>(v >> 8u);
        b[at + 1u] = static_cast<std::uint8_t>(v);
    }

    void BeFloat(std::vector<std::uint8_t>& b, const size_t at, const float v)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &v, sizeof(bits));
        Be32(b, at, bits);
    }

    void Push32(std::vector<std::uint8_t>& b, const std::uint32_t v)
    {
        const auto at = b.size();
        b.resize(at + 4u);
        Be32(b, at, v);
    }

    void Push16(std::vector<std::uint8_t>& b, const std::uint16_t v)
    {
        const auto at = b.size();
        b.resize(at + 2u);
        Be16(b, at, v);
    }

    void PushFloat(std::vector<std::uint8_t>& b, const float v)
    {
        const auto at = b.size();
        b.resize(at + 4u);
        BeFloat(b, at, v);
    }

    void PushString(std::vector<std::uint8_t>& b, const std::string_view s)
    {
        b.insert(b.end(), s.begin(), s.end());
        b.push_back(0u);
    }

    void PushPointers(std::vector<std::uint8_t>& b, const size_t count, const std::uint32_t value = 0u)
    {
        for (size_t i = 0u; i < count; ++i)
            Push32(b, value);
    }

    std::vector<std::uint8_t> ExpandedFixture()
    {
        std::vector<std::uint8_t> b(COMPLETE_SIZE, 0u);
        Be32(b, 0u, FOLLOWING);
        Be32(b, 4u, FOLLOWING);
        Be32(b, 8u, FOLLOWING);
        Be32(b, 12u, FOLLOWING);
        Be32(b, 16u, FOLLOWING);
        Be32(b, 20u, FOLLOWING);
        Be32(b, 24u, FOLLOWING);
        Be32(b, 28u, FOLLOWING);
        Be32(b, 32u, 1u);
        Be32(b, 36u, FOLLOWING);
        Be32(b, 40u, 1u);
        Be32(b, 44u, FOLLOWING);
        Be32(b, 48u, 1u);
        Be32(b, 52u, FOLLOWING);
        Be32(b, 56u, 1u);
        Be32(b, 60u, FOLLOWING);
        Be32(b, 64u, 1u);
        Be32(b, 68u, FOLLOWING);
        BeFloat(b, 72u, 1.25f);
        Be32(b, 76u, 101u);
        Be32(b, 84u, 303u);
        Be32(b, 88u, 9u);
        BeFloat(b, 104u, 2.5f);
        Be32(b, 116u, FOLLOWING);
        Be32(b, 120u, 606u);
        Be16(b, 168u, 1u);
        Be16(b, 170u, 1u);
        Be32(b, 172u, FOLLOWING);
        Be32(b, 176u, FOLLOWING);
        b[180u] = b[181u] = b[182u] = 1u;
        PushString(b, "expanded_weapon");

        const auto w = b.size();
        b.resize(w + WEAPON_SIZE, 0u);
        auto word = [&](const size_t at, const std::uint32_t v)
        {
            Be32(b, w + at, v);
        };
        auto real = [&](const size_t at, const float v)
        {
            BeFloat(b, w + at, v);
        };
        word(0u, FOLLOWING);
        word(12u, FOLLOWING);
        word(16u, FOLLOWING);
        word(20u, FOLLOWING);
        word(272u, FOLLOWING);
        word(276u, FOLLOWING);
        word(532u, FOLLOWING);
        word(540u, FOLLOWING);
        word(556u, FOLLOWING);
        word(1352u, FOLLOWING);
        word(1356u, FOLLOWING);
        word(1552u, FOLLOWING);
        word(1556u, FOLLOWING);
        word(1560u, FOLLOWING);
        word(1564u, FOLLOWING);
        word(1644u, FOLLOWING);
        word(1648u, FOLLOWING);
        word(1680u, FOLLOWING);
        word(1720u, FOLLOWING);
        word(1724u, FOLLOWING);
        word(1728u, FOLLOWING);
        word(1732u, FOLLOWING);
        word(1784u, FOLLOWING);
        word(40u, 11u);
        word(44u, 12u);
        word(304u, 19u);
        word(528u, 26u);
        word(568u, 33u);
        real(1008u, .25f);
        Be16(b, w + 1568u, 1u);
        Be16(b, w + 1570u, 1u);
        PushString(b, "overlay");
        PushPointers(b, 42u, 0u);
        Be32(b, b.size() - 168u, FOLLOWING);
        PushString(b, "right0");
        PushPointers(b, 42u, 0u);
        Be32(b, b.size() - 168u, FOLLOWING);
        PushString(b, "left0");
        PushString(b, "mode");
        PushPointers(b, 31u);
        PushPointers(b, 31u);
        PushString(b, "ammo");
        PushString(b, "clip");
        PushString(b, "shared");
        for (size_t i = 0u; i < 31u; ++i)
            PushFloat(b, static_cast<float>(i) + .5f);
        for (size_t i = 0u; i < 31u; ++i)
            PushFloat(b, static_cast<float>(i) + 100.5f);
        PushString(b, "graph_ai");
        PushFloat(b, 1.f);
        PushFloat(b, 2.f);
        PushString(b, "graph_player");
        PushFloat(b, 3.f);
        PushFloat(b, 4.f);
        PushString(b, "use");
        PushString(b, "drop");
        PushString(b, "script");
        for (size_t i = 0u; i < 20u; ++i)
            PushFloat(b, static_cast<float>(i));
        PushString(b, "fire");
        PushString(b, "melee");
        const auto tracer = b.size();
        b.resize(tracer + 112u, 0u);
        Be32(b, tracer, FOLLOWING);
        Be32(b, tracer + 8u, 0x01020304u);
        BeFloat(b, tracer + 12u, 7.25f);
        for (size_t i = 0u; i < 20u; ++i)
            BeFloat(b, tracer + 32u + i * 4u, static_cast<float>(i) + .25f);
        PushString(b, "tracer");
        PushString(b, "turret");
        PushString(b, "display");
        for (size_t i = 0u; i < 32u; ++i)
            Push16(b, static_cast<std::uint16_t>(0x100u + i));
        PushPointers(b, 6u);
        PushPointers(b, 3u);
        PushPointers(b, 4u);
        PushPointers(b, 42u);
        Be32(b, b.size() - 168u, FOLLOWING);
        PushString(b, "idle");
        auto record = b.size();
        b.resize(record + 24u, 0u);
        Be16(b, record, 0x12u);
        Be32(b, record + 4u, FOLLOWING);
        Be32(b, record + 8u, FOLLOWING);
        Be32(b, record + 16u, 44u);
        PushString(b, "override");
        PushString(b, "override_alt");
        record = b.size();
        b.resize(record + 16u, 0u);
        Be32(b, record + 4u, FOLLOWING);
        Be32(b, record + 8u, FOLLOWING);
        Be32(b, record + 12u, 1u);
        Push32(b, FOLLOWING);
        PushString(b, "sound");
        Push32(b, FOLLOWING);
        PushString(b, "sound_alt");
        record = b.size();
        b.resize(record + 16u, 0u);
        Be32(b, record + 12u, 2u);
        record = b.size();
        b.resize(record + 12u, 0u);
        Be32(b, record + 4u, 66u);
        Be32(b, record + 8u, 77u);
        record = b.size();
        b.resize(record + 12u, 0u);
        Be32(b, record + 4u, FOLLOWING);
        Be32(b, record + 8u, FOLLOWING);
        for (size_t i = 0u; i < 48u; ++i)
            Push16(b, static_cast<std::uint16_t>(300u + i));
        PushString(b, "alt");
        PushFloat(b, 12.f);
        PushFloat(b, 13.f);
        PushFloat(b, 14.f);
        PushFloat(b, 15.f);
        return b;
    }
} // namespace

TEST_CASE("IW5 Xenon Weapon synthetic fixture covers BE scalars, arrays, overrides, names, tracer, and exact routing", "[iw5][xbox][parser]")
{
    const auto bytes = ExpandedFixture();
    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }
    REQUIRE(info != nullptr);
    REQUIRE(std::string(asset->szInternalName) == "expanded_weapon");
    REQUIRE(std::string(asset->szDisplayName) == "display");
    REQUIRE(asset->AdsZoomFov() == 1.25f);
    REQUIRE(asset->AdsTransInTime() == 101);
    REQUIRE(asset->ClipSize() == 303);
    REQUIRE(asset->ImpactType() == 9u);
    REQUIRE(asset->hideTags[31] == 0x11Fu);
    REQUIRE(asset->scopes != nullptr);
    REQUIRE(asset->szXAnims != nullptr);
    REQUIRE(std::string(asset->szXAnims[0]) == "idle");
    REQUIRE(asset->weapDef != nullptr);
    REQUIRE(asset->weapDef->PlayerAnimType() == 11u);
    REQUIRE(asset->weapDef->ReticleCenterSize() == 19);
    REQUIRE(asset->weapDef->Damage() == 33);
    REQUIRE(asset->weapDef->parallelBounce[30] == 30.5f);
    REQUIRE(std::string(asset->weapDef->szXAnimsRightHanded[0]) == "right0");
    REQUIRE(std::string(asset->weapDef->szXAnimsLeftHanded[0]) == "left0");
    REQUIRE(std::string(asset->weapDef->szAmmoName) == "ammo");
    REQUIRE(asset->weapDef->tracerType != nullptr);
    REQUIRE(std::string(asset->weapDef->tracerType->name) == "tracer");
    REQUIRE(asset->weapDef->tracerType->drawInterval == 0x01020304u);
    REQUIRE(asset->animOverrides[0].attachment1.fields == 0x12u);
    REQUIRE(std::string(asset->animOverrides[0].overrideAnim) == "override");
    REQUIRE(std::string(asset->soundOverrides[0].overrideSound.name->soundName) == "sound");
    REQUIRE(asset->fxOverrides[0].fxType == static_cast<std::uint32_t>(IW5::FXTYPE_WORLD_FLASH));
    REQUIRE(asset->reloadOverrides[0].reloadStartAddTime == 77);
    REQUIRE(asset->notetrackOverrides[0].notetrackSoundMapKeys[0] == 300u);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
}

TEST_CASE("IW5 Xenon Weapon records the sounds and animations it names as indirect references", "[iw5][xbox][parser]")
{
    const auto bytes = ExpandedFixture();
    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    const auto* info = loader.Load(&asset);
    REQUIRE(info != nullptr);

    const auto& references = info->m_indirect_asset_references;
    const auto has = [&references](const asset_type_t type, const char* name)
    {
        return std::find(references.begin(), references.end(), IndirectAssetReference(type, name)) != references.end();
    };
    CHECK(has(ASSET_TYPE_SOUND, "sound"));
    CHECK(has(ASSET_TYPE_XANIMPARTS, "idle"));
    CHECK(has(ASSET_TYPE_XANIMPARTS, "right0"));
    CHECK(has(ASSET_TYPE_XANIMPARTS, "left0"));
    CHECK(has(ASSET_TYPE_XANIMPARTS, "override"));
    // Each name is recorded once.
    CHECK(std::count(references.begin(), references.end(), IndirectAssetReference(ASSET_TYPE_SOUND, "sound")) == 1);
}

TEST_CASE("IW5 Xenon Weapon synthetic fixture preserves null, direct alias, FOLLOWING, and INSERT selectors", "[iw5][xbox][parser]")
{
    Context nullContext({});
    auto* nullAsset = static_cast<WeaponCompleteDef*>(nullptr);
    Loader_Weapon nullLoader(nullContext.zone, *nullContext.stream, nullContext.load);
    REQUIRE(nullLoader.Load(&nullAsset) == nullptr);
    REQUIRE(nullContext.input.position == 0u);
    Context context(Minimal("aliasable_weapon"));
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* inserted = reinterpret_cast<WeaponCompleteDef*>(static_cast<std::uintptr_t>(INSERT));
    const auto* first = loader.Load(&inserted);
    REQUIRE(first != nullptr);
    const auto consumed = context.input.position;
    auto* direct = reinterpret_cast<WeaponCompleteDef*>(static_cast<std::uintptr_t>(0x30000001u));
    REQUIRE(loader.Load(&direct) == first);
    REQUIRE(direct == inserted);
    REQUIRE(context.input.position == consumed);
}

TEST_CASE("IW5 Xenon Weapon rejects every compact-fixture truncation without pool registration", "[iw5][xbox][parser]")
{
    const auto complete = Minimal();
    for (size_t cut = 0u; cut < complete.size(); ++cut)
    {
        INFO(cut);
        Context context(std::vector<std::uint8_t>(complete.begin(), complete.begin() + cut));
        auto* asset = Following();
        Loader_Weapon loader(context.zone, *context.stream, context.load);
        REQUIRE_THROWS(loader.Load(&asset));
        REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
    }
}

TEST_CASE("IW5 Xenon Weapon rejects malformed selectors and overflowing override counts", "[iw5][xbox][parser]")
{
    auto bad = Minimal();
    Be32(bad, 4u, 0x70000001u);
    Context badContext(bad);
    auto* badAsset = Following();
    Loader_Weapon badLoader(badContext.zone, *badContext.stream, badContext.load);
    REQUIRE_THROWS(badLoader.Load(&badAsset));
    REQUIRE(badContext.zone.m_pools.GetTotalAssetCount() == 0u);
    auto overflow = Minimal();
    Be32(overflow, 32u, std::numeric_limits<std::uint32_t>::max());
    Be32(overflow, 36u, FOLLOWING);
    Context overflowContext(overflow);
    auto* overflowAsset = Following();
    Loader_Weapon overflowLoader(overflowContext.zone, *overflowContext.stream, overflowContext.load);
    REQUIRE_THROWS(overflowLoader.Load(&overflowAsset));
    REQUIRE(overflowContext.zone.m_pools.GetTotalAssetCount() == 0u);
}

namespace
{
    constexpr std::size_t GUN_XMODEL_OFFSET = 4u;
    constexpr std::size_t WORLD_MODEL_OFFSET = 480u;

    std::size_t Align4(const std::size_t value)
    {
        return (value + 3u) & ~static_cast<std::size_t>(3u);
    }

    // VIRTUAL offset at which LoadModelArray reads gunXModel: the name, the
    // FOLLOWING WeaponDef's 4-byte-aligned body, then the array's own 4-byte
    // alignment. The 1956-byte body size is a multiple of four, so aligning
    // name + body gives the same result as aligning name before body.
    std::size_t GunArrayVirtualOffset(const std::string_view name)
    {
        return Align4(name.size() + 1u + WEAPON_SIZE);
    }

    // selector-1 decodes to block 3 (VIRTUAL), offset.
    std::uint32_t VirtualSelector(const std::size_t blockOffset)
    {
        return 0x30000000u + static_cast<std::uint32_t>(blockOffset) + 1u;
    }

    std::vector<std::uint8_t> ModelArrayFixture(const std::string_view name,
                                                const std::uint32_t gunXModel,
                                                const std::uint32_t worldModel,
                                                const std::vector<std::uint32_t>& elements)
    {
        std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
        Be32(bytes, 0u, FOLLOWING);
        Be32(bytes, 4u, FOLLOWING);
        PushString(bytes, name);
        // Keep serialized bytes contiguous; the loader's FOLLOWING-only
        // VIRTUAL alignment changes pointer keys, not the source position.
        const auto weaponBase = bytes.size();
        bytes.resize(weaponBase + WEAPON_SIZE, 0u);
        Be32(bytes, weaponBase + GUN_XMODEL_OFFSET, gunXModel);
        Be32(bytes, weaponBase + WORLD_MODEL_OFFSET, worldModel);
        for (const auto element : elements)
            Push32(bytes, element);
        return bytes;
    }

    void AppendReticleWeapon(std::vector<std::uint8_t>& bytes,
                             const std::string_view name,
                             const std::uint32_t weaponDefSelector,
                             const std::uint32_t reticleSelector)
    {
        const auto root = bytes.size();
        bytes.resize(root + COMPLETE_SIZE, 0u);
        Be32(bytes, root, FOLLOWING);
        Be32(bytes, root + 4u, weaponDefSelector);
        PushString(bytes, name);
        const auto body = bytes.size();
        bytes.resize(body + WEAPON_SIZE, 0u);
        Be32(bytes, body + 296u, reticleSelector);
    }

    void AppendFollowingReticleMaterial(std::vector<std::uint8_t>& bytes, const std::string_view name)
    {
        std::vector<std::uint8_t> material(88u, 0u);
        Be32(material, 0u, FOLLOWING);
        bytes.insert(bytes.end(), material.begin(), material.end());
        PushString(bytes, name);
    }
} // namespace

TEST_CASE("IW5 Xenon Weapon aligns a FOLLOWING WeaponDef by two bytes and registers reticleCenter at the aligned offset", "[iw5][xbox][parser]")
{
    constexpr std::string_view name = "align_two";
    REQUIRE((name.size() + 1u) % 4u == 2u);
    std::vector<std::uint8_t> bytes;
    AppendReticleWeapon(bytes, name, FOLLOWING, 0u);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->weapDef != nullptr);
    REQUIRE(asset->weapDef->reticleCenter == nullptr);

    const auto alignedBody = Align4(name.size() + 1u);
    REQUIRE(alignedBody == 12u);
    const auto alignedSelector = VirtualSelector(alignedBody + 296u);
    const auto unalignedSelector = VirtualSelector(name.size() + 1u + 296u);
    REQUIRE(context.stream->ConvertOffsetToAliasLookup(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(alignedSelector))) == nullptr);
    REQUIRE_THROWS_AS(context.stream->ConvertOffsetToAliasLookup(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(unalignedSelector))),
                      InvalidOffsetBlockOffsetException);
    // VIRTUAL alignment advances the block cursor only; it does not consume source padding.
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon aligned FOLLOWING reticleCenter resolves exact packed cross-record reuse without extra reads", "[iw5][xbox][parser]")
{
    constexpr std::string_view ownerName = "align_two";
    constexpr std::string_view materialName = "crosshair";
    constexpr std::string_view reuserName = "reuse";
    const auto ownerBodyOffset = Align4(ownerName.size() + 1u);
    const auto ownerReticleField = ownerBodyOffset + 296u;
    const auto ownerReticleSelector = VirtualSelector(ownerReticleField);

    std::vector<std::uint8_t> bytes;
    AppendReticleWeapon(bytes, ownerName, FOLLOWING, FOLLOWING);
    AppendFollowingReticleMaterial(bytes, materialName);
    const auto reuserRecordStart = bytes.size();
    AppendReticleWeapon(bytes, reuserName, FOLLOWING, ownerReticleSelector);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* owner = Following();
    REQUIRE(loader.Load(&owner) != nullptr);
    REQUIRE(owner->weapDef->reticleCenter != nullptr);
    REQUIRE(std::string(owner->weapDef->reticleCenter->name) == materialName);
    REQUIRE(context.input.position == reuserRecordStart);
    REQUIRE(context.stream->ConvertOffsetToAliasLookup(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(ownerReticleSelector)))
            == owner->weapDef->reticleCenter);

    auto* reuser = Following();
    REQUIRE(loader.Load(&reuser) != nullptr);
    REQUIRE(reuser->weapDef->reticleCenter == owner->weapDef->reticleCenter);
    // The packed Material reuser resolves from the registered alias slot and reads no inline payload.
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon WeaponDef INSERT preserves the unaligned VIRTUAL body cursor", "[iw5][xbox][parser]")
{
    constexpr std::string_view name = "align_two";
    std::vector<std::uint8_t> bytes;
    AppendReticleWeapon(bytes, name, INSERT, 0u);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->weapDef != nullptr);

    const auto insertFieldSelector = VirtualSelector(name.size() + 1u + 296u);
    const auto followingAlignedFieldSelector = VirtualSelector(Align4(name.size() + 1u) + 296u);
    REQUIRE(context.stream->ConvertOffsetToAliasLookup(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(insertFieldSelector))) == nullptr);
    REQUIRE_THROWS_AS(context.stream->ConvertOffsetToAliasLookup(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(followingAlignedFieldSelector))),
                      InvalidOffsetBlockOffsetException);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon registers the FOLLOWING gunXModel array base for a later packed worldModel", "[iw5][xbox][parser]")
{
    // Mirrors the authenticated failure shape of common_mp table index 8472
    // (cobra_20mm_mp): gunXModel is FOLLOWING with 16 null elements, then
    // worldModel is the packed selector that points back at the gunXModel
    // array base. The 10-character name leaves the pre-array cursor at 1 mod 4
    // (offset 1967) so the machine's 4-byte alignment is exercised: the array
    // base must land at 1968, exactly where the packed selector points.
    const std::string_view name = "self_share";
    const auto arrayOffset = GunArrayVirtualOffset(name);
    REQUIRE(arrayOffset == 1968u);
    const auto selector = VirtualSelector(arrayOffset);
    auto bytes = ModelArrayFixture(name, FOLLOWING, selector, std::vector<std::uint32_t>(16u, 0u));

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }

    REQUIRE(info != nullptr);
    REQUIRE(asset->weapDef != nullptr);
    REQUIRE(asset->weapDef->gunXModel != nullptr);
    // Identity: the packed pointer is the exact host array the FOLLOWING
    // definition registered, not a raw in-block fallback address.
    REQUIRE(asset->weapDef->worldModel == asset->weapDef->gunXModel);
    for (std::size_t i = 0u; i < 16u; ++i)
        REQUIRE(asset->weapDef->worldModel[i] == nullptr);
    // Exactly the root, name and 1956-byte WeaponDef plus the 64 array bytes.
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon resolves FOLLOWING XModel array elements and dedups their dependency", "[iw5][xbox][parser]")
{
    const std::string_view name = "dedup_weapon";
    auto bytes = ModelArrayFixture(name,
                                   FOLLOWING,
                                   0u,
                                   []
                                   {
                                       std::vector<std::uint32_t> elements(16u, 0u);
                                       elements[0] = 0x30000101u; // block 3, offset 0x100: an earlier XModel* slot
                                       elements[5] = elements[0];
                                       return elements;
                                   }());

    Context context(bytes);
    IW5Xenon::XModel modelStorage{};
    auto* modelSlot = &modelStorage;
    auto* modelInfo = context.zone.m_pools.AddAsset(ASSET_TYPE_XMODEL, "prior_model", &modelStorage, {}, {}, {});
    AddPackedLookup(context, &modelSlot, 0x30000101u);

    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }

    REQUIRE(info != nullptr);
    REQUIRE(asset->weapDef->gunXModel != nullptr);
    REQUIRE(asset->weapDef->gunXModel[0] == &modelStorage);
    REQUIRE(asset->weapDef->gunXModel[5] == &modelStorage);
    REQUIRE(asset->weapDef->gunXModel[1] == nullptr);
    REQUIRE(asset->weapDef->gunXModel[15] == nullptr);
    // Both elements canonicalise to one XModel dependency.
    REQUIRE(info->m_dependencies.size() == 1u);
    REQUIRE(info->m_dependencies[0] == modelInfo);
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon loads FOLLOWING and INSERT XModel array elements", "[iw5][xbox][parser]")
{
    const std::string_view weaponName = "inline_models";
    std::vector<std::uint32_t> elements(16u, 0u);
    elements[0] = FOLLOWING;
    elements[1] = 0xFFFFFFFEu;
    const auto arrayOffset = GunArrayVirtualOffset(weaponName);
    constexpr std::size_t ARRAY_BYTES = 16u * sizeof(std::uint32_t);
    constexpr std::string_view FIRST_MODEL_NAME = "following_model";
    REQUIRE(FIRST_MODEL_NAME.size() + 1u == 16u);
    const auto insertAliasOffset = arrayOffset + ARRAY_BYTES + FIRST_MODEL_NAME.size() + 1u;
    REQUIRE(insertAliasOffset % alignof(std::uint32_t) == 0u);
    elements[2] = VirtualSelector(insertAliasOffset);
    auto bytes = ModelArrayFixture(weaponName, FOLLOWING, 0u, elements);

    const auto appendModel = [&bytes](const std::string_view modelName)
    {
        std::vector<std::uint8_t> model(292u, 0u);
        Be32(model, 0u, FOLLOWING);
        bytes.insert(bytes.end(), model.begin(), model.end());
        bytes.insert(bytes.end(), modelName.begin(), modelName.end());
        bytes.push_back(0u);
    };
    appendModel(FIRST_MODEL_NAME);
    appendModel("insert_model");

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }

    REQUIRE(info != nullptr);
    REQUIRE(asset->weapDef != nullptr);
    REQUIRE(asset->weapDef->gunXModel != nullptr);
    REQUIRE(asset->weapDef->gunXModel[0] != nullptr);
    REQUIRE(asset->weapDef->gunXModel[1] != nullptr);
    REQUIRE(asset->weapDef->gunXModel[2] == asset->weapDef->gunXModel[1]);
    REQUIRE(std::string(asset->weapDef->gunXModel[0]->name) == "following_model");
    REQUIRE(std::string(asset->weapDef->gunXModel[1]->name) == "insert_model");
    // FOLLOWING and INSERT materialize two XModel assets. The third packed
    // element resolves the alias reserved by the second (INSERT) element.
    REQUIRE(info->m_dependencies.size() == 2u);
    REQUIRE(info->m_dependencies[0]->m_type == ASSET_TYPE_XMODEL);
    REQUIRE(info->m_dependencies[1]->m_type == ASSET_TYPE_XMODEL);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_XMODEL, "following_model") == info->m_dependencies[0]);
    REQUIRE(context.zone.m_pools.GetAsset(ASSET_TYPE_XMODEL, "insert_model") == info->m_dependencies[1]);
    // Includes the WeaponCompleteDef, aligned 16-entry array, and both inline
    // XModel roots and names. The insert reservation changes no source bytes.
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon resolves a packed XModel array by direct block address without reading or registering", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t PACKED = 0x30000209u; // block 3, offset 0x208, never registered
    auto bytes = ModelArrayFixture("packed_direct", 0u, PACKED, {});

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }

    REQUIRE(info != nullptr);
    REQUIRE(asset->weapDef->worldModel == reinterpret_cast<XModel**>(context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + 0x208u));
    // The packed pointer consumes no bytes and registers nothing: the older
    // alias-lookup-only branch would have thrown InvalidLookupPositionException.
    REQUIRE(context.input.position == bytes.size());
    REQUIRE_FALSE(context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(PACKED))).m_valid);
}

TEST_CASE("IW5 Xenon Weapon treats the 0xFFFFFFFE XModel array selector as an invalid packed target", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t ARRAY_INSERT = 0xFFFFFFFEu;
    auto bytes = ModelArrayFixture("insert_packed", 0u, ARRAY_INSERT, {});

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    // The machine has no INSERT branch for the array pointer; -2 decodes to
    // block 0xF and fails closed. No bytes are read past the WeaponDef.
    REQUIRE_THROWS_AS(loader.Load(&asset), InvalidOffsetBlockException);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

namespace
{
    std::size_t Align2(const std::size_t value)
    {
        return (value + 1u) & ~static_cast<std::size_t>(1u);
    }

    // Two back-to-back records with no inline WeaponDefs: the first defines
    // hideTags with FOLLOWING, the second reuses it through the packed selector.
    // Omitting the WeaponDefs keeps the script-string accounting exact: the owner
    // collects only its 32 hideTags values and the reuser collects none.
    std::vector<std::uint8_t> HideTagsReuseFixture()
    {
        constexpr std::string_view NAME_OWNER = "hide_owner";
        constexpr std::string_view NAME_REUSER = "hide_reuser";

        std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
        Be32(bytes, 0u, FOLLOWING);
        Be32(bytes, 12u, FOLLOWING);
        PushString(bytes, NAME_OWNER);
        const auto tagsBase = Align2(NAME_OWNER.size() + 1u);
        REQUIRE(tagsBase == 12u);
        for (std::size_t i = 0u; i < 32u; ++i)
            Push16(bytes, static_cast<std::uint16_t>(0x100u + i));

        const auto second = bytes.size();
        bytes.resize(second + COMPLETE_SIZE, 0u);
        Be32(bytes, second + 0u, FOLLOWING);
        Be32(bytes, second + 12u, VirtualSelector(tagsBase));
        PushString(bytes, NAME_REUSER);
        return bytes;
    }

    // A FOLLOWING hideTags that lands on an odd VIRTUAL offset: the inline
    // WeaponDef body is followed by a 3-byte overlay string, so the machine's
    // 2-byte alignment has to move the array base from 1971 to 1972.
    std::vector<std::uint8_t> HideTagsAlignmentFixture()
    {
        constexpr std::string_view NAME = "hide_align1";
        REQUIRE(NAME.size() + 1u == 12u);

        std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
        Be32(bytes, 0u, FOLLOWING);
        Be32(bytes, 4u, FOLLOWING);
        Be32(bytes, 12u, FOLLOWING);
        PushString(bytes, NAME);
        const auto weaponBase = bytes.size();
        REQUIRE(weaponBase == 196u);
        bytes.resize(weaponBase + WEAPON_SIZE, 0u);
        Be32(bytes, weaponBase, FOLLOWING); // szOverlayName, read after the body
        PushString(bytes, "ab");
        for (std::size_t i = 0u; i < 32u; ++i)
            Push16(bytes, static_cast<std::uint16_t>(0x200u + i));
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Xenon Weapon registers a FOLLOWING hideTags base and reuses it from a later record", "[iw5][xbox][parser]")
{
    constexpr std::string_view NAME_OWNER = "hide_owner";
    constexpr std::string_view NAME_REUSER = "hide_reuser";
    const auto tagsBase = Align2(NAME_OWNER.size() + 1u);
    REQUIRE(tagsBase == 12u);
    auto bytes = HideTagsReuseFixture();

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);

    auto* owner = Following();
    auto* ownerInfo = loader.Load(&owner);
    REQUIRE(ownerInfo != nullptr);
    REQUIRE(owner->hideTags != nullptr);
    for (std::size_t i = 0u; i < 32u; ++i)
        REQUIRE(owner->hideTags[i] == static_cast<IW5::ScriptString>(0x100u + i));
    // The FOLLOWING definition collected exactly its own 32 script strings.
    REQUIRE(ownerInfo->m_used_script_strings.size() == 32u);
    for (std::size_t i = 0u; i < 32u; ++i)
        REQUIRE(ownerInfo->m_used_script_strings[i] == static_cast<scr_string_t>(0x100u + i));
    // The registered base is the exact key the packed selector decodes to.
    REQUIRE(static_cast<IW5::ScriptString*>(
                context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(tagsBase)))).Expect())
            == owner->hideTags);

    auto* reuser = Following();
    auto* reuserInfo = loader.Load(&reuser);
    REQUIRE(reuserInfo != nullptr);
    // Identity: the packed reuse is the exact host array, not a copy or a raw
    // in-block fallback. It consumes no bytes and re-collects no script strings.
    REQUIRE(reuser->hideTags == owner->hideTags);
    for (std::size_t i = 0u; i < 32u; ++i)
        REQUIRE(reuser->hideTags[i] == owner->hideTags[i]);
    REQUIRE(reuserInfo->m_used_script_strings.empty());
    REQUIRE(std::string(reuser->szInternalName) == NAME_REUSER);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 2u);
}

TEST_CASE("IW5 Xenon Weapon aligns a FOLLOWING hideTags base to two bytes before registering it", "[iw5][xbox][parser]")
{
    auto bytes = HideTagsAlignmentFixture();
    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }

    REQUIRE(info != nullptr);
    REQUIRE(asset->hideTags != nullptr);
    // The pre-hideTags VIRTUAL cursor is odd (1971), so the machine aligns the
    // array base to 1972 and registers exactly that key.
    REQUIRE(static_cast<IW5::ScriptString*>(
                context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(1972u)))).Expect())
            == asset->hideTags);
    REQUIRE_FALSE(context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(1971u)))).m_valid);
    for (std::size_t i = 0u; i < 32u; ++i)
        REQUIRE(asset->hideTags[i] == static_cast<IW5::ScriptString>(0x200u + i));
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon fails closed on a packed hideTags without a registered definer", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t PACKED = 0x30000301u; // block 3, offset 0x300: never registered
    auto bytes = Minimal();
    Be32(bytes, 12u, PACKED);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE_THROWS_AS(loader.Load(&asset), InvalidLookupPositionException);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon Weapon treats the 0xFFFFFFFE hideTags selector as an invalid packed target", "[iw5][xbox][parser]")
{
    auto bytes = Minimal();
    Be32(bytes, 12u, INSERT);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    // The machine has no INSERT branch for hideTags: -2 falls through to the
    // packed path, decodes to block 0xF and fails closed without consuming bytes.
    REQUIRE_THROWS_AS(loader.Load(&asset), InvalidOffsetBlockException);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

namespace
{
    constexpr std::size_t ALIAS_BOUNCE_SOUND_FIELD = 272u;
    constexpr std::size_t ALIAS_ROLLING_SOUND_FIELD = 276u;
    constexpr std::size_t ALIAS_MODE_NAME_FIELD = 20u;
    constexpr std::size_t ALIAS_SURFACE_COUNT = 31u;

    // VIRTUAL offset of a FOLLOWING WeaponSoundAlias array base: the internal
    // name, the four-byte-aligned inline WeaponDef body, the inline szModeName
    // XString, and then the machine's four-byte alignment of the array.
    std::size_t AliasArrayVirtualBase(const std::string_view name, const std::size_t modeNameLength)
    {
        return Align4(Align4(name.size() + 1u) + WEAPON_SIZE + modeNameLength);
    }

    // One weapon record with an inline FOLLOWING WeaponDef. The three-byte
    // szModeName XString leaves the VIRTUAL cursor at 3 mod 4 before the alias
    // array; the FOLLOWING array's 31 selector words follow it in the stream.
    std::vector<std::uint8_t>
        BounceSoundFixture(const std::string_view name, const std::uint32_t bounceSound, const std::uint32_t rollingSound, const std::string_view modeName)
    {
        std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
        Be32(bytes, 0u, FOLLOWING);
        Be32(bytes, 4u, FOLLOWING);
        PushString(bytes, name);
        const auto weaponBase = bytes.size();
        bytes.resize(weaponBase + WEAPON_SIZE, 0u);
        Be32(bytes, weaponBase + ALIAS_MODE_NAME_FIELD, modeName.empty() ? 0u : FOLLOWING);
        Be32(bytes, weaponBase + ALIAS_BOUNCE_SOUND_FIELD, bounceSound);
        Be32(bytes, weaponBase + ALIAS_ROLLING_SOUND_FIELD, rollingSound);
        if (!modeName.empty())
            PushString(bytes, modeName);
        if (bounceSound == FOLLOWING)
            PushPointers(bytes, ALIAS_SURFACE_COUNT, 0u);
        return bytes;
    }
} // namespace

TEST_CASE("IW5 Xenon Weapon aligns a FOLLOWING WeaponSoundAlias array and reuses it from a later packed rollingSound", "[iw5][xbox][parser]")
{
    constexpr std::string_view NAME = "bounce_align";
    constexpr std::string_view MODE_NAME = "ab";
    REQUIRE(NAME.size() + 1u == 13u);
    REQUIRE(MODE_NAME.size() + 1u == 3u);

    // The three-byte inline mode name leaves the VIRTUAL cursor at 1975
    // (3 mod 4); the machine-aligned array base is 1976.
    const auto unalignedBase = Align4(NAME.size() + 1u) + WEAPON_SIZE + MODE_NAME.size() + 1u;
    const auto arrayBase = AliasArrayVirtualBase(NAME, MODE_NAME.size() + 1u);
    REQUIRE(unalignedBase == 1975u);
    REQUIRE(unalignedBase % 4u == 3u);
    REQUIRE(arrayBase == 1976u);

    auto bytes = BounceSoundFixture(NAME, FOLLOWING, VirtualSelector(arrayBase), MODE_NAME);
    REQUIRE(bytes.size() == 184u + (NAME.size() + 1u) + WEAPON_SIZE + (MODE_NAME.size() + 1u) + ALIAS_SURFACE_COUNT * 4u);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }

    REQUIRE(info != nullptr);
    REQUIRE(asset->weapDef != nullptr);
    REQUIRE(asset->weapDef->bounceSound != nullptr);
    // Exactly 31 host records materialized outside the wire image.
    for (std::size_t i = 0u; i < ALIAS_SURFACE_COUNT; ++i)
        REQUIRE(asset->weapDef->bounceSound[i].name == nullptr);
    REQUIRE(reinterpret_cast<std::uintptr_t>(&asset->weapDef->bounceSound[1]) - reinterpret_cast<std::uintptr_t>(&asset->weapDef->bounceSound[0])
            == sizeof(WeaponSoundAlias));
    REQUIRE(reinterpret_cast<const void*>(asset->weapDef->bounceSound)
            != static_cast<const void*>(context.blocks[XFILE_BLOCK_VIRTUAL]->m_buffer.get() + arrayBase));

    // The registered wire root is the aligned 1976 base, never the unaligned
    // 1975 pre-array cursor. Without the four-byte alignment the Expect below
    // and the packed rollingSound reuse both throw InvalidLookupPositionException.
    REQUIRE(static_cast<WeaponSoundAlias*>(
                context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(arrayBase)))).Expect())
            == asset->weapDef->bounceSound);
    REQUIRE_FALSE(context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(unalignedBase)))).m_valid);

    // The later packed rollingSound resolves the exact aligned host array.
    REQUIRE(asset->weapDef->rollingSound == asset->weapDef->bounceSound);
    for (std::size_t i = 0u; i < ALIAS_SURFACE_COUNT; ++i)
        REQUIRE(asset->weapDef->rollingSound[i].name == nullptr);

    // Exactly the root, name, inline body, three-byte mode name and 31 raw
    // 4-byte selectors: 124 array source bytes and no serialized padding.
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon leaves a null WeaponSoundAlias array unread", "[iw5][xbox][parser]")
{
    auto bytes = Minimal("null_alias");
    const auto expectedPosition = bytes.size();

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(asset->weapDef != nullptr);
    REQUIRE(asset->weapDef->bounceSound == nullptr);
    REQUIRE(asset->weapDef->rollingSound == nullptr);
    REQUIRE(context.input.position == expectedPosition);
}

TEST_CASE("IW5 Xenon Weapon fails closed on an unregistered packed WeaponSoundAlias array", "[iw5][xbox][parser]")
{
    constexpr std::uint32_t PACKED = 0x30000C01u; // block 3, offset 0xC00: never registered
    constexpr std::string_view NAME = "packed_alias";
    auto bytes = Minimal(NAME);
    Be32(bytes, 184u + NAME.size() + 1u + ALIAS_BOUNCE_SOUND_FIELD, PACKED);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE_THROWS_AS(loader.Load(&asset), InvalidLookupPositionException);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon Weapon treats the 0xFFFFFFFE WeaponSoundAlias array selector as an invalid packed target", "[iw5][xbox][parser]")
{
    constexpr std::string_view NAME = "insert_alias";
    auto bytes = Minimal(NAME);
    Be32(bytes, 184u + NAME.size() + 1u + ALIAS_BOUNCE_SOUND_FIELD, INSERT);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    // The machine only special-cases null and -1 for this pointer, so -2 falls
    // through to the packed path, decodes to block 0xF and fails closed.
    REQUIRE_THROWS_AS(loader.Load(&asset), InvalidOffsetBlockException);
    REQUIRE(context.input.position == bytes.size());
    REQUIRE(context.zone.m_pools.GetTotalAssetCount() == 0u);
}

TEST_CASE("IW5 Xenon Weapon aligns an empty FOLLOWING override array before the next VIRTUAL data", "[iw5][xbox][parser]")
{
    // Retail common_mp (weapon 8887) carries FOLLOWING override selectors with
    // zero counts after an odd-length name. TU24 still aligns the VIRTUAL cursor
    // to four for each such array, so later data lands four bytes further on.
    std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
    Be32(bytes, 0u, FOLLOWING);   // szInternalName
    Be32(bytes, 32u, 0u);         // numAnimOverrides
    Be32(bytes, 36u, FOLLOWING);  // animOverrides, empty
    Be32(bytes, 116u, FOLLOWING); // szAltWeaponName
    Be16(bytes, 168u, 1u);        // aiVsAiAccuracyGraphKnotCount
    Be32(bytes, 172u, FOLLOWING); // aiVsAiAccuracyGraphKnots
    PushString(bytes, "abcd");    // VIRTUAL 0..4, cursor 5
    PushString(bytes, "x");       // aligned to 8 by the empty override: 8..9
    PushFloat(bytes, 1.0f);
    PushFloat(bytes, 2.0f); // knots aligned to 12

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(std::string(asset->szAltWeaponName) == "x");
    REQUIRE(asset->aiVsAiAccuracyGraphKnots[0].v[1] == 2.0f);
    REQUIRE(static_cast<IW5::vec2_t*>(
                context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(12u)))).Expect())
            == asset->aiVsAiAccuracyGraphKnots);
    // Offset 8 is the aligned base of the empty override array, which takes no stream memory: the address belongs to the
    // data loaded next, so the empty array is not recorded there.
    REQUIRE(asset->animOverrides != nullptr);
    REQUIRE_FALSE(context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(8u)))).HasLookup());
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon aligns a FOLLOWING attachment array to four bytes", "[iw5][xbox][parser]")
{
    // Retail common_mp weapon 9524: an attachment array after an odd VIRTUAL cursor.
    std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
    Be32(bytes, 0u, FOLLOWING);  // szInternalName
    Be32(bytes, 16u, FOLLOWING); // scopes, six null selectors
    PushString(bytes, "abcd");   // VIRTUAL 0..4, cursor 5
    bytes.resize(bytes.size() + 6u * 4u, 0u);

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    REQUIRE(loader.Load(&asset) != nullptr);
    REQUIRE(static_cast<WeaponAttachment**>(
                context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(8u)))).Expect())
            == &asset->scopes[0]);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon WeaponDef loads each accuracy graph as name then knots", "[iw5][xbox][parser]")
{
    // Retail common_mp weapon 10456: knots[0], then the FOLLOWING second name, then knots[1].
    std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
    Be32(bytes, 0u, FOLLOWING); // szInternalName
    Be32(bytes, 4u, FOLLOWING); // weapDef
    PushString(bytes, "w");     // VIRTUAL 0..1; WeaponDef aligned to 4
    const auto weaponBase = bytes.size();
    bytes.resize(weaponBase + WEAPON_SIZE, 0u);
    Be32(bytes, weaponBase + 1556u, FOLLOWING); // aiVsPlayerAccuracyGraphName
    Be32(bytes, weaponBase + 1560u, FOLLOWING); // originalAiVsAiAccuracyGraphKnots
    Be32(bytes, weaponBase + 1564u, FOLLOWING); // originalAiVsPlayerAccuracyGraphKnots
    Be16(bytes, weaponBase + 1568u, 1u);        // WeaponDef's own knot counts
    Be16(bytes, weaponBase + 1570u, 1u);
    PushFloat(bytes, 1.0f);
    PushFloat(bytes, 2.0f); // knots[0] at 1960
    PushString(bytes, "g"); // name[1] at 1968
    PushFloat(bytes, 3.0f);
    PushFloat(bytes, 4.0f); // knots[1] aligned to 1972

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* asset = Following();
    XAssetInfo<WeaponCompleteDef>* info = nullptr;
    try
    {
        info = loader.Load(&asset);
    }
    catch (LoadingException& exception)
    {
        INFO(context.input.position);
        FAIL(exception.DetailedMessage());
    }
    REQUIRE(info != nullptr);
    const auto& weapon = *asset->weapDef;
    REQUIRE(std::string(weapon.aiVsPlayerAccuracyGraphName) == "g");
    REQUIRE(weapon.originalAiVsAiAccuracyGraphKnots[0].v[1] == 2.0f);
    REQUIRE(weapon.originalAiVsPlayerAccuracyGraphKnots[0].v[0] == 3.0f);
    REQUIRE(static_cast<IW5::vec2_t*>(
                context.stream->ConvertOffsetToPointerLookup(reinterpret_cast<void*>(static_cast<std::uintptr_t>(VirtualSelector(1972u)))).Expect())
            == weapon.originalAiVsPlayerAccuracyGraphKnots);
    REQUIRE(context.input.position == bytes.size());
}

TEST_CASE("IW5 Xenon Weapon resolves a WeaponDef alias to the shared definition itself", "[iw5][xbox][parser]")
{
    // Retail common_mp: 25 weapons alias another weapon's WeaponDef by its wire start.
    // The definition must win over the +0 szOverlayName field slot at the same offset.
    std::vector<std::uint8_t> bytes(COMPLETE_SIZE, 0u);
    Be32(bytes, 0u, FOLLOWING);
    Be32(bytes, 4u, FOLLOWING);
    PushString(bytes, "a"); // VIRTUAL 0..1; WeaponDef at 4
    bytes.resize(bytes.size() + WEAPON_SIZE, 0u);
    const auto second = bytes.size();
    bytes.resize(second + COMPLETE_SIZE, 0u);
    Be32(bytes, second, FOLLOWING);
    Be32(bytes, second + 4u, VirtualSelector(4u));
    PushString(bytes, "b");

    Context context(bytes);
    Loader_Weapon loader(context.zone, *context.stream, context.load);
    auto* owner = Following();
    REQUIRE(loader.Load(&owner) != nullptr);
    auto* reuser = Following();
    REQUIRE(loader.Load(&reuser) != nullptr);
    REQUIRE(owner->weapDef != nullptr);
    REQUIRE(reuser->weapDef == owner->weapDef);
    REQUIRE(context.input.position == bytes.size());
}
