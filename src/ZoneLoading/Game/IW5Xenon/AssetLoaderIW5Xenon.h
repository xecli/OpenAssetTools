#pragma once

#include "Game/IW5Xenon/LoadContextIW5Xenon.h"
#include "Loading/AssetLoader.h"

namespace IW5Xenon
{
    // Base class of the hand-written Xbox 360 asset loaders.
    // It behaves like the generic AssetLoader and additionally carries the per-zone LoadContext.
    class AssetLoaderIW5Xenon : public AssetLoader
    {
    protected:
        AssetLoaderIW5Xenon(const asset_type_t assetType, Zone& zone, ZoneInputStream& stream, LoadContext& context)
            : AssetLoader(assetType, zone, stream),
              m_context(context)
        {
        }

        LoadContext& m_context;
    };
} // namespace IW5Xenon
