#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <set>
#include <string>

namespace techset
{
    // Writes Xbox 360 shader programs as they are stored: each program's cached part (the D3D shader
    // header and constant table) and physical part (the GPU microcode) as separate binary files.
    void DumpXenonShaderProgram(AssetDumpingContext& context, const std::string& fileNameBase, const IW5Xenon::ShaderLoadDef& program);

    class PixelShaderDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetPixelShader>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetPixelShader::Type>& asset) override;
    };

    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetTechniqueSet>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetTechniqueSet::Type>& asset) override;

    private:
        std::set<std::string> m_dumped_techniques;
        std::set<std::string> m_dumped_vertex_shaders;
    };
} // namespace techset
