#include "weapon_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/fx/fx_load_db.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/physcollmap/physcollmap_load_db.h"
#include "Game/IW5Xenon/XAssets/tracerdef/tracerdef_load_db.h"
#include "Game/IW5Xenon/XAssets/weaponattachment/weaponattachment_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodel/xmodel_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <type_traits>

using namespace IW5Xenon;

namespace
{
    constexpr std::uint32_t FOLLOWING = 0xFFFFFFFFu;
    constexpr std::uint32_t INSERT = 0xFFFFFFFEu;
    constexpr std::size_t COMPLETE_WIRE_SIZE = 184u;
    constexpr std::size_t WEAPON_WIRE_SIZE = 1956u;
    constexpr std::size_t TRACER_WIRE_SIZE = 112u;
    constexpr std::size_t ANIM_COUNT = 42u;
    constexpr std::size_t HITLOC_COUNT = 20u;
    constexpr std::size_t SURF_COUNT = 31u;

    std::uint16_t U16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>((std::uint16_t(p[0]) << 8u) | p[1]);
    }

    std::uint32_t U32(const std::uint8_t* p)
    {
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    std::int32_t S32(const std::uint8_t* p)
    {
        return static_cast<std::int32_t>(U32(p));
    }

    float F32(const std::uint8_t* p)
    {
        const auto bits = U32(p);
        float result;
        std::memcpy(&result, &bits, sizeof(result));
        return result;
    }

    template<typename T> T* Pointer(const std::uint8_t* p)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(U32(p)));
    }

    template<typename T> void SetPointer(ZoneInputStream& stream, T*& destination, const std::uint8_t* source)
    {
        destination = Pointer<T>(source);
        stream.AddPointerLookup(&destination, source);
    }

    std::size_t Bytes(const std::size_t count, const std::size_t stride)
    {
        if (count > std::numeric_limits<std::size_t>::max() / stride)
            throw InvalidAssetLengthException(IW5Xenon::ASSET_TYPE_WEAPON, "weapon array size", -1);
        return count * stride;
    }

    class BlockScope final
    {
    public:
        BlockScope(ZoneInputStream& stream, const XFileBlock block)
            : m_stream(stream)
        {
            m_stream.PushBlock(block);
        }

        ~BlockScope()
        {
            if (m_open)
                m_stream.PopBlock();
        }

        void Close()
        {
            if (m_open)
            {
                m_stream.PopBlock();
                m_open = false;
            }
        }

        BlockScope(const BlockScope&) = delete;
        BlockScope& operator=(const BlockScope&) = delete;

    private:
        ZoneInputStream& m_stream;
        bool m_open{true};
    };

    // A weapon names its sounds and animations instead of pointing at them (indirect references), as IW5 does: the
    // assets may be in another zone.
    class IndirectReferenceCollector
    {
    public:
        void AddSound(const WeaponSoundAlias& alias)
        {
            if (alias.name)
                Add(ASSET_TYPE_SOUND, alias.name->soundName);
        }

        void AddSounds(const WeaponSoundAlias* aliases, const std::size_t count)
        {
            for (std::size_t i = 0; aliases && i < count; ++i)
                AddSound(aliases[i]);
        }

        void AddAnims(const char* const* names, const std::size_t count)
        {
            for (std::size_t i = 0; names && i < count; ++i)
                Add(ASSET_TYPE_XANIMPARTS, names[i]);
        }

        void Add(const asset_type_t type, const char* name)
        {
            if (!name || !name[0])
                return;

            IndirectAssetReference reference(type, name);
            if (std::find(m_references.begin(), m_references.end(), reference) == m_references.end())
                m_references.emplace_back(std::move(reference));
        }

        std::vector<IndirectAssetReference> m_references;
    };

    std::vector<IndirectAssetReference> CollectIndirectReferences(const WeaponCompleteDef& complete, const std::size_t animCount, const std::size_t surfCount)
    {
        IndirectReferenceCollector collector;
        if (const auto* weapon = complete.weapDef)
        {
            collector.AddAnims(weapon->szXAnimsRightHanded, animCount);
            collector.AddAnims(weapon->szXAnimsLeftHanded, animCount);
            collector.AddSounds(weapon->sounds.data(), weapon->sounds.size());
            collector.AddSounds(weapon->bounceSound, surfCount);
            collector.AddSounds(weapon->rollingSound, surfCount);
            collector.AddSound(weapon->projExplosionSound);
            collector.AddSound(weapon->projDudSound);
            collector.AddSound(weapon->projIgnitionSound);
            collector.AddSound(weapon->turretOverheatSound);
            collector.AddSound(weapon->turretBarrelSpinMaxSnd);
            collector.AddSounds(weapon->turretBarrelSpinUpSnd.data(), weapon->turretBarrelSpinUpSnd.size());
            collector.AddSounds(weapon->turretBarrelSpinDownSnd.data(), weapon->turretBarrelSpinDownSnd.size());
            collector.AddSound(weapon->missileConeSoundAlias);
            collector.AddSound(weapon->missileConeSoundAliasAtBase);
        }
        collector.AddAnims(complete.szXAnims, animCount);
        for (std::size_t i = 0; complete.animOverrides && i < complete.numAnimOverrides; ++i)
        {
            collector.Add(ASSET_TYPE_XANIMPARTS, complete.animOverrides[i].overrideAnim);
            collector.Add(ASSET_TYPE_XANIMPARTS, complete.animOverrides[i].altmodeAnim);
        }
        for (std::size_t i = 0; complete.soundOverrides && i < complete.numSoundOverrides; ++i)
        {
            collector.AddSound(complete.soundOverrides[i].overrideSound);
            collector.AddSound(complete.soundOverrides[i].altmodeSound);
        }
        return std::move(collector.m_references);
    }

    [[noreturn]] void RejectUnsupportedFollowing(const char* const field)
    {
        throw InvalidAssetLengthException(IW5Xenon::ASSET_TYPE_WEAPON, field, -1);
    }
} // namespace

