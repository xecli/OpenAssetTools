#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstddef>
#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t MATERIAL_WIRE_SIZE = 0x58u;
    constexpr size_t MATERIAL_TEXTUREDEF_WIRE_SIZE = 12u;
    constexpr size_t MATERIAL_CONSTANTDEF_WIRE_SIZE = 32u;
    constexpr size_t MATERIAL_STATEBITS_WIRE_SIZE = 8u;

    void WriteBE64(void* dest, const size_t offset, const uint64_t value)
    {
        WriteBE32(dest, offset, static_cast<uint32_t>(value >> 32u));
        WriteBE32(dest, offset + 4u, static_cast<uint32_t>(value));
    }
} // namespace

// ============================================================
// Asset pointer helpers — write an asset inline if not yet written
// ============================================================

void ContentWriter::WriteAssetPtr_Material(Material* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<Material*>(ResolveZoneAsset(ptr, ASSET_TYPE_MATERIAL, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_Material(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// Material — 0x58-byte wire root + textures/constants/states
// ============================================================

// Water texture (semantic 11). Mirrors Loader_Material::LoadWater: a 0x48 record in the
// current block (reusable by pointer), then each non-null raster (width*height*4 bytes,
// aligned to four, always a fresh payload), then the image.
void ContentWriter::WriteMaterialWater(Water* water, ZoneOutputOffset slot)
{
    if (!water || !m_stream->ReusableShouldWrite(water, slot))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(water);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(0x48u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, 0x48u);
    WriteBEFloatBits(d, 0x00, water->floatTime);
    WriteBE32(d, 0x10, water->M);
    WriteBE32(d, 0x14, water->N);
    WriteBEFloatBits(d, offsetof(WaterWire, Lx), water->Lx);
    WriteBEFloatBits(d, offsetof(WaterWire, Lz), water->Lz);
    WriteBEFloatBits(d, offsetof(WaterWire, gravity), water->gravity);
    WriteBEFloatBits(d, offsetof(WaterWire, windvel), water->windvel);
    for (size_t i = 0; i < 2u; ++i)
        WriteBEFloatBits(d, offsetof(WaterWire, winddir) + i * 4u, water->winddir[i]);
    WriteBEFloatBits(d, offsetof(WaterWire, amplitude), water->amplitude);
    for (size_t i = 0; i < 4u; ++i)
        WriteBEFloatBits(d, offsetof(WaterWire, codeConstant) + i * 4u, water->codeConstant[i]);
    const auto bytes = static_cast<size_t>(water->M) * water->N * 4u;
    uint8_t* const arrays[] = {water->H0X, water->H0Y, water->wTerm};
    for (size_t i = 0; i < 3u; ++i)
    {
        if (!arrays[i])
            continue;
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x04 + i * 4u));
        m_stream->Align(4);
        m_stream->Write<uint8_t>(arrays[i], bytes);
    }
    WriteAssetPtr_Image(water->image, fill.Offset().AtOffset(0x44));
}

void ContentWriter::WriteAsset_Material(Material* asset)
{
    const auto fill = m_stream->WriteWithFill(MATERIAL_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, MATERIAL_WIRE_SIZE);
    d[offsetof(MaterialWire, gameFlags)] = asset->gameFlags;
    d[offsetof(MaterialWire, sortKey)] = asset->sortKey;
    d[offsetof(MaterialWire, textureAtlasRowCount)] = asset->textureAtlasRowCount;
    d[offsetof(MaterialWire, textureAtlasColumnCount)] = asset->textureAtlasColumnCount;
    WriteBE64(d, offsetof(MaterialWire, drawSurf), asset->drawSurf);
    WriteBE32(d, offsetof(MaterialWire, surfaceTypeBits), asset->surfaceTypeBits);
    WriteBE32(d, offsetof(MaterialWire, infoPadding), asset->infoPadding);
    std::memcpy(d + offsetof(MaterialWire, stateBitsEntry), asset->stateBitsEntry, sizeof(asset->stateBitsEntry));
    d[0x3D] = asset->textureCount;
    d[0x3E] = asset->constantCount;
    d[0x3F] = asset->stateBitsCount;
    d[offsetof(MaterialWire, stateFlags)] = asset->stateFlags;
    d[offsetof(MaterialWire, cameraRegion)] = asset->cameraRegion;
    d[offsetof(MaterialWire, materialType)] = asset->materialType;
    d[0x43] = asset->subMaterialCount;

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    WriteAssetPtr_TechniqueSet(asset->techniqueSet, fill.Offset().AtOffset(0x44));

    // A table shared with a material written before is aliased, as stock zones keep the tables of identical materials.
    if (asset->textures && asset->textureCount > 0 && m_stream->ReusableShouldWrite(asset->textures, fill.Offset().AtOffset(0x48)))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(asset->textures, MATERIAL_TEXTUREDEF_WIRE_SIZE, asset->textureCount);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x48));
        const auto texFill = m_stream->WriteWithFill(static_cast<size_t>(asset->textureCount) * MATERIAL_TEXTUREDEF_WIRE_SIZE);
        auto* texBase = static_cast<uint8_t*>(texFill.Offset().Offset());
        std::memset(texBase, 0, static_cast<size_t>(asset->textureCount) * MATERIAL_TEXTUREDEF_WIRE_SIZE);
        for (uint8_t i = 0; i < asset->textureCount; ++i)
        {
            auto* td = texBase + i * MATERIAL_TEXTUREDEF_WIRE_SIZE;
            const auto& tex = asset->textures[i];
            WriteBE32(td, 0, tex.nameHash);
            td[4] = tex.nameStart;
            td[5] = tex.nameEnd;
            td[6] = tex.samplerState;
            td[7] = tex.semantic;
        }
        for (uint8_t i = 0; i < asset->textureCount; ++i)
        {
            const auto slot = texFill.Offset().AtOffset(i * MATERIAL_TEXTUREDEF_WIRE_SIZE + 8);
            if (asset->textures[i].semantic == 11u)
                WriteMaterialWater(asset->textures[i].u.water, slot);
            else
                WriteAssetPtr_Image(asset->textures[i].u.image, slot);
        }
    }

    if (asset->constants && asset->constantCount > 0 && m_stream->ReusableShouldWrite(asset->constants, fill.Offset().AtOffset(0x4C)))
    {
        m_stream->Align(16);
        m_stream->ReusableAddOffset(asset->constants, MATERIAL_CONSTANTDEF_WIRE_SIZE, asset->constantCount);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x4C));
        for (uint8_t i = 0; i < asset->constantCount; ++i)
        {
            const auto& constant = asset->constants[i];
            uint8_t stored[MATERIAL_CONSTANTDEF_WIRE_SIZE];
            WriteBE32(stored, 0, constant.nameHash);
            std::memcpy(stored + offsetof(MaterialConstantDef, name), constant.name, sizeof(constant.name));
            for (size_t j = 0; j < 4u; ++j)
                WriteBEFloatBits(stored, offsetof(MaterialConstantDef, literal) + j * 4u, constant.literal[j]);
            m_stream->Write<uint8_t>(stored, MATERIAL_CONSTANTDEF_WIRE_SIZE);
        }
    }

    if (asset->states && asset->stateBitsCount > 0 && m_stream->ReusableShouldWrite(asset->states, fill.Offset().AtOffset(0x50)))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(asset->states, MATERIAL_STATEBITS_WIRE_SIZE, asset->stateBitsCount);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x50));
        for (uint8_t i = 0; i < asset->stateBitsCount; ++i)
        {
            uint8_t stored[MATERIAL_STATEBITS_WIRE_SIZE];
            WriteBE32(stored, 0, asset->states[i].loadBits[0]);
            WriteBE32(stored, 4, asset->states[i].loadBits[1]);
            m_stream->Write<uint8_t>(stored, MATERIAL_STATEBITS_WIRE_SIZE);
        }
    }

    if (asset->subMaterialNames && asset->subMaterialCount > 0)
    {
        m_stream->Align(4);
        varXString = asset->subMaterialNames;
        WriteBigEndianXStringArray(true, asset->subMaterialCount);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x54));
    }

    m_stream->PopBlock();

    // The material link callback (TU24 0x821F4410) runs once the material is loaded and takes four bytes per texture.
    if (asset->textureCount > 0)
        CallbackAlloc(4u * asset->textureCount, 4u);
}
