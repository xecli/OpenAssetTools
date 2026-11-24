#pragma once

#include <string>

namespace techset
{
    // Xbox 360 shader programs are stored as two binary files, the cached part (the D3D shader header and constant
    // table) and the physical part (the GPU microcode).
    enum class XenonShaderProgramPart
    {
        CACHED,
        PHYSICAL,
    };

    // Vertex shader variants are named "<shader>*<variant>"; Windows cannot store '*' in a file name, so it is written
    // as '_'.
    std::string GetFileSafeNameIW5Xenon(std::string name);

    std::string GetFileNameForPixelShaderIW5Xenon(const std::string& shaderName, XenonShaderProgramPart part);
    std::string GetFileNameForVertexShaderIW5Xenon(const std::string& shaderName, XenonShaderProgramPart part);
} // namespace techset
