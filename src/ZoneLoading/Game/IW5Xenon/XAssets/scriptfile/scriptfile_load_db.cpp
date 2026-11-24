#include "scriptfile_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>

using namespace IW5Xenon;

Loader_ScriptFile::Loader_ScriptFile(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_SCRIPTFILE, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::ScriptFile>* Loader_ScriptFile::Load(IW5::ScriptFile** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    LoadPointer(asset);

    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_SCRIPTFILE, *asset);

    return m_asset_info;
}

void Loader_ScriptFile::LoadStructure(IW5::ScriptFile& asset)
{
#ifdef ARCH_x86
    m_stream.Load(&asset);
#else
    const auto fill = m_stream.LoadWithFill(24u);
    fill.FillPtr(asset.name, 0u);
    fill.Fill(asset.compressedLen, 4u);
    fill.Fill(asset.len, 8u);
    fill.Fill(asset.bytecodeLen, 12u);
    fill.FillPtr(asset.buffer, 16u);
    fill.FillPtr(asset.bytecode, 20u);
#endif

    EndianSwapScriptFile(asset);

    if (asset.compressedLen < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_SCRIPTFILE, "compressed length", asset.compressedLen);
    if (asset.len < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_SCRIPTFILE, "uncompressed length", asset.len);
    if (asset.bytecodeLen < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_SCRIPTFILE, "bytecode length", asset.bytecodeLen);
}

void Loader_ScriptFile::LoadBody(IW5::ScriptFile& asset)
{
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);

    varXString = &asset.name;
    LoadXString(false);

    m_stream.PushBlock(XFILE_BLOCK_SCRIPT);
    if (asset.buffer)
    {
        asset.buffer = m_stream.Alloc<const char>(1u);
        m_stream.Load(asset.buffer, static_cast<size_t>(asset.compressedLen));
    }
    m_stream.PopBlock();

    m_stream.PushBlock(XFILE_BLOCK_SCRIPT);
    if (asset.bytecode)
    {
        asset.bytecode = m_stream.Alloc<unsigned char>(32u);
        m_stream.Load(asset.bytecode, static_cast<size_t>(asset.bytecodeLen));
    }
    m_stream.PopBlock();

    m_stream.PopBlock();
}

void Loader_ScriptFile::LoadPointer(IW5::ScriptFile** asset)
{
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
#ifdef ARCH_x86
            *asset = m_stream.Alloc<IW5::ScriptFile>(4u);
#else
            *asset = m_stream.AllocOutOfBlock<IW5::ScriptFile>(4u);
#endif

            IW5::ScriptFile** inserted = nullptr;
#ifndef ARCH_x86
            uintptr_t insertedLookup = 0;
#endif
            if (pointerType == ZonePointerType::INSERT)
#ifdef ARCH_x86
                inserted = m_stream.InsertPointerNative<IW5::ScriptFile>();
#else
                insertedLookup = m_stream.InsertPointerAliasLookup();
#endif

            LoadStructure(**asset);
            LoadBody(**asset);
            Link(asset);

            if (inserted)
                *inserted = *asset;
#ifndef ARCH_x86
            if (pointerType == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertedLookup, *asset);
#endif
        }
        else
        {
#ifdef ARCH_x86
            *asset = m_stream.ConvertOffsetToAliasNative(*asset);
#else
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
#endif
        }
    }

    m_stream.PopBlock();
}

XAssetInfo<IW5::ScriptFile>* Loader_ScriptFile::Link(IW5::ScriptFile** asset)
{
    auto* copy = m_zone.Memory().Alloc<IW5::ScriptFile>();
    std::memcpy(copy, *asset, sizeof(*copy));

    m_asset_info = reinterpret_cast<XAssetInfo<IW5::ScriptFile>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