Loader_Weapon::Loader_Weapon(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_WEAPON, zone, stream, context),
      m_asset_info(nullptr),
      m_complete(nullptr)
{
}

XAssetInfo<WeaponCompleteDef>* Loader_Weapon::Load(WeaponCompleteDef** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_dependencies.clear();
    m_script_strings.clear();
    BlockScope temp(m_stream, XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto type = GetZonePointerType(*asset);
        if (type == ZonePointerType::FOLLOWING || type == ZonePointerType::INSERT)
        {
            const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
            LoadRoot(asset);
            if (type == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_WEAPON, *asset);
        }
    }
    return m_asset_info;
}

void Loader_Weapon::LoadRoot(WeaponCompleteDef** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<WeaponCompleteDef>(4u);
    const auto fill = m_stream.LoadWithFill(COMPLETE_WIRE_SIZE);
    const auto* b = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    std::memcpy(loaded->source.data(), b, COMPLETE_WIRE_SIZE);
    loaded->weapDef = Pointer<WeaponDef>(b + 4u);
    loaded->szInternalName = Pointer<const char>(b + 0u);
    loaded->szDisplayName = Pointer<const char>(b + 8u);
    loaded->hideTags = Pointer<IW5::ScriptString>(b + 12u);
    loaded->scopes = Pointer<WeaponAttachment*>(b + 16u);
    loaded->underBarrels = Pointer<WeaponAttachment*>(b + 20u);
    loaded->others = Pointer<WeaponAttachment*>(b + 24u);
    loaded->szXAnims = Pointer<const char*>(b + 28u);
    loaded->numAnimOverrides = U32(b + 32u);
    loaded->animOverrides = Pointer<AnimOverrideEntry>(b + 36u);
    loaded->numSoundOverrides = U32(b + 40u);
    loaded->soundOverrides = Pointer<SoundOverrideEntry>(b + 44u);
    loaded->numFxOverrides = U32(b + 48u);
    loaded->fxOverrides = Pointer<FxOverrideEntry>(b + 52u);
    loaded->numReloadStateTimerOverrides = U32(b + 56u);
    loaded->reloadOverrides = Pointer<ReloadStateTimerEntry>(b + 60u);
    loaded->numNotetrackOverrides = U32(b + 64u);
    loaded->notetrackOverrides = Pointer<NoteTrackToSoundEntry>(b + 68u);
    loaded->szAltWeaponName = Pointer<const char>(b + 116u);
    loaded->killIcon = Pointer<Material>(b + 132u);
    loaded->dpadIcon = Pointer<Material>(b + 136u);
    loaded->aiVsAiAccuracyGraphKnotCount = U16(b + 168u);
    loaded->aiVsPlayerAccuracyGraphKnotCount = U16(b + 170u);
    loaded->aiVsAiAccuracyGraphKnots = Pointer<IW5::vec2_t>(b + 172u);
    loaded->aiVsPlayerAccuracyGraphKnots = Pointer<IW5::vec2_t>(b + 176u);
    m_stream.AddPointerLookup(&loaded->szInternalName, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->weapDef, fill.BlockBuffer(4u));
    m_stream.AddPointerLookup(&loaded->szDisplayName, fill.BlockBuffer(8u));
    m_stream.AddPointerLookup(&loaded->hideTags, fill.BlockBuffer(12u));
    m_stream.AddPointerLookup(&loaded->scopes, fill.BlockBuffer(16u));
    m_stream.AddPointerLookup(&loaded->underBarrels, fill.BlockBuffer(20u));
    m_stream.AddPointerLookup(&loaded->others, fill.BlockBuffer(24u));
    m_stream.AddPointerLookup(&loaded->szXAnims, fill.BlockBuffer(28u));
    m_stream.AddPointerLookup(&loaded->animOverrides, fill.BlockBuffer(36u));
    m_stream.AddPointerLookup(&loaded->soundOverrides, fill.BlockBuffer(44u));
    m_stream.AddPointerLookup(&loaded->fxOverrides, fill.BlockBuffer(52u));
    m_stream.AddPointerLookup(&loaded->reloadOverrides, fill.BlockBuffer(60u));
    m_stream.AddPointerLookup(&loaded->notetrackOverrides, fill.BlockBuffer(68u));
    m_stream.AddPointerLookup(&loaded->szAltWeaponName, fill.BlockBuffer(116u));
    m_stream.AddPointerLookup(&loaded->killIcon, fill.BlockBuffer(132u));
    m_stream.AddPointerLookup(&loaded->dpadIcon, fill.BlockBuffer(136u));
    m_stream.AddPointerLookup(&loaded->aiVsAiAccuracyGraphKnots, fill.BlockBuffer(172u));
    m_stream.AddPointerLookup(&loaded->aiVsPlayerAccuracyGraphKnots, fill.BlockBuffer(176u));

    const auto weaponDefType = loaded->weapDef ? GetZonePointerType(loaded->weapDef) : ZonePointerType::OFFSET;
    const bool loadWeaponDef = weaponDefType == ZonePointerType::FOLLOWING || weaponDefType == ZonePointerType::INSERT;
    const auto weaponDefInsert = weaponDefType == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
    if (loadWeaponDef)
    {
        loaded->weapDef = m_stream.AllocOutOfBlock<WeaponDef>(4u);
        // The root is in TEMP; register its reusable wire payload while TEMP
        // is the active block, rather than registering the parent field.
        m_stream.AddPointerLookup(loaded->weapDef, fill.BlockBuffer(4u));
    }

    BlockScope virtualBlock(m_stream, XFILE_BLOCK_VIRTUAL);
    m_complete = loaded;
    varXString = &loaded->szInternalName;
    LoadXString(false);
    // The definition is optional in retail data.  Do not manufacture a
    // definition when the serialized selector is null.
    if (loadWeaponDef)
    {
        // TU24 aligns a FOLLOWING WeaponDef within VIRTUAL before loading its
        // wire body. INSERT definitions preserve their reserved cursor.
        if (weaponDefType == ZonePointerType::FOLLOWING)
            m_stream.Alloc<void>(4u);
        LoadWeaponDef(*loaded, loaded->weapDef);
    }
    else if (loaded->weapDef)
        loaded->weapDef = static_cast<WeaponDef*>(m_stream.ConvertOffsetToPointerLookup(loaded->weapDef).Expect());
    varXString = &loaded->szDisplayName;
    LoadXString(false);
    // hideTags (+0x0C) is a fixed 32-entry ScriptString array (stride 2). TU24
    // 2-byte-aligns it, reads one 64-byte block, remaps each big-endian u16, and
    // lets later records reuse the same in-block array through a packed pointer.
    // Route it through the shared helper so the FOLLOWING array base is
    // registered for that reuse and its script strings are collected like every
    // other script-string array. The parent field is registered above while TEMP
    // is the active block, so the helper must not re-register it here.
    LoadScriptStringArray(loaded->hideTags, b + 12u, 32u, false);
    LoadCompleteArrays(*loaded, b);
    varXString = &loaded->szAltWeaponName;
    LoadXString(false);
    LoadMaterial(loaded->killIcon, b + 132u, false);
    LoadMaterial(loaded->dpadIcon, b + 136u, false);
    LoadVec2Array(loaded->aiVsAiAccuracyGraphKnots, b + 172u, loaded->aiVsAiAccuracyGraphKnotCount, false);
    LoadVec2Array(loaded->aiVsPlayerAccuracyGraphKnots, b + 176u, loaded->aiVsPlayerAccuracyGraphKnotCount, false);
    virtualBlock.Close();
    if (weaponDefType == ZonePointerType::INSERT)
        m_stream.SetInsertedPointerAliasLookup(weaponDefInsert, loaded->weapDef);
    auto* copy = m_memory.Alloc<WeaponCompleteDef>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<WeaponCompleteDef>*>(LinkAsset(
        copy->szInternalName, copy, std::move(m_dependencies), std::move(m_script_strings), CollectIndirectReferences(*copy, ANIM_COUNT, SURF_COUNT)));
    *asset = m_asset_info->Asset();
}

