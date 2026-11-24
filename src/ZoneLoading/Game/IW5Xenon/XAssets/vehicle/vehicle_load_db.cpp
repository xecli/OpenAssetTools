#include "vehicle_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/fx/fx_load_db.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/physpreset/physpreset_load_db.h"
#include "Game/IW5Xenon/XAssets/sndaliascustom/sndaliascustom_load_db.h"
#include "Game/IW5Xenon/XAssets/weapon/weapon_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace IW5Xenon;

namespace
{
    std::uint16_t U16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>((static_cast<std::uint16_t>(p[0]) << 8u) | static_cast<std::uint16_t>(p[1]));
    }

    std::uint32_t U32(const std::uint8_t* p)
    {
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    template<typename T> T* Pointer(const std::uint8_t* p)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(U32(p)));
    }

    [[noreturn]] void Reject(const std::string& field, const std::uint32_t value)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_VEHICLE, field, static_cast<std::int32_t>(value));
    }

    // OAT retains ScriptStrings as zone-local list indices. The machine maps
    // these halfwords to runtime IDs, but converting through the string text
    // would lose identity when the list contains duplicate strings.
    IW5::ScriptString
        LoadScriptString(Zone& zone, const std::uint8_t* bytes, const std::size_t offset, const char* name, std::vector<scr_string_t>& usedScriptStrings)
    {
        const auto value = U16(bytes + offset);
        if (value >= zone.m_script_strings.Count())
            Reject(name, value);
        usedScriptStrings.push_back(value);
        return value;
    }

    struct SoundSlot
    {
        std::size_t offset;
        SoundAliasCustom Vehicle::* member;
    };

    // All 22 scalar SndAliasCustom slots in the exact child order of
    // the TU24 vehicle loader. The surfaceSnds[31]
    // array is a contiguous stride-4 array at 0x370 and is processed by its own
    // loop after surfaceSndPrefix. The loader consumes these ranges at their
    // machine positions:
    //   [0,2)   0x2AC,0x2B0   after turretWeapon, before trophyTags
    //   [2,6)   0x2F0..0x2FC  after the four material selectors, before audioOriginTag
    //   [6,10)  0x308..0x314  after audioOriginTag, before audioOriginTagAlt
    //   [10,22) 0x320..0x364  after audioOriginTagAlt, before surfaceSndPrefix
    constexpr std::array<SoundSlot, 22u> SOUND_SLOTS{
        {
         {offsetof(VehicleWire, turretSpinSnd), &Vehicle::turretSpinSnd},
         {offsetof(VehicleWire, turretStopSnd), &Vehicle::turretStopSnd},
         {offsetof(VehicleWire, idleLowSnd), &Vehicle::idleLowSnd},
         {offsetof(VehicleWire, idleHighSnd), &Vehicle::idleHighSnd},
         {offsetof(VehicleWire, engineLowSnd), &Vehicle::engineLowSnd},
         {offsetof(VehicleWire, engineHighSnd), &Vehicle::engineHighSnd},
         {offsetof(VehicleWire, idleLowSndAlt), &Vehicle::idleLowSndAlt},
         {offsetof(VehicleWire, idleHighSndAlt), &Vehicle::idleHighSndAlt},
         {offsetof(VehicleWire, engineLowSndAlt), &Vehicle::engineLowSndAlt},
         {offsetof(VehicleWire, engineHighSndAlt), &Vehicle::engineHighSndAlt},
         {offsetof(VehicleWire, turretSpinSndAlt), &Vehicle::turretSpinSndAlt},
         {offsetof(VehicleWire, turretStopSndAlt), &Vehicle::turretStopSndAlt},
         {offsetof(VehicleWire, engineStartUpSnd), &Vehicle::engineStartUpSnd},
         {offsetof(VehicleWire, engineShutdownSnd), &Vehicle::engineShutdownSnd},
         {offsetof(VehicleWire, engineIdleSnd), &Vehicle::engineIdleSnd},
         {offsetof(VehicleWire, engineSustainSnd), &Vehicle::engineSustainSnd},
         {offsetof(VehicleWire, engineRampUpSnd), &Vehicle::engineRampUpSnd},
         {offsetof(VehicleWire, engineRampDownSnd), &Vehicle::engineRampDownSnd},
         {offsetof(VehicleWire, suspensionSoftSnd), &Vehicle::suspensionSoftSnd},
         {offsetof(VehicleWire, suspensionHardSnd), &Vehicle::suspensionHardSnd},
         {offsetof(VehicleWire, collisionSnd), &Vehicle::collisionSnd},
         {offsetof(VehicleWire, speedSnd), &Vehicle::speedSnd},
         }
    };

    // Selector counts of the TU24 loader: 53 sound-union slots
    // (22 scalar + the 31-entry array) and 6 ScriptString halfwords.
    static_assert(SOUND_SLOTS.size() == 22u);
    static_assert(SOUND_SLOTS.size() + VEHICLE_SURFACE_SND_COUNT == VEHICLE_SOUND_SLOT_COUNT);
    static_assert(VEHICLE_SURFACE_SND_COUNT == 31u);
} // namespace

