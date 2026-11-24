#pragma once

#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Game/IW5Xenon/WeaponTypesIW5Xenon.h"
#include "Loading/ContentLoaderBase.h"
#include "Pool/XAssetInfo.h"

#include <cstdint>
#include <vector>

namespace IW5Xenon
{
    // Shared wire helper for the TU24 SoundAliasCustom union, machine routine
    // 0x82315180 -> 0x821A9FA0. It is deliberately not an AssetLoader: it does
    // not register an asset of its own, it advances the enclosing loader's
    // stream and reports the sound name that has to be linked as an indirect
    // asset reference.
    //
    // TU24 semantics (verified from the raw instruction bytes):
    //   outer == 0x00000000  -> null, no stream read.
    //   outer == 0xFFFFFFFF  -> inline: allocate the snd_alias_list_name record,
    //                           read exactly one nested four-byte selector, then
    //                           run the normal XString resolver on soundName.
    //   any other selector   -> packed offset, resolved through the pointer
    //                           lookup map with no stream read. 0xFFFFFFFE
    //                           (INSERT) is NOT special-cased by the machine and
    //                           therefore follows this same packed-offset path.
    //
    // Only the nested name record allocated by the inline path is registered by
    // this helper, because that record is created in the helper's current block.
    // The enclosing union slot belongs to the caller's record and may be in a
    // different block (the Vehicle root is TEMP while this helper runs with
    // VIRTUAL current), so the caller owns that slot's pointer lookup and must
    // register it while its own block is still current.
    class Loader_SndAliasCustom final : public ContentLoaderBase
    {
    public:
        Loader_SndAliasCustom(Zone& zone, ZoneInputStream& stream, LoadContext& context);

        void Load(SoundAliasCustom& value,
                  const std::uint8_t* selector,
                  std::vector<XAssetInfoGeneric*>& dependencies,
                  std::vector<IndirectAssetReference>& indirectAssetReferences);

    private:
        LoadContext& m_context;
    };
} // namespace IW5Xenon