void Loader_Weapon::LoadCompleteArrays(WeaponCompleteDef& c, const std::uint8_t* b)
{
    LoadAttachmentArray(c.scopes, b + 16u, 6u, false);
    LoadAttachmentArray(c.underBarrels, b + 20u, 3u, false);
    LoadAttachmentArray(c.others, b + 24u, 4u, false);
    LoadStringArray(c.szXAnims, b + 28u, ANIM_COUNT, false);
    // Override records are uncommon in TU24. Their wire strides are fixed;
    // consume and decode the records when present so selector traversal stays exact.
    // A FOLLOWING override array aligns the VIRTUAL cursor to four even when its
    // count is zero (retail common_mp weapons carry such empty selectors).
    if (c.animOverrides && GetZonePointerType(c.animOverrides) == ZonePointerType::FOLLOWING)
    {
        m_stream.Alloc<void>(4u);
        const auto fill = m_stream.LoadWithFill(Bytes(c.numAnimOverrides, 24u));
        c.animOverrides = m_memory.Alloc<AnimOverrideEntry>(c.numAnimOverrides ? c.numAnimOverrides : 1u);
        // An empty table takes no stream memory: the address belongs to whatever is loaded next.
        if (c.numAnimOverrides)
            m_stream.AddPointerLookup(c.animOverrides, fill.BlockBuffer(0u));
        for (std::size_t i = 0; i < c.numAnimOverrides; ++i)
        {
            auto& e = c.animOverrides[i];
            const auto* p = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 24u));
            e.attachment1.fields = U16(p);
            e.attachment2.fields = U16(p + 2u);
            e.overrideAnim = Pointer<const char>(p + 4u);
            e.altmodeAnim = Pointer<const char>(p + 8u);
            e.animTreeType = U32(p + 12u);
            e.animTime = S32(p + 16u);
            e.altTime = S32(p + 20u);
            m_stream.AddPointerLookup(&e.overrideAnim, fill.BlockBuffer(i * 24u + 4u));
            m_stream.AddPointerLookup(&e.altmodeAnim, fill.BlockBuffer(i * 24u + 8u));
            varXString = &e.overrideAnim;
            LoadXString(false);
            varXString = &e.altmodeAnim;
            LoadXString(false);
        }
    }
    else if (c.animOverrides)
        c.animOverrides = static_cast<AnimOverrideEntry*>(m_stream.ConvertOffsetToPointerLookup(c.animOverrides).Expect());
    if (c.soundOverrides && GetZonePointerType(c.soundOverrides) == ZonePointerType::FOLLOWING)
    {
        m_stream.Alloc<void>(4u);
        const auto fill = m_stream.LoadWithFill(Bytes(c.numSoundOverrides, 16u));
        c.soundOverrides = m_memory.Alloc<SoundOverrideEntry>(c.numSoundOverrides ? c.numSoundOverrides : 1u);
        if (c.numSoundOverrides)
            m_stream.AddPointerLookup(c.soundOverrides, fill.BlockBuffer(0u));
        for (std::size_t i = 0; i < c.numSoundOverrides; ++i)
        {
            const auto* p = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 16u));
            auto& e = c.soundOverrides[i];
            e.attachment1.fields = U16(p);
            e.attachment2.fields = U16(p + 2u);
            e.soundType = U32(p + 12u);
            LoadAlias(e.overrideSound, p + 4u);
            LoadAlias(e.altmodeSound, p + 8u);
        }
    }
    else if (c.soundOverrides)
        c.soundOverrides = static_cast<SoundOverrideEntry*>(m_stream.ConvertOffsetToPointerLookup(c.soundOverrides).Expect());
    if (c.fxOverrides && GetZonePointerType(c.fxOverrides) == ZonePointerType::FOLLOWING)
    {
        m_stream.Alloc<void>(4u);
        const auto fill = m_stream.LoadWithFill(Bytes(c.numFxOverrides, 16u));
        c.fxOverrides = m_memory.Alloc<FxOverrideEntry>(c.numFxOverrides ? c.numFxOverrides : 1u);
        if (c.numFxOverrides)
            m_stream.AddPointerLookup(c.fxOverrides, fill.BlockBuffer(0u));
        for (std::size_t i = 0; i < c.numFxOverrides; ++i)
        {
            const auto* p = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 16u));
            auto& e = c.fxOverrides[i];
            e.attachment1.fields = U16(p);
            e.attachment2.fields = U16(p + 2u);
            e.overrideFx = Pointer<FxEffectDef>(p + 4u);
            e.altmodeFx = Pointer<FxEffectDef>(p + 8u);
            e.fxType = U32(p + 12u);
            m_stream.AddPointerLookup(&e.overrideFx, p + 4u);
            m_stream.AddPointerLookup(&e.altmodeFx, p + 8u);
            LoadEffect(e.overrideFx, p + 4u);
            LoadEffect(e.altmodeFx, p + 8u);
        }
    }
    else if (c.fxOverrides)
        c.fxOverrides = static_cast<FxOverrideEntry*>(m_stream.ConvertOffsetToPointerLookup(c.fxOverrides).Expect());
    if (c.reloadOverrides && GetZonePointerType(c.reloadOverrides) == ZonePointerType::FOLLOWING)
    {
        m_stream.Alloc<void>(4u);
        const auto fill = m_stream.LoadWithFill(Bytes(c.numReloadStateTimerOverrides, 12u));
        c.reloadOverrides = m_memory.Alloc<ReloadStateTimerEntry>(c.numReloadStateTimerOverrides ? c.numReloadStateTimerOverrides : 1u);
        if (c.numReloadStateTimerOverrides)
            m_stream.AddPointerLookup(c.reloadOverrides, fill.BlockBuffer(0u));
        for (std::size_t i = 0; i < c.numReloadStateTimerOverrides; ++i)
        {
            const auto* p = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 12u));
            auto& e = c.reloadOverrides[i];
            e.attachment.fields = U16(p);
            e.opaque = U16(p + 2u);
            e.reloadAddTime = S32(p + 4u);
            e.reloadStartAddTime = S32(p + 8u);
        }
    }
    else if (c.reloadOverrides)
        c.reloadOverrides = static_cast<ReloadStateTimerEntry*>(m_stream.ConvertOffsetToPointerLookup(c.reloadOverrides).Expect());
    if (c.notetrackOverrides && GetZonePointerType(c.notetrackOverrides) == ZonePointerType::FOLLOWING)
    {
        m_stream.Alloc<void>(4u);
        const auto fill = m_stream.LoadWithFill(Bytes(c.numNotetrackOverrides, 12u));
        c.notetrackOverrides = m_memory.Alloc<NoteTrackToSoundEntry>(c.numNotetrackOverrides ? c.numNotetrackOverrides : 1u);
        if (c.numNotetrackOverrides)
            m_stream.AddPointerLookup(c.notetrackOverrides, fill.BlockBuffer(0u));
        for (std::size_t i = 0; i < c.numNotetrackOverrides; ++i)
        {
            const auto* p = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 12u));
            auto& e = c.notetrackOverrides[i];
            e.attachment.fields = U16(p);
            e.opaque = U16(p + 2u);
            e.notetrackSoundMapKeys = Pointer<IW5::ScriptString>(p + 4u);
            e.notetrackSoundMapValues = Pointer<IW5::ScriptString>(p + 8u);
            m_stream.AddPointerLookup(&e.notetrackSoundMapKeys, p + 4u);
            m_stream.AddPointerLookup(&e.notetrackSoundMapValues, p + 8u);
            LoadScriptStringArray(e.notetrackSoundMapKeys, p + 4u, 24u);
            LoadScriptStringArray(e.notetrackSoundMapValues, p + 8u, 24u);
        }
    }
    else if (c.notetrackOverrides)
        c.notetrackOverrides = static_cast<NoteTrackToSoundEntry*>(m_stream.ConvertOffsetToPointerLookup(c.notetrackOverrides).Expect());
}

