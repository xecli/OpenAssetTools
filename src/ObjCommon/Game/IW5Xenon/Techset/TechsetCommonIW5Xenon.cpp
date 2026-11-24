#include "TechsetCommonIW5Xenon.h"

#include <algorithm>
#include <format>

namespace
{
    const char* PartExtension(const techset::XenonShaderProgramPart part)
    {
        return part == techset::XenonShaderProgramPart::CACHED ? "cached" : "physical";
    }
} // namespace

namespace techset
{
    std::string GetFileSafeNameIW5Xenon(std::string name)
    {
        std::ranges::replace(name, '*', '_');
        return name;
    }

    std::string GetFileNameForPixelShaderIW5Xenon(const std::string& shaderName, const XenonShaderProgramPart part)
    {
        return std::format("shader_bin/ps_{}.{}.bin", GetFileSafeNameIW5Xenon(shaderName), PartExtension(part));
    }

    std::string GetFileNameForVertexShaderIW5Xenon(const std::string& shaderName, const XenonShaderProgramPart part)
    {
        return std::format("shader_bin/vs_{}.{}.bin", GetFileSafeNameIW5Xenon(shaderName), PartExtension(part));
    }
} // namespace techset
