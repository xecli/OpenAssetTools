#include "MapEntsDumperIW5Xenon.h"

#include "Maps/MapEntsCommon.h"

#include <algorithm>

using namespace IW5Xenon;

namespace map_ents
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetClipMap::Type>& asset)
    {
        const auto* mapEnts = asset.Asset()->mapEnts;
        if (!mapEnts || !mapEnts->entityString)
            return;

        const auto assetFile = context.OpenAssetFile(GetEntsFileNameForAssetName(mapEnts->name ? mapEnts->name : asset.m_name));

        if (!assetFile)
            return;

        auto& stream = *assetFile;
        stream.write(mapEnts->entityString, std::max(mapEnts->numEntityChars - 1, 0));
    }
} // namespace map_ents