void Loader_Weapon::LoadModelArray(XModel**& models, const std::uint8_t* source, const std::size_t count)
{
    if (!models)
        return;

    if (GetZonePointerType(models) == ZonePointerType::FOLLOWING)
    {
        // The TU24 loader aligns FOLLOWING XModel pointer arrays to four bytes
        // in the current block before reading their selector words.
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(count, 4u));
        models = m_memory.Alloc<XModel*>(count ? count : 1u);
        m_stream.AddPointerLookup(&models, source);
        // Register the array base itself so later packed pointers in the same
        // record can reuse this already-transformed host array.
        m_stream.AddPointerLookup(models, roots.BlockBuffer(0u));
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto* p = static_cast<const std::uint8_t*>(roots.BlockBuffer(i * 4u));
            models[i] = Pointer<XModel>(p);
            m_stream.AddPointerLookup(&models[i], p);
            LoadModel(models[i], p);
        }
        return;
    }

    // At the array-pointer level TU24 only special-cases null and -1.
    // Therefore -2 and every other nonzero selector take the packed path and
    // consume no bytes. Prefer a registered transformed host array; otherwise
    // preserve the machine's direct block-address behavior.
    const auto lookup = m_stream.ConvertOffsetToPointerLookup(models);
    models = lookup.m_valid ? static_cast<XModel**>(lookup.m_ptr) : static_cast<XModel**>(m_stream.ConvertOffsetToPointerNative(models));
}

