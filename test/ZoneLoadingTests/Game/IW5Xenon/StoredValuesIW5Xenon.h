#pragma once

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// The values of a loaded record written back as the fastfile stores them (big-endian), to compare with the stored bytes.
// Pointer fields are left zero.
namespace IW5Xenon::stored_values
{
    inline void Put16(std::uint8_t* out, const std::uint16_t value)
    {
        out[0] = static_cast<std::uint8_t>(value >> 8u);
        out[1] = static_cast<std::uint8_t>(value);
    }

    inline void Put32(std::uint8_t* out, const std::uint32_t value)
    {
        for (auto i = 0u; i < 4u; i++)
            out[i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
    }

    inline void PutFloat(std::uint8_t* out, const float& value)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        Put32(out, bits);
    }

    inline std::array<std::uint8_t, sizeof(SoundCurveWire)> FromSoundCurve(const IW5Xenon::SoundCurve& curve)
    {
        std::array<std::uint8_t, sizeof(SoundCurveWire)> out{};
        Put16(&out[offsetof(SoundCurveWire, knotCount)], curve.knotCount);
        std::memcpy(&out[offsetof(SoundCurveWire, pad06)], curve.pad06, sizeof(curve.pad06));
        for (auto i = 0u; i < SOUND_CURVE_MAX_KNOTS; i++)
        {
            PutFloat(&out[offsetof(SoundCurveWire, knots) + i * 8u], curve.knots[i][0]);
            PutFloat(&out[offsetof(SoundCurveWire, knots) + i * 8u + 4u], curve.knots[i][1]);
        }
        return out;
    }

    inline std::array<std::uint8_t, sizeof(MaterialWire)> FromMaterial(const IW5Xenon::Material& material)
    {
        std::array<std::uint8_t, sizeof(MaterialWire)> out{};
        out[offsetof(MaterialWire, gameFlags)] = material.gameFlags;
        out[offsetof(MaterialWire, sortKey)] = material.sortKey;
        out[offsetof(MaterialWire, textureAtlasRowCount)] = material.textureAtlasRowCount;
        out[offsetof(MaterialWire, textureAtlasColumnCount)] = material.textureAtlasColumnCount;
        Put32(&out[offsetof(MaterialWire, drawSurf)], static_cast<std::uint32_t>(material.drawSurf >> 32u));
        Put32(&out[offsetof(MaterialWire, drawSurf) + 4u], static_cast<std::uint32_t>(material.drawSurf));
        Put32(&out[offsetof(MaterialWire, surfaceTypeBits)], material.surfaceTypeBits);
        Put32(&out[offsetof(MaterialWire, infoPadding)], material.infoPadding);
        std::memcpy(&out[offsetof(MaterialWire, stateBitsEntry)], material.stateBitsEntry, sizeof(material.stateBitsEntry));
        out[offsetof(MaterialWire, textureCount)] = material.textureCount;
        out[offsetof(MaterialWire, constantCount)] = material.constantCount;
        out[offsetof(MaterialWire, stateBitsCount)] = material.stateBitsCount;
        out[offsetof(MaterialWire, stateFlags)] = material.stateFlags;
        out[offsetof(MaterialWire, cameraRegion)] = material.cameraRegion;
        out[offsetof(MaterialWire, materialType)] = material.materialType;
        out[offsetof(MaterialWire, subMaterialCount)] = material.subMaterialCount;
        return out;
    }

    inline std::array<std::uint8_t, sizeof(WaterWire)> FromWater(const IW5Xenon::Water& water)
    {
        std::array<std::uint8_t, sizeof(WaterWire)> out{};
        PutFloat(&out[offsetof(WaterWire, floatTime)], water.floatTime);
        Put32(&out[offsetof(WaterWire, M)], water.M);
        Put32(&out[offsetof(WaterWire, N)], water.N);
        PutFloat(&out[offsetof(WaterWire, Lx)], water.Lx);
        PutFloat(&out[offsetof(WaterWire, Lz)], water.Lz);
        PutFloat(&out[offsetof(WaterWire, gravity)], water.gravity);
        PutFloat(&out[offsetof(WaterWire, windvel)], water.windvel);
        for (auto i = 0u; i < 2u; i++)
            PutFloat(&out[offsetof(WaterWire, winddir) + i * 4u], water.winddir[i]);
        PutFloat(&out[offsetof(WaterWire, amplitude)], water.amplitude);
        for (auto i = 0u; i < 4u; i++)
            PutFloat(&out[offsetof(WaterWire, codeConstant) + i * 4u], water.codeConstant[i]);
        return out;
    }

    inline std::array<std::uint8_t, sizeof(MaterialConstantDef)> FromConstant(const MaterialConstantDef& constant)
    {
        std::array<std::uint8_t, sizeof(MaterialConstantDef)> out{};
        Put32(&out[0], constant.nameHash);
        std::memcpy(&out[offsetof(MaterialConstantDef, name)], constant.name, sizeof(constant.name));
        for (auto i = 0u; i < 4u; i++)
            PutFloat(&out[offsetof(MaterialConstantDef, literal) + i * 4u], constant.literal[i]);
        return out;
    }

    inline std::array<std::uint8_t, sizeof(MaterialStateBits)> FromStateBits(const MaterialStateBits& stateBits)
    {
        std::array<std::uint8_t, sizeof(MaterialStateBits)> out{};
        Put32(&out[0], stateBits.loadBits[0]);
        Put32(&out[4], stateBits.loadBits[1]);
        return out;
    }

    // Whether the model values equal the stored record, its pointer words aside.
    inline bool XModelMatchesStored(const XModel& model, const std::uint8_t* stored)
    {
        std::uint8_t expected[xmodel_record::RECORD_SIZE];
        std::memcpy(expected, stored, sizeof(expected));
        for (const auto offset : {0x00u, 0x24u, 0x28u, 0x2Cu, 0x30u, 0x34u, 0x38u, 0x3Cu,  0x48u,  0x64u, 0x70u,
                                  0x8Cu, 0x98u, 0xB4u, 0xC0u, 0xDCu, 0xE4u, 0xF0u, 0x110u, 0x118u, 0x11Cu})
            std::memset(expected + offset, 0, 4u);
        std::uint8_t values[xmodel_record::RECORD_SIZE];
        xmodel_record::WriteValues(model, values);
        return std::memcmp(values, expected, sizeof(values)) == 0;
    }
} // namespace IW5Xenon::stored_values
