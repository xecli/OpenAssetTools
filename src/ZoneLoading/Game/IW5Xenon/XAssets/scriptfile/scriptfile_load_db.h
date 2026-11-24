#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_ScriptFile final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_ScriptFile(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::ScriptFile>* Load(IW5::ScriptFile** asset);

    private:
        void LoadStructure(IW5::ScriptFile& asset);
        void LoadBody(IW5::ScriptFile& asset);
        void LoadPointer(IW5::ScriptFile** asset);
        XAssetInfo<IW5::ScriptFile>* Link(IW5::ScriptFile** asset);

        XAssetInfo<IW5::ScriptFile>* m_asset_info;
    };
} // namespace IW5Xenon