void Loader_Weapon::LoadTracer(TracerDef*& tracer)
{
    if (!tracer)
        return;
    Loader_TracerDef loader(m_zone, m_stream, m_context);
    if (auto* info = loader.Load(&tracer))
        m_dependencies.push_back(info);
}

void Loader_Weapon::LoadWeaponDef(WeaponCompleteDef& complete, WeaponDef*& weapon)
{
    const auto fill = m_stream.LoadWithFill(WEAPON_WIRE_SIZE);
    const auto* b = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    *weapon = WeaponDef{};
    std::memcpy(weapon->source.data(), b, WEAPON_WIRE_SIZE);
    // Later weapons alias a shared WeaponDef by its wire start. Register the definition
    // itself there first: lookups keep the first registration, and the +0 field slot
    // registered below would otherwise resolve to &szOverlayName (retail common_mp).
    m_stream.AddPointerLookup(weapon, fill.BlockBuffer(0u));

    auto ptr = [&](auto*& destination, const std::size_t offset)
    {
        destination = Pointer<std::remove_pointer_t<std::remove_reference_t<decltype(destination)>>>(b + offset);
        m_stream.AddPointerLookup(&destination, fill.BlockBuffer(offset));
    };
    ptr(weapon->szOverlayName, 0u);
    ptr(weapon->gunXModel, 4u);
    ptr(weapon->handXModel, 8u);
    ptr(weapon->szXAnimsRightHanded, 12u);
    ptr(weapon->szXAnimsLeftHanded, 16u);
    ptr(weapon->szModeName, 20u);
    ptr(weapon->notetrackSoundMapKeys, 24u);
    ptr(weapon->notetrackSoundMapValues, 28u);
    ptr(weapon->notetrackRumbleMapKeys, 32u);
    ptr(weapon->notetrackRumbleMapValues, 36u);
    ptr(weapon->viewFlashEffect, 72u);
    ptr(weapon->worldFlashEffect, 76u);
    ptr(weapon->bounceSound, 272u);
    ptr(weapon->rollingSound, 276u);
    ptr(weapon->viewShellEjectEffect, 280u);
    ptr(weapon->worldShellEjectEffect, 284u);
    ptr(weapon->viewLastShotEjectEffect, 288u);
    ptr(weapon->worldLastShotEjectEffect, 292u);
    ptr(weapon->reticleCenter, 296u);
    ptr(weapon->reticleSide, 300u);
    ptr(weapon->worldModel, 480u);
    ptr(weapon->worldClipModel, 484u);
    ptr(weapon->rocketModel, 488u);
    ptr(weapon->knifeModel, 492u);
    ptr(weapon->worldKnifeModel, 496u);
    ptr(weapon->hudIcon, 500u);
    ptr(weapon->pickupIcon, 508u);
    ptr(weapon->ammoCounterIcon, 516u);
    ptr(weapon->szAmmoName, 532u);
    ptr(weapon->szClipName, 540u);
    ptr(weapon->szSharedAmmoCapName, 556u);
    ptr(weapon->physCollmap, 1216u);
    ptr(weapon->projectileModel, 1304u);
    ptr(weapon->projExplosionEffect, 1312u);
    ptr(weapon->projDudEffect, 1316u);
    ptr(weapon->parallelBounce, 1352u);
    ptr(weapon->perpendicularBounce, 1356u);
    ptr(weapon->projTrailEffect, 1360u);
    ptr(weapon->projBeaconEffect, 1364u);
    ptr(weapon->projIgnitionEffect, 1392u);
    ptr(weapon->aiVsAiAccuracyGraphName, 1552u);
    ptr(weapon->originalAiVsAiAccuracyGraphKnots, 1560u);
    ptr(weapon->aiVsPlayerAccuracyGraphName, 1556u);
    ptr(weapon->originalAiVsPlayerAccuracyGraphKnots, 1564u);
    ptr(weapon->szUseHintString, 1644u);
    ptr(weapon->dropHintString, 1648u);
    ptr(weapon->szScript, 1680u);
    ptr(weapon->locationDamageMultipliers, 1720u);
    ptr(weapon->fireRumble, 1724u);
    ptr(weapon->meleeImpactRumble, 1728u);
    ptr(weapon->tracerType, 1732u);
    ptr(weapon->turretOverheatEffect, 1780u);
    ptr(weapon->turretBarrelSpinRumble, 1784u);
    ptr(weapon->stowOffsetModel, 1952u);
    weapon->overlay.shader = Pointer<Material>(b + 1016u);
    weapon->overlay.shaderLowRes = Pointer<Material>(b + 1020u);
    weapon->overlay.shaderEMP = Pointer<Material>(b + 1024u);
    weapon->overlay.shaderEMPLowRes = Pointer<Material>(b + 1028u);
    m_stream.AddPointerLookup(&weapon->overlay.shader, fill.BlockBuffer(1016u));
    m_stream.AddPointerLookup(&weapon->overlay.shaderLowRes, fill.BlockBuffer(1020u));
    m_stream.AddPointerLookup(&weapon->overlay.shaderEMP, fill.BlockBuffer(1024u));
    m_stream.AddPointerLookup(&weapon->overlay.shaderEMPLowRes, fill.BlockBuffer(1028u));

    // Scalar words remain in their exact big-endian source image. Do not
    // project them onto a PC runtime structure until the layout of each field is known.
    m_script_strings.push_back(U16(b + 1948u));

    varXString = &weapon->szOverlayName;
    LoadXString(false);
    // gunXModel and worldModel use the same 16-element XModel pointer-array
    // routine in TU24. Sharing the helper also registers a FOLLOWING
    // gunXModel base for a later packed worldModel self-reference.
    LoadModelArray(weapon->gunXModel, b + 4u, 16u);
    LoadModel(weapon->handXModel, static_cast<const std::uint8_t*>(fill.BlockBuffer(8u)));
    LoadStringArray(weapon->szXAnimsRightHanded, b + 12u, ANIM_COUNT);
    LoadStringArray(weapon->szXAnimsLeftHanded, b + 16u, ANIM_COUNT);
    varXString = &weapon->szModeName;
    LoadXString(false);
    LoadScriptStringArray(weapon->notetrackSoundMapKeys, b + 24u, 24u);
    LoadScriptStringArray(weapon->notetrackSoundMapValues, b + 28u, 24u);
    LoadScriptStringArray(weapon->notetrackRumbleMapKeys, b + 32u, 16u);
    LoadScriptStringArray(weapon->notetrackRumbleMapValues, b + 36u, 16u);
    LoadEffect(weapon->viewFlashEffect, b + 72u);
    LoadEffect(weapon->worldFlashEffect, b + 76u);

    for (std::size_t i = 0; i < weapon->sounds.size(); ++i)
        LoadAlias(weapon->sounds[i], b + 80u + i * 4u);
    LoadAliasPointerArray(weapon->bounceSound, b + 272u, SURF_COUNT);
    LoadAliasPointerArray(weapon->rollingSound, b + 276u, SURF_COUNT);
    LoadEffect(weapon->viewShellEjectEffect, b + 280u);
    LoadEffect(weapon->worldShellEjectEffect, b + 284u);
    LoadEffect(weapon->viewLastShotEjectEffect, b + 288u);
    LoadEffect(weapon->worldLastShotEjectEffect, b + 292u);
    LoadMaterial(weapon->reticleCenter, b + 296u);
    LoadMaterial(weapon->reticleSide, b + 300u);
    LoadModelArray(weapon->worldModel, b + 480u, 16u);
    LoadModel(weapon->worldClipModel, b + 484u);
    LoadModel(weapon->rocketModel, b + 488u);
    LoadModel(weapon->knifeModel, b + 492u);
    LoadModel(weapon->worldKnifeModel, b + 496u);
    LoadMaterial(weapon->hudIcon, b + 500u);
    LoadMaterial(weapon->pickupIcon, b + 508u);
    LoadMaterial(weapon->ammoCounterIcon, b + 516u);
    varXString = &weapon->szAmmoName;
    LoadXString(false);
    varXString = &weapon->szClipName;
    LoadXString(false);
    varXString = &weapon->szSharedAmmoCapName;
    LoadXString(false);
    if (weapon->overlay.shader)
        LoadMaterial(weapon->overlay.shader, b + 1016u);
    if (weapon->overlay.shaderLowRes)
        LoadMaterial(weapon->overlay.shaderLowRes, b + 1020u);
    if (weapon->overlay.shaderEMP)
        LoadMaterial(weapon->overlay.shaderEMP, b + 1024u);
    if (weapon->overlay.shaderEMPLowRes)
        LoadMaterial(weapon->overlay.shaderEMPLowRes, b + 1028u);
    weapon->overlay.reticle = U32(b + 1032u);
    weapon->overlay.width = F32(b + 1036u);
    weapon->overlay.height = F32(b + 1040u);
    weapon->overlay.widthSplitscreen = F32(b + 1044u);
    weapon->overlay.heightSplitscreen = F32(b + 1048u);
    weapon->overlay.interfaceType = U32(b + 1052u);
    if (weapon->physCollmap)
    {
        Loader_PhysCollmap loader(m_zone, m_stream, m_context);
        if (auto* info = loader.Load(&weapon->physCollmap))
            m_dependencies.push_back(info);
    }
    LoadModel(weapon->projectileModel, b + 1304u);
    LoadEffect(weapon->projExplosionEffect, b + 1312u);
    LoadEffect(weapon->projDudEffect, b + 1316u);
    LoadAlias(weapon->projExplosionSound, b + 1320u);
    LoadAlias(weapon->projDudSound, b + 1324u);
    LoadFloatArray(weapon->parallelBounce, b + 1352u, SURF_COUNT);
    LoadFloatArray(weapon->perpendicularBounce, b + 1356u, SURF_COUNT);
    LoadEffect(weapon->projTrailEffect, b + 1360u);
    LoadEffect(weapon->projBeaconEffect, b + 1364u);
    LoadEffect(weapon->projIgnitionEffect, b + 1392u);
    LoadAlias(weapon->projIgnitionSound, b + 1396u);
    // TU24 loads each accuracy graph as a pair, name[i] then knots[i] (retail common_mp
    // weapon 10456 has a FOLLOWING second name between the two knot arrays). The knot
    // arrays carry the WeaponDef's own counts (+0x620/+0x622).
    varXString = &weapon->aiVsAiAccuracyGraphName;
    LoadXString(false);
    LoadVec2Array(weapon->originalAiVsAiAccuracyGraphKnots, b + 1560u, U16(b + 1568u));
    varXString = &weapon->aiVsPlayerAccuracyGraphName;
    LoadXString(false);
    LoadVec2Array(weapon->originalAiVsPlayerAccuracyGraphKnots, b + 1564u, U16(b + 1570u));
    varXString = &weapon->szUseHintString;
    LoadXString(false);
    varXString = &weapon->dropHintString;
    LoadXString(false);
    varXString = &weapon->szScript;
    LoadXString(false);
    LoadFloatArray(weapon->locationDamageMultipliers, b + 1720u, HITLOC_COUNT);
    varXString = &weapon->fireRumble;
    LoadXString(false);
    varXString = &weapon->meleeImpactRumble;
    LoadXString(false);
    LoadTracer(weapon->tracerType);
    LoadAlias(weapon->turretOverheatSound, b + 1776u);
    LoadEffect(weapon->turretOverheatEffect, b + 1780u);
    varXString = &weapon->turretBarrelSpinRumble;
    LoadXString(false);
    LoadAlias(weapon->turretBarrelSpinMaxSnd, b + 1800u);
    LoadAliasArray(weapon->turretBarrelSpinUpSnd.data(), b + 1804u, 4u);
    LoadAliasArray(weapon->turretBarrelSpinDownSnd.data(), b + 1820u, 4u);
    LoadAlias(weapon->missileConeSoundAlias, b + 1836u);
    LoadAlias(weapon->missileConeSoundAliasAtBase, b + 1840u);
    LoadModel(weapon->stowOffsetModel, b + 1952u);
}

