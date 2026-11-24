#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    // TU24 AddonMapEnts (Spec Ops entity and collision additions): a 52-byte root in TEMP, then in
    // VIRTUAL the name, the entity string, the MapTriggers arrays, an optional ClipInfo, the cmodels
    // with their ClipInfo records and the raw 56-byte brush models.
    class Loader_AddonMapEnts final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_AddonMapEnts(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<AddonMapEnts>* Load(AddonMapEnts** asset);

    private:
        void LoadInline(AddonMapEnts** asset);

        XAssetInfo<AddonMapEnts>* m_asset_info;
    };
} // namespace IW5Xenon