Loader_Vehicle::Loader_Vehicle(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_VEHICLE, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<Vehicle>* Loader_Vehicle::Load(Vehicle** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
            LoadInline(asset);
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_VEHICLE, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_Vehicle::LoadInline(Vehicle** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<Vehicle>(4u);
    std::memset(loaded, 0, sizeof(*loaded));
    const auto fill = m_stream.LoadWithFill(VEHICLE_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    std::memcpy(loaded->source.data(), bytes, VEHICLE_WIRE_SIZE);

    loaded->type = static_cast<std::int32_t>(U32(bytes + offsetof(VehicleWire, type)));

    // The root name is the first child anchor and is not optional.
    if (U32(bytes + offsetof(VehicleWire, name)) == 0u)
        Reject("name", 0u);

    std::vector<XAssetInfoGeneric*> dependencies;
    std::vector<scr_string_t> usedScriptStrings;
    std::vector<IndirectAssetReference> soundReferences;
    const auto addDependency = [&dependencies](XAssetInfoGeneric* info)
    {
        if (info && std::find(dependencies.begin(), dependencies.end(), info) == dependencies.end())
            dependencies.push_back(info);
    };

    // The root is read in TEMP; the machine then pushes VIRTUAL (0x821E0E10)
    // for the XString, dependency and sound-union child fixups. Root slots are
    // never registered with AddPointerLookup: the parent must not encode a TEMP
    // slot as a zone pointer while VIRTUAL is current. The shared
    // Loader_SndAliasCustom owns registration of the nested VIRTUAL record it
    // allocates; each established child loader owns its own nested/insert
    // aliasing.
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);

    const auto loadXString = [this, bytes](const std::size_t offset, const char** destination)
    {
        *destination = Pointer<const char>(bytes + offset);
        varXString = destination;
        LoadXString(false);
    };
    const auto loadPhysPreset = [this, bytes, &addDependency, loaded]()
    {
        loaded->physPreset = Pointer<IW5::PhysPreset>(bytes + offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, physPreset));
        if (!loaded->physPreset)
            return;
        Loader_PhysPreset loader(m_zone, m_stream, m_context);
        addDependency(loader.Load(&loaded->physPreset));
    };
    const auto loadWeapon = [this, bytes, &addDependency, loaded]()
    {
        loaded->turretWeapon = Pointer<WeaponCompleteDef>(bytes + offsetof(VehicleWire, turretWeapon));
        if (!loaded->turretWeapon)
            return;
        Loader_Weapon loader(m_zone, m_stream, m_context);
        addDependency(loader.Load(&loaded->turretWeapon));
    };
    const auto loadFx = [this, bytes, &addDependency](FxEffectDef*& field, const std::size_t offset)
    {
        field = Pointer<FxEffectDef>(bytes + offset);
        if (!field)
            return;
        Loader_FxEffectDef loader(m_zone, m_stream, m_context);
        addDependency(loader.Load(&field));
    };
    const auto loadMaterial = [this, bytes, &addDependency](Material*& field, const std::size_t offset)
    {
        field = Pointer<Material>(bytes + offset);
        if (!field)
            return;
        Loader_Material loader(m_zone, m_stream, m_context);
        addDependency(loader.Load(&field));
    };

    // Shared TU24 0x82315180 sound-union helper. All 53 slots resolve through
    // this one path so the selector semantics live in exactly one place:
    //   0            -> null, no stream read;
    //   FFFFFFFF     -> one nested four-byte selector read in VIRTUAL plus the
    //                   inline XString;
    //   anything else-> packed pointer, no stream read (FFFFFFFE included).
    Loader_SndAliasCustom soundLoader(m_zone, m_stream, m_context);
    const auto loadSounds = [&soundLoader, bytes, &dependencies, &soundReferences, loaded](const std::size_t begin, const std::size_t end)
    {
        for (std::size_t index = begin; index < end; ++index)
        {
            const auto& slot = SOUND_SLOTS[index];
            soundLoader.Load(loaded->*(slot.member), bytes + slot.offset, dependencies, soundReferences);
        }
    };

    // Child order of the TU24 loader:
    //   name, useHintString, physPresetName, physPreset, accelGraphName,
    //   turretWeaponName, turretWeapon,
    //   sound 0x2AC/0x2B0,
    //   trophyTags[0..3],
    //   fx 0x2D0/0x2D4, material 0x2D8..0x2E4,
    //   sound 0x2F0..0x2FC,
    //   audioOriginTag,
    //   sound 0x308..0x314,
    //   audioOriginTagAlt,
    //   sound 0x320..0x364,
    //   surfaceSndPrefix,
    //   surfaceSnds[31].
    loadXString(offsetof(VehicleWire, name), &loaded->name);
    loadXString(offsetof(VehicleWire, useHintString), &loaded->useHintString);
    loadXString(offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, physPresetName), &loaded->physPresetName);
    loadPhysPreset();
    loadXString(offsetof(VehicleWire, vehPhysDef) + offsetof(VehiclePhysDefWire, accelGraphName), &loaded->accelGraphName);
    loadXString(offsetof(VehicleWire, turretWeaponName), &loaded->turretWeaponName);
    loadWeapon();

    loadSounds(0u, 2u);

    loaded->trophyTags[0] = LoadScriptString(m_zone, bytes, offsetof(VehicleWire, trophyTags) + 0u, "trophyTags[0]", usedScriptStrings);
    loaded->trophyTags[1] = LoadScriptString(m_zone, bytes, offsetof(VehicleWire, trophyTags) + 2u, "trophyTags[1]", usedScriptStrings);
    loaded->trophyTags[2] = LoadScriptString(m_zone, bytes, offsetof(VehicleWire, trophyTags) + 4u, "trophyTags[2]", usedScriptStrings);
    loaded->trophyTags[3] = LoadScriptString(m_zone, bytes, offsetof(VehicleWire, trophyTags) + 6u, "trophyTags[3]", usedScriptStrings);

    loadFx(loaded->trophyExplodeFx, offsetof(VehicleWire, trophyExplodeFx));
    loadFx(loaded->trophyFlashFx, offsetof(VehicleWire, trophyFlashFx));
    loadMaterial(loaded->compassFriendlyIcon, offsetof(VehicleWire, compassFriendlyIcon));
    loadMaterial(loaded->compassEnemyIcon, offsetof(VehicleWire, compassEnemyIcon));
    loadMaterial(loaded->compassFriendlyAltIcon, offsetof(VehicleWire, compassFriendlyAltIcon));
    loadMaterial(loaded->compassEnemyAltIcon, offsetof(VehicleWire, compassEnemyAltIcon));

    loadSounds(2u, 6u);

    loaded->audioOriginTag = LoadScriptString(m_zone, bytes, offsetof(VehicleWire, audioOriginTag), "audioOriginTag", usedScriptStrings);

    loadSounds(6u, 10u);

    loaded->audioOriginTagAlt = LoadScriptString(m_zone, bytes, offsetof(VehicleWire, audioOriginTagAlt), "audioOriginTagAlt", usedScriptStrings);

    loadSounds(10u, 22u);

    loadXString(offsetof(VehicleWire, surfaceSndPrefix), &loaded->surfaceSndPrefix);
    for (std::size_t index = 0u; index < VEHICLE_SURFACE_SND_COUNT; ++index)
        soundLoader.Load(loaded->surfaceSnds[index], bytes + offsetof(VehicleWire, surfaceSnds) + index * 4u, dependencies, soundReferences);

    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<Vehicle>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info =
        static_cast<XAssetInfo<Vehicle>*>(LinkAsset(copy->name, copy, std::move(dependencies), std::move(usedScriptStrings), std::move(soundReferences)));
    *asset = m_asset_info->Asset();
}
