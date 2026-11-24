#pragma once

#include "Game/IW5Xenon/ImageTypesIW5Xenon.h"
#include "Game/IW5Xenon/TechniqueTypesIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // The game's water_t. The three rasters hold M * N floats each, kept big-endian as stored.
    struct Water
    {
        float floatTime;
        std::uint8_t* H0X;
        std::uint8_t* H0Y;
        std::uint8_t* wTerm;
        std::uint32_t M;
        std::uint32_t N;
        float Lx;
        float Lz;
        float gravity;
        float windvel;
        float winddir[2];
        float amplitude;
        float codeConstant[4];
        Image* image;
    };

    struct MaterialTextureDef
    {
        std::uint32_t nameHash;
        std::uint8_t nameStart;
        std::uint8_t nameEnd;
        std::uint8_t samplerState;
        std::uint8_t semantic;

        union
        {
            Image* image;
            Water* water;
            void* data;
        } u;
    };

    // Same layout as stored; the hash and the literal are held in host byte order.
    struct MaterialConstantDef
    {
        std::uint32_t nameHash;
        char name[12];
        float literal[4];
    };

    // The game's GfxStateBits, in host byte order.
    struct MaterialStateBits
    {
        std::uint32_t loadBits[2];
    };

    // The game's Material, with its MaterialInfo inlined. Values are held in host byte order.
    struct Material
    {
        const char* name;
        std::uint8_t gameFlags;
        std::uint8_t sortKey;
        std::uint8_t textureAtlasRowCount;
        std::uint8_t textureAtlasColumnCount;
        std::uint64_t drawSurf;
        std::uint32_t surfaceTypeBits;
        // The four bytes the game's MaterialInfo leaves after surfaceTypeBits (it is aligned to eight).
        std::uint32_t infoPadding;
        std::uint8_t stateBitsEntry[37];
        std::uint8_t textureCount;
        std::uint8_t constantCount;
        std::uint8_t stateBitsCount;
        std::uint8_t stateFlags;
        std::uint8_t cameraRegion;
        std::uint8_t materialType;
        std::uint8_t subMaterialCount;
        TechniqueSet* techniqueSet;
        MaterialTextureDef* textures;
        MaterialConstantDef* constants;
        MaterialStateBits* states;
        const char** subMaterialNames;
    };

    // Fixed 32-bit layouts as the fastfile stores them (big-endian).
    struct WaterWire
    {
        float floatTime;
        std::uint32_t H0X;
        std::uint32_t H0Y;
        std::uint32_t wTerm;
        std::uint32_t M;
        std::uint32_t N;
        float Lx;
        float Lz;
        float gravity;
        float windvel;
        float winddir[2];
        float amplitude;
        float codeConstant[4];
        std::uint32_t image;
    };

    struct MaterialTextureDefWire
    {
        std::uint32_t nameHash;
        std::uint8_t nameStart;
        std::uint8_t nameEnd;
        std::uint8_t samplerState;
        std::uint8_t semantic;
        std::uint32_t u;
    };

    struct MaterialWire
    {
        std::uint32_t name;
        std::uint8_t gameFlags;
        std::uint8_t sortKey;
        std::uint8_t textureAtlasRowCount;
        std::uint8_t textureAtlasColumnCount;
        std::uint64_t drawSurf;
        std::uint32_t surfaceTypeBits;
        std::uint32_t infoPadding;
        std::uint8_t stateBitsEntry[37];
        std::uint8_t textureCount;
        std::uint8_t constantCount;
        std::uint8_t stateBitsCount;
        std::uint8_t stateFlags;
        std::uint8_t cameraRegion;
        std::uint8_t materialType;
        std::uint8_t subMaterialCount;
        std::uint32_t techniqueSet;
        std::uint32_t textures;
        std::uint32_t constants;
        std::uint32_t states;
        std::uint32_t subMaterialNames;
    };

    static_assert(sizeof(WaterWire) == 0x48u);
    static_assert(offsetof(WaterWire, H0X) == 0x04u);
    static_assert(offsetof(WaterWire, M) == 0x10u);
    static_assert(offsetof(WaterWire, Lx) == 0x18u);
    static_assert(offsetof(WaterWire, winddir) == 0x28u);
    static_assert(offsetof(WaterWire, amplitude) == 0x30u);
    static_assert(offsetof(WaterWire, codeConstant) == 0x34u);
    static_assert(offsetof(WaterWire, image) == 0x44u);
    static_assert(sizeof(MaterialTextureDefWire) == 12u);
    static_assert(offsetof(MaterialTextureDefWire, nameStart) == 0x4u);
    static_assert(offsetof(MaterialTextureDefWire, samplerState) == 0x6u);
    static_assert(offsetof(MaterialTextureDefWire, u) == 0x8u);
    static_assert(sizeof(MaterialConstantDef) == 32u);
    static_assert(offsetof(MaterialConstantDef, name) == 0x4u);
    static_assert(offsetof(MaterialConstantDef, literal) == 0x10u);
    static_assert(sizeof(MaterialStateBits) == 8u);
    static_assert(sizeof(MaterialWire) == 0x58u);
    static_assert(offsetof(MaterialWire, gameFlags) == 0x04u);
    static_assert(offsetof(MaterialWire, drawSurf) == 0x08u);
    static_assert(offsetof(MaterialWire, surfaceTypeBits) == 0x10u);
    static_assert(offsetof(MaterialWire, infoPadding) == 0x14u);
    static_assert(offsetof(MaterialWire, stateBitsEntry) == 0x18u);
    static_assert(offsetof(MaterialWire, textureCount) == 0x3Du);
    static_assert(offsetof(MaterialWire, stateFlags) == 0x40u);
    static_assert(offsetof(MaterialWire, subMaterialCount) == 0x43u);
    static_assert(offsetof(MaterialWire, techniqueSet) == 0x44u);
    static_assert(offsetof(MaterialWire, subMaterialNames) == 0x54u);
    static_assert(offsetof(MaterialTextureDef, semantic) == 0x7u);
} // namespace IW5Xenon
