#include "sndaliascustom_load_db.h"

#include "Game/IW5Xenon/AudioTypesIW5Xenon.h"

#include <algorithm>
#include <cstring>

using namespace IW5Xenon;

namespace
{
    constexpr std::uint32_t FOLLOWING = 0xFFFFFFFFu;

    std::uint32_t U32(const std::uint8_t* p)
    {
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    template<typename T> T* Pointer(const std::uint8_t* p)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(U32(p)));
    }
} // namespace

Loader_SndAliasCustom::Loader_SndAliasCustom(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : ContentLoaderBase(zone, stream),
      m_context(context)
{
}

void Loader_SndAliasCustom::Load(SoundAliasCustom& value,
                                 const std::uint8_t* selector,
                                 std::vector<XAssetInfoGeneric*>& dependencies,
                                 std::vector<IndirectAssetReference>& indirectAssetReferences)
{
    const auto outer = U32(selector);
    std::memcpy(value.source.data(), selector, value.source.size());
    value.name = nullptr;
    value.sound = nullptr;

    // The outer selector was already consumed as part of the enclosing record,
    // so the machine helper is invoked with the read flag cleared. Only 0 and
    // 0xFFFFFFFF branch; every other value is a packed offset.
    if (outer == 0u)
        return;

    if (outer == FOLLOWING)
    {
        auto* name = m_stream.AllocOutOfBlock<SoundAliasCustomName>(4u);
        // The enclosing union slot is deliberately not registered here. The
        // machine rewrites that slot in place, but the slot belongs to the
        // caller's record and may live in a different block than this helper's
        // current block (the Vehicle root is TEMP while the child fixups run
        // with VIRTUAL current). Registering it here would compute a zone
        // pointer from the wrong block, so the caller owns that lookup and must
        // add it while its own block is still current.

        // The nested four-byte selector is the only real read of this routine
        // (0x823151A8 clears the outer read; the -1 branch calls XString with
        // the read flag set).
        const auto nested = m_stream.LoadWithFill(4u);
        const auto* nestedBytes = static_cast<const std::uint8_t*>(nested.BlockBuffer(0u));
        std::memcpy(name->source.data(), nestedBytes, name->source.size());
        name->soundName = Pointer<const char>(nestedBytes);
        m_stream.AddPointerLookup(name, nested.BlockBuffer(0u));
        value.name = name;
        varXString = &name->soundName;
        LoadXString(false);
    }
    else
    {
        // Packed pointer (value - 1): block index in the top four bits, offset
        // in the low 28. This covers 0xFFFFFFFE as well; the machine does not
        // treat INSERT specially here and reads no further stream bytes.
        value.name = static_cast<SoundAliasCustomName*>(m_stream.ConvertOffsetToPointerLookup(Pointer<void>(selector)).Expect());
    }

    if (!value.name || !value.name->soundName)
        return;

    IndirectAssetReference soundReference(ASSET_TYPE_SOUND, value.name->soundName);
    if (std::find(indirectAssetReferences.begin(), indirectAssetReferences.end(), soundReference) == indirectAssetReferences.end())
        indirectAssetReferences.push_back(soundReference);

    auto* soundInfo = m_zone.m_pools.GetAsset(ASSET_TYPE_SOUND, value.name->soundName);
    if (soundInfo)
    {
        auto* typed = static_cast<XAssetInfo<Sound>*>(soundInfo);
        value.sound = typed->Asset();
        // Several union slots can resolve to the same sound name; link it once.
        if (std::find(dependencies.begin(), dependencies.end(), soundInfo) == dependencies.end())
            dependencies.push_back(soundInfo);
    }
}
