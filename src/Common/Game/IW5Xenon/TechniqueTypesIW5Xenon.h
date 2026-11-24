#pragma once

#include "Game/IW5Xenon/ShaderTypesIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    constexpr auto VERTEX_DECLARATION_STREAM_COUNT = 13u;

    struct MaterialStreamRouting
    {
        std::uint8_t source;
        std::uint8_t dest;
    };

    // The game's MaterialVertexDeclaration as the fastfile stores it. The routing pairs share their place with the
    // D3D declarations the game creates at run time, which reach further than the pairs: the bytes after the pairs
    // (runtimeDeclarations) belong to those only and are kept as stored.
    struct VertexDeclaration
    {
        std::uint8_t streamCount;
        std::uint8_t hasOptionalSource;
        std::uint8_t pad02[2];
        MaterialStreamRouting routing[VERTEX_DECLARATION_STREAM_COUNT];
        std::uint8_t runtimeDeclarations[58];
    };

    struct ShaderArgumentCodeConst
    {
        std::uint16_t index;
        std::uint8_t firstRow;
        std::uint8_t rowCount;
    };

    union ShaderArgumentDef
    {
        const float (*literalConst)[4];
        ShaderArgumentCodeConst codeConst;
        std::uint32_t codeSampler;
        std::uint32_t nameHash;
    };

    struct ShaderArgument
    {
        std::uint16_t type;
        std::uint16_t dest;
        ShaderArgumentDef u;
    };

    struct MaterialPass
    {
        VertexDeclaration* vertexDecl;
        VertexShader* vertexShader[21];
        VertexShader* vertexShaderMain;
        PixelShader* pixelShader;
        std::uint8_t perPrimArgCount;
        std::uint8_t perObjArgCount;
        std::uint8_t stableArgCount;
        std::uint8_t customSamplerFlags;
        std::uint8_t precompiledIndex;
        std::uint8_t opaque65To67[3];
        ShaderArgument* args;
    };

    struct MaterialTechnique
    {
        const char* name;
        std::uint16_t flags;
        std::uint16_t passCount;
        MaterialPass* passArray;
    };

    struct TechniqueSet
    {
        const char* name;
        std::uint8_t worldVertFormat;
        std::uint8_t unused[3];
        TechniqueSet* remappedTechniqueSet;
        MaterialTechnique* techniques[37];
    };

    static_assert(sizeof(MaterialStreamRouting) == 2u);
    static_assert(sizeof(VertexDeclaration) == 88u);
    static_assert(offsetof(VertexDeclaration, hasOptionalSource) == 0x01u);
    static_assert(offsetof(VertexDeclaration, routing) == 0x04u);
    static_assert(offsetof(VertexDeclaration, runtimeDeclarations) == 0x1Eu);
    static_assert(sizeof(ShaderArgumentCodeConst) == 4u);
    static_assert(sizeof(ShaderArgument) == (sizeof(void*) == 4 ? 8u : 16u));
} // namespace IW5Xenon
