#include "MaterialConstantZoneStateIW5Xenon.h"

#include "Game/IW5/CommonIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Techset/ShaderConstantTableIW5Xenon.h"
#include "Zone/ZoneRegistry.h"

namespace
{
    constexpr auto SAMPLER_STR = "Sampler";
} // namespace

namespace IW5Xenon
{
    void MaterialConstantZoneState::ExtractNamesFromShader(const void* shader, const size_t shaderSize)
    {
        const auto constants = techset::ReadShaderConstantTableIW5Xenon(static_cast<const std::uint8_t*>(shader), shaderSize);
        if (!constants)
            return;

        for (const auto& constant : *constants)
        {
            if (constant.m_register_set == techset::XenonRegisterSet::SAMPLER)
            {
                if (AddTextureDefName(constant.m_name))
                {
                    const auto samplerPos = constant.m_name.rfind(SAMPLER_STR);
                    if (samplerPos != std::string::npos)
                    {
                        auto nameWithoutSamplerStr = constant.m_name;
                        nameWithoutSamplerStr.erase(samplerPos, std::char_traits<char>::length(SAMPLER_STR));
                        AddTextureDefName(nameWithoutSamplerStr);
                    }
                }
            }
            else
                AddConstantName(constant.m_name);
        }
    }

    void MaterialConstantZoneState::ExtractNamesFromZoneInternal()
    {
        const auto extract = [this](const ShaderLoadDef& program)
        {
            if (program.cachedProgram && program.cachedBytes)
                ExtractNamesFromShader(program.cachedProgram, program.cachedBytes);
        };

        for (const auto* zone : ZoneRegistry::GetRegistryForGame(GameId::IW5XENON)->Zones())
        {
            for (const auto* pixelShaderAsset : zone->m_pools.PoolAssets<AssetPixelShader>())
            {
                const auto* pixelShader = pixelShaderAsset->Asset();
                if (ShouldDumpFromStruct(pixelShader))
                    extract(pixelShader->program);
            }

            // Vertex shaders are not assets on the Xbox 360; they are reached through the technique sets.
            for (const auto* techsetAsset : zone->m_pools.PoolAssets<AssetTechniqueSet>())
            {
                for (const auto* technique : techsetAsset->Asset()->techniques)
                {
                    if (!technique || !ShouldDumpFromStruct(technique))
                        continue;
                    for (auto passIndex = 0u; technique->passArray && passIndex < technique->passCount; passIndex++)
                    {
                        const auto& pass = technique->passArray[passIndex];
                        if (pass.vertexShaderMain && ShouldDumpFromStruct(pass.vertexShaderMain))
                            extract(pass.vertexShaderMain->program);
                        for (const auto* vertexShader : pass.vertexShader)
                        {
                            if (vertexShader && ShouldDumpFromStruct(vertexShader))
                                extract(vertexShader->program);
                        }
                    }
                }
            }
        }
    }

    void MaterialConstantZoneState::AddStaticKnownNames() {}

    unsigned MaterialConstantZoneState::HashString(const std::string& str) const
    {
        return IW5::Common::R_HashString(str.c_str());
    }
} // namespace IW5Xenon