void Loader_Weapon::LoadStringArray(const char**& values, const std::uint8_t* source, const std::size_t count, const bool registerParent)
{
    if (!values)
        return;
    const auto type = GetZonePointerType(values);
    if (type != ZonePointerType::FOLLOWING)
    {
        values = static_cast<const char**>(m_stream.ConvertOffsetToPointerLookup(values).Expect());
        return;
    }
    values = m_stream.AllocOutOfBlock<const char*>(4u, count ? count : 1u);
    if (registerParent)
        m_stream.AddPointerLookup(&values, source);
    const auto roots = m_stream.LoadWithFill(Bytes(count, 4u));
    m_stream.AddPointerLookup(values, roots.BlockBuffer(0u));
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto* p = static_cast<const std::uint8_t*>(roots.BlockBuffer(i * 4u));
        values[i] = Pointer<const char>(p);
        m_stream.AddPointerLookup(&values[i], p);
        varXString = &values[i];
        LoadXString(false);
    }
}

void Loader_Weapon::LoadScriptStringArray(IW5::ScriptString*& values, const std::uint8_t* source, const std::size_t count, const bool registerParent)
{
    if (!values)
        return;
    if (GetZonePointerType(values) != ZonePointerType::FOLLOWING)
    {
        values = static_cast<IW5::ScriptString*>(m_stream.ConvertOffsetToPointerLookup(values).Expect());
        return;
    }
    values = m_stream.AllocOutOfBlock<IW5::ScriptString>(2u, count ? count : 1u);
    const auto fill = m_stream.LoadWithFill(Bytes(count, 2u));
    if (registerParent)
        m_stream.AddPointerLookup(&values, source);
    m_stream.AddPointerLookup(values, fill.BlockBuffer(0u));
    for (std::size_t i = 0; i < count; ++i)
    {
        values[i] = U16(static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 2u)));
        m_script_strings.push_back(values[i]);
    }
}

