#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/AudioTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_SoundCurve final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_SoundCurve(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<SoundCurve>* Load(SoundCurve** asset);

    private:
        void LoadInline(SoundCurve** asset);
        XAssetInfo<SoundCurve>* m_asset_info;
    };
} // namespace IW5Xenon
