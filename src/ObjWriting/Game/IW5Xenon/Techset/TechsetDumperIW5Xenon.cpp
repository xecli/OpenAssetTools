#include "TechsetDumperIW5Xenon.h"

#include "Game/IW5Xenon/Techset/TechsetCommonIW5Xenon.h"
#include "Game/IW5Xenon/Techset/TechsetConstantsIW5Xenon.h"
#include "Techset/TechsetCommon.h"

#include <algorithm>
#include <format>
#include <ostream>

using namespace IW5Xenon;

namespace
{
    const char* AssetName(const char* input)
    {
        if (input && input[0] == ',')
            return &input[1];
        return input;
    }

    void WriteBytes(std::ostream& stream, const std::uint8_t* bytes, const size_t count)
    {
        for (auto i = 0u; i < count; i++)
            stream << std::format("{:02x}", bytes[i]);
    }

    void WriteArgument(std::ostream& stream, const ShaderArgument& argument)
    {
        stream << std::format("        arg type {} dest {}", argument.type, argument.dest);
        // Argument types 1 and 8 point to a literal vector, 4 and 6 name a code constant; the others
        // carry a code sampler or a material constant or texture name hash.
        if (argument.type == 1u || argument.type == 8u)
        {
            if (argument.u.literalConst)
            {
                const auto& literal = *argument.u.literalConst;
                stream << std::format(" literal {} {} {} {}", literal[0], literal[1], literal[2], literal[3]);
            }
        }
        else if (argument.type == 4u || argument.type == 6u)
            stream << std::format(" codeConst {} rows {}..{}",
                                  argument.u.codeConst.index,
                                  argument.u.codeConst.firstRow,
                                  argument.u.codeConst.firstRow + argument.u.codeConst.rowCount);
        else
            stream << std::format(" value {:#010x}", argument.u.nameHash);
        stream << ";\n";
    }
} // namespace

namespace techset
{
    void DumpXenonShaderProgram(AssetDumpingContext& context, const std::string& fileNameBase, const ShaderLoadDef& program)
    {
        if (program.cachedProgram && program.cachedBytes)
        {
            if (const auto file = context.OpenAssetFile(std::format("shader_bin/{}.cached.bin", GetFileSafeNameIW5Xenon(fileNameBase))))
                file->write(reinterpret_cast<const char*>(program.cachedProgram), program.cachedBytes);
        }
        if (program.physicalProgram && program.physicalBytes)
        {
            if (const auto file = context.OpenAssetFile(std::format("shader_bin/{}.physical.bin", GetFileSafeNameIW5Xenon(fileNameBase))))
                file->write(reinterpret_cast<const char*>(program.physicalProgram), program.physicalBytes);
        }
        // A shader without any program (null.hlsl) still gets an empty file, so that it can be loaded back.
        if (!(program.cachedProgram && program.cachedBytes) && !(program.physicalProgram && program.physicalBytes))
        {
            const auto file = context.OpenAssetFile(std::format("shader_bin/{}.cached.bin", GetFileSafeNameIW5Xenon(fileNameBase)));
            (void)file;
        }
    }

    void PixelShaderDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetPixelShader::Type>& asset)
    {
        DumpXenonShaderProgram(context, std::format("ps_{}", AssetName(asset.Asset()->name)), asset.Asset()->program);
    }

    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetTechniqueSet::Type>& asset)
    {
        const auto& techset = *asset.Asset();
        const auto techsetFile = context.OpenAssetFile(GetFileNameForTechsetName(AssetName(techset.name)));
        if (!techsetFile)
            return;

        auto& out = *techsetFile;
        out << std::format("// worldVertFormat {}\n", techset.worldVertFormat);
        if (techset.remappedTechniqueSet && techset.remappedTechniqueSet->name)
            out << std::format("// remapped to {}\n", AssetName(techset.remappedTechniqueSet->name));

        for (auto type = 0u; type < TECHNIQUE_COUNT; type++)
        {
            const auto* technique = techset.techniques[type];
            if (!technique || !technique->name)
                continue;

            out << std::format("\"{}\":\n    {};\n\n", techniqueTypeNames[type], technique->name);
            if (!m_dumped_techniques.emplace(technique->name).second)
                continue;

            const auto techniqueFile = context.OpenAssetFile(GetFileNameForTechniqueName(technique->name));
            if (!techniqueFile)
                continue;

            auto& tech = *techniqueFile;
            tech << std::format("flags {:#06x};\n", technique->flags);
            for (auto passIndex = 0u; passIndex < technique->passCount; passIndex++)
            {
                const auto& pass = technique->passArray[passIndex];
                tech << "{\n";
                if (pass.vertexShaderMain && pass.vertexShaderMain->name)
                    tech << std::format("    vertexShader \"{}\";\n", pass.vertexShaderMain->name);
                for (auto i = 0u; i < 21u; i++)
                {
                    if (pass.vertexShader[i] && pass.vertexShader[i]->name)
                        tech << std::format("    vertexShader[{}] \"{}\";\n", i, pass.vertexShader[i]->name);
                }
                if (pass.pixelShader && pass.pixelShader->name)
                    tech << std::format("    pixelShader \"{}\";\n", AssetName(pass.pixelShader->name));
                if (pass.vertexDecl)
                {
                    tech << "    vertexDecl ";
                    WriteBytes(tech, reinterpret_cast<const std::uint8_t*>(pass.vertexDecl), sizeof(*pass.vertexDecl));
                    tech << ";\n";
                }
                tech << std::format("    perPrimArgs {}; perObjArgs {}; stableArgs {}; customSamplerFlags {:#04x}; precompiledIndex {};\n",
                                    pass.perPrimArgCount,
                                    pass.perObjArgCount,
                                    pass.stableArgCount,
                                    pass.customSamplerFlags,
                                    pass.precompiledIndex);
                if (pass.opaque65To67[0] || pass.opaque65To67[1] || pass.opaque65To67[2])
                {
                    tech << "    opaque65To67 ";
                    WriteBytes(tech, pass.opaque65To67, sizeof(pass.opaque65To67));
                    tech << ";\n";
                }
                const auto argCount = static_cast<unsigned>(pass.perPrimArgCount) + pass.perObjArgCount + pass.stableArgCount;
                if (pass.args)
                {
                    for (auto i = 0u; i < argCount; i++)
                        WriteArgument(tech, pass.args[i]);
                }
                tech << "}\n";

                const VertexShader* shaders[22]{pass.vertexShaderMain};
                for (auto i = 0u; i < 21u; i++)
                    shaders[i + 1u] = pass.vertexShader[i];
                for (const auto* shader : shaders)
                {
                    if (shader && shader->name && m_dumped_vertex_shaders.emplace(shader->name).second)
                        DumpXenonShaderProgram(context, std::format("vs_{}", shader->name), shader->program);
                }
            }
        }
    }
} // namespace techset
