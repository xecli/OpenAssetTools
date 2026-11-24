#pragma once

#include "Material/AbstractMaterialConstantZoneState.h"

#include <string>

namespace IW5Xenon
{
    // Names of material constants and textures, from the constant tables of the zones' shaders.
    class MaterialConstantZoneState final : public AbstractMaterialConstantZoneState
    {
    protected:
        void ExtractNamesFromShader(const void* shader, size_t shaderSize) override;
        void ExtractNamesFromZoneInternal() override;
        void AddStaticKnownNames() override;
        [[nodiscard]] unsigned HashString(const std::string& str) const override;
    };
} // namespace IW5Xenon