void Loader_Weapon::LoadFloatArray(float*& values, const std::uint8_t* source, const std::size_t count)
{
    if (!values)
        return;
    if (GetZonePointerType(values) != ZonePointerType::FOLLOWING)
    {
        values = static_cast<float*>(m_stream.ConvertOffsetToPointerLookup(values).Expect());
        return;
    }
    values = m_stream.AllocOutOfBlock<float>(4u, count ? count : 1u);
    const auto fill = m_stream.LoadWithFill(Bytes(count, 4u));
    m_stream.AddPointerLookup(&values, source);
    m_stream.AddPointerLookup(values, fill.BlockBuffer(0u));
    for (std::size_t i = 0; i < count; ++i)
        values[i] = F32(static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 4u)));
}

void Loader_Weapon::LoadVec2Array(IW5::vec2_t*& values, const std::uint8_t* source, const std::size_t count, const bool registerParent)
{
    if (!values)
        return;
    if (GetZonePointerType(values) != ZonePointerType::FOLLOWING)
    {
        values = static_cast<IW5::vec2_t*>(m_stream.ConvertOffsetToPointerLookup(values).Expect());
        return;
    }
    values = m_stream.AllocOutOfBlock<IW5::vec2_t>(4u, count ? count : 1u);
    const auto fill = m_stream.LoadWithFill(Bytes(count, 8u));
    if (registerParent)
        m_stream.AddPointerLookup(&values, source);
    m_stream.AddPointerLookup(values, fill.BlockBuffer(0u));
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto* p = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 8u));
        values[i].v[0] = F32(p);
        values[i].v[1] = F32(p + 4u);
    }
}

