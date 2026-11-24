#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_MapEnts final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_MapEnts(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::MapEnts>* Load(IW5::MapEnts** asset);

        // ClipMap owns embedded MapEnts records, so it needs the same parser
        // without registering a second top-level asset.
        void LoadEmbedded(IW5::MapEnts*& asset, std::uint32_t selector);

        // AddonMapEnts embeds the same 24-byte MapTriggers record (TU24 0x821C4880).
        void LoadTriggers(IW5::MapTriggers& triggers, const std::uint8_t* wire);
        void BindTriggerPointers(IW5::MapTriggers& triggers, const std::uint8_t* wire);

    private:
        IW5::MapEnts* LoadInline();
        void LoadClientTriggers(IW5::ClientTriggers& triggers, const std::uint8_t* wire);
        void BindClientTriggerPointers(IW5::ClientTriggers& triggers, const std::uint8_t* wire);
        void* ResolveAlias(std::uint32_t selector);
    };
} // namespace IW5Xenon
