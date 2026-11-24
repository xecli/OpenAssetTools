#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/ShaderTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_PixelShader final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_PixelShader(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<PixelShader>* Load(PixelShader** asset);

    private:
        void LoadPointer(PixelShader** asset);
        void LoadInline(PixelShader** asset);
        void LoadProgram(ShaderLoadDef& definition);
        XAssetInfo<PixelShader>* Link(PixelShader** asset);

        XAssetInfo<PixelShader>* m_asset_info;
    };
} // namespace IW5Xenon