void Loader_Weapon::LoadAlias(WeaponSoundAlias& alias, const std::uint8_t* source)
{
    alias.name = Pointer<WeaponSoundAliasName>(source);
    m_stream.AddPointerLookup(&alias.name, source);
    if (!alias.name)
        return;
    if (U32(source) == FOLLOWING)
    {
        auto* name = m_stream.AllocOutOfBlock<WeaponSoundAliasName>(4u);
        const auto child = m_stream.LoadWithFill(4u);
        name->soundName = Pointer<const char>(static_cast<const std::uint8_t*>(child.BlockBuffer(0u)));
        m_stream.AddPointerLookup(name, child.BlockBuffer(0u));
        m_stream.AddPointerLookup(&name->soundName, child.BlockBuffer(0u));
        alias.name = name;
        varXString = &name->soundName;
        LoadXString(false);
    }
    else
        alias.name = static_cast<WeaponSoundAliasName*>(m_stream.ConvertOffsetToPointerLookup(alias.name).Expect());
}

void Loader_Weapon::LoadAliasArray(WeaponSoundAlias* aliases, const std::uint8_t* source, const std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
        LoadAlias(aliases[i], source + i * 4u);
}

void Loader_Weapon::LoadAliasPointerArray(WeaponSoundAlias*& aliases, const std::uint8_t* source, const std::size_t count)
{
    if (!aliases)
        return;
    if (GetZonePointerType(aliases) != ZonePointerType::FOLLOWING)
    {
        aliases = static_cast<WeaponSoundAlias*>(m_stream.ConvertOffsetToPointerLookup(aliases).Expect());
        return;
    }
    // TU24 aligns a FOLLOWING WeaponSoundAlias pointer array to four bytes.
    m_stream.Alloc(4u);
    const auto roots = m_stream.LoadWithFill(Bytes(count, 4u));
    aliases = m_memory.Alloc<WeaponSoundAlias>(count ? count : 1u);
    m_stream.AddPointerLookup(&aliases, source);
    m_stream.AddPointerLookup(aliases, roots.BlockBuffer(0u));
    for (std::size_t i = 0; i < count; ++i)
        LoadAlias(aliases[i], static_cast<const std::uint8_t*>(roots.BlockBuffer(i * 4u)));
}

void Loader_Weapon::LoadModel(XModel*& model, const std::uint8_t* source)
{
    if (!model)
        return;
    m_stream.AddPointerLookup(&model, source);
    Loader_XModel loader(m_zone, m_stream, m_context);
    if (auto* info = loader.Load(&model); info && std::find(m_dependencies.begin(), m_dependencies.end(), info) == m_dependencies.end())
        m_dependencies.push_back(info);
}

void Loader_Weapon::LoadEffect(FxEffectDef*& effect, const std::uint8_t* source)
{
    if (!effect)
        return;
    m_stream.AddPointerLookup(&effect, source);
    Loader_FxEffectDef loader(m_zone, m_stream, m_context);
    if (auto* info = loader.Load(&effect))
        m_dependencies.push_back(info);
}

void Loader_Weapon::LoadMaterial(Material*& material, const std::uint8_t* source, const bool registerParent)
{
    if (!material)
        return;
    if (registerParent)
        m_stream.AddPointerLookup(&material, source);
    Loader_Material loader(m_zone, m_stream, m_context);
    if (auto* info = loader.Load(&material))
        m_dependencies.push_back(info);
}

void Loader_Weapon::LoadAttachmentArray(WeaponAttachment**& attachments, const std::uint8_t* source, const std::size_t count, const bool registerParent)
{
    if (!attachments)
        return;
    const auto arrayType = GetZonePointerType(attachments);
    if (arrayType != ZonePointerType::FOLLOWING)
    {
        if (arrayType == ZonePointerType::INSERT)
            RejectUnsupportedFollowing("WeaponAttachment array INSERT selector");
        attachments = static_cast<WeaponAttachment**>(m_stream.ConvertOffsetToPointerLookup(attachments).Expect());
        return;
    }
    // TU24 aligns a FOLLOWING attachment pointer array to four bytes.
    m_stream.Alloc(4u);
    const auto fill = m_stream.LoadWithFill(Bytes(count, 4u));
    attachments = m_memory.Alloc<WeaponAttachment*>(count ? count : 1u);
    if (registerParent)
        m_stream.AddPointerLookup(&attachments, source);
    m_stream.AddPointerLookup(attachments, fill.BlockBuffer(0u));
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto* wire = static_cast<const std::uint8_t*>(fill.BlockBuffer(i * 4u));
        attachments[i] = Pointer<WeaponAttachment>(wire);
        m_stream.AddPointerLookup(&attachments[i], wire);
        // Elements are attachment pointers like a top-level one: inline (FOLLOWING/INSERT,
        // body after the whole array; retail common_mp weapon 9690) or an alias whose
        // offset names a slot holding the attachment pointer, so it is dereferenced.
        if (attachments[i])
        {
            Loader_WeaponAttachment loader(m_zone, m_stream, m_context);
            if (auto* info = loader.Load(&attachments[i]); info && std::find(m_dependencies.begin(), m_dependencies.end(), info) == m_dependencies.end())
                m_dependencies.push_back(info);
        }
    }
}
