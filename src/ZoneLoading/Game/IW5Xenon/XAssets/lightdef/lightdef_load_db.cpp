#include "lightdef_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/image/image_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>

using namespace IW5Xenon;

namespace
{
    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    template<typename T> T* Pointer(const std::uint8_t* bytes)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(ReadU32(bytes)));
    }
} // namespace

Loader_LightDef::Loader_LightDef(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_LIGHT_DEF, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<LightDef>* Loader_LightDef::Load(LightDef** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto type = GetZonePointerType(*asset);
        if (type == ZonePointerType::FOLLOWING || type == ZonePointerType::INSERT)
        {
            const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
            LoadInline(asset);
            if (type == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_LIGHT_DEF, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_LightDef::LoadInline(LightDef** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<LightDef>(4u);
    const auto fill = m_stream.LoadWithFill(sizeof(LightDefWire));
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    loaded->name = Pointer<const char>(bytes);
    loaded->attenuation = Pointer<Image>(bytes + 4u);
    std::memcpy(loaded->opaque08, bytes + 8u, 4u);
    loaded->cucoloris = Pointer<Image>(bytes + 12u);
    std::memcpy(loaded->opaque10, bytes + 16u, 4u);
    loaded->word14 = ReadU32(bytes + 20u);
    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->attenuation, fill.BlockBuffer(4u));
    m_stream.AddPointerLookup(&loaded->cucoloris, fill.BlockBuffer(12u));
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_LIGHT_DEF, "LightDef name pointer", 0);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);
    Loader_Image imageLoader(m_zone, m_stream, m_context);
    std::vector<XAssetInfoGeneric*> dependencies;
    // TU24's two eight-byte substructure reads use atStart=0: the root already
    // contains them, so only the two Image pointer helpers consume children.
    for (auto** image : {&loaded->attenuation, &loaded->cucoloris})
    {
        auto* info = imageLoader.Load(image);
        if (*image && !info)
            throw InvalidAssetLengthException(ASSET_TYPE_LIGHT_DEF, "unregistered Image dependency", -1);
        if (info && std::find(dependencies.begin(), dependencies.end(), info) == dependencies.end())
            dependencies.push_back(info);
    }
    m_stream.PopBlock();
    auto* copy = m_memory.Alloc<LightDef>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<LightDef>*>(LinkAsset(copy->name, copy, std::move(dependencies), {}, {}));
    *asset = m_asset_info->Asset();
}
