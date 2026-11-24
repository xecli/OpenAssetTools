#include "pixelshader_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Utils/Endianness.h"

#include <cassert>
#include <cstring>

using namespace IW5Xenon;

Loader_PixelShader::Loader_PixelShader(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_PIXELSHADER, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<PixelShader>* Loader_PixelShader::Load(PixelShader** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    LoadPointer(asset);

    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_PIXELSHADER, *asset);

    return m_asset_info;
}

void Loader_PixelShader::LoadPointer(PixelShader** asset)
{
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
            uintptr_t insertedLookup = 0u;
            if (pointerType == ZonePointerType::INSERT)
                insertedLookup = m_stream.InsertPointerAliasLookup();

            LoadInline(asset);
            Link(asset);

            if (pointerType == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertedLookup, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
        }
    }

    m_stream.PopBlock();
}

void Loader_PixelShader::LoadInline(PixelShader** asset)
{
    m_stream.Alloc<void>(4u);
    auto* loaded = m_memory.Alloc<PixelShader>();
    const auto fill = m_stream.LoadWithFill(16u);

    std::uint32_t encodedName;
    std::uint32_t encodedCached;
    std::uint32_t encodedPhysical;
    fill.Fill(encodedName, 0u);
    fill.Fill(encodedCached, 4u);
    fill.Fill(encodedPhysical, 8u);
    fill.Fill(loaded->program.cachedBytes, 12u);
    fill.Fill(loaded->program.physicalBytes, 14u);

    encodedName = endianness::FromBigEndian(encodedName);
    encodedCached = endianness::FromBigEndian(encodedCached);
    encodedPhysical = endianness::FromBigEndian(encodedPhysical);
    loaded->program.cachedBytes = endianness::FromBigEndian(loaded->program.cachedBytes);
    loaded->program.physicalBytes = endianness::FromBigEndian(loaded->program.physicalBytes);
    loaded->name = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(encodedName));
    loaded->program.cachedProgram = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(encodedCached));
    loaded->program.physicalProgram = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(encodedPhysical));

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_PIXELSHADER, "pixel shader name pointer", 0);
    LoadProgram(loaded->program);
    m_stream.PopBlock();
    *asset = loaded;
}

void Loader_PixelShader::LoadProgram(ShaderLoadDef& definition)
{
    if (definition.physicalProgram)
    {
        m_stream.PushBlock(XFILE_BLOCK_PHYSICAL);
        definition.physicalProgram = m_stream.Alloc<std::uint8_t>(32u);
        m_stream.Load(definition.physicalProgram, definition.physicalBytes);
        m_stream.PopBlock();
    }

    if (definition.cachedProgram)
    {
        definition.cachedProgram = m_stream.Alloc<std::uint8_t>(4u);
        m_stream.Load(definition.cachedProgram, definition.cachedBytes);
    }
}

XAssetInfo<PixelShader>* Loader_PixelShader::Link(PixelShader** asset)
{
    auto* copy = m_memory.Alloc<PixelShader>();
    std::memcpy(copy, *asset, sizeof(*copy));

    m_asset_info = reinterpret_cast<XAssetInfo<PixelShader>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
