#include "material_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/image/image_load_db.h"
#include "Game/IW5Xenon/XAssets/techniqueset/techniqueset_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstddef>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <unordered_set>

using namespace IW5Xenon;

namespace
{
    constexpr size_t MATERIAL_WIRE_SIZE = 0x58u;
    constexpr size_t TEXTURE_WIRE_SIZE = 0x0Cu;
    constexpr size_t CONSTANT_WIRE_SIZE = 0x20u;
    constexpr size_t STATE_WIRE_SIZE = 0x08u;
    constexpr size_t WATER_WIRE_SIZE = 0x48u;
    constexpr std::uint32_t FOLLOWING = 0xFFFFFFFFu;

    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    std::uint64_t ReadU64(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint64_t>(ReadU32(bytes)) << 32u) | ReadU32(bytes + 4u);
    }

    // Copies the bits, so a value that is not a number is kept exactly.
    void ReadFloat(float& out, const std::uint8_t* bytes)
    {
        const auto bits = ReadU32(bytes);
        std::memcpy(&out, &bits, sizeof(out));
    }

    template<typename T> T* WirePointer(const std::uint8_t* bytes)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(ReadU32(bytes)));
    }

    template<typename T> T* ResolveNonAsset(ZoneInputStream& stream, T* value)
    {
        return static_cast<T*>(stream.ConvertOffsetToPointerLookup(static_cast<const void*>(value)).Expect());
    }

    [[noreturn]] void Reject(const char* field, const std::int32_t value)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_MATERIAL, field, value);
    }
} // namespace

Loader_Material::Loader_Material(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_MATERIAL, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<Material>* Loader_Material::Load(Material** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_dependencies.clear();
    LoadPointer(asset);
    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_MATERIAL, *asset);
    return m_asset_info;
}

void Loader_Material::LoadPointer(Material** asset)
{
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            uintptr_t insertedLookup = 0u;
            if (kind == ZonePointerType::INSERT)
                insertedLookup = m_stream.InsertPointerAliasLookup();
            LoadInline(asset);
            Link(asset);
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertedLookup, *asset);
        }
        else
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
    }
    m_stream.PopBlock();
}

void Loader_Material::LoadInline(Material** asset)
{
    m_stream.Alloc<void>(4u);
    auto* loaded = m_stream.AllocOutOfBlock<Material>(4u);
    const auto fill = m_stream.LoadWithFill(MATERIAL_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));

    loaded->name = WirePointer<const char>(&bytes[0x00]);
    loaded->gameFlags = bytes[offsetof(MaterialWire, gameFlags)];
    loaded->sortKey = bytes[offsetof(MaterialWire, sortKey)];
    loaded->textureAtlasRowCount = bytes[offsetof(MaterialWire, textureAtlasRowCount)];
    loaded->textureAtlasColumnCount = bytes[offsetof(MaterialWire, textureAtlasColumnCount)];
    loaded->drawSurf = ReadU64(&bytes[offsetof(MaterialWire, drawSurf)]);
    loaded->surfaceTypeBits = ReadU32(&bytes[offsetof(MaterialWire, surfaceTypeBits)]);
    loaded->infoPadding = ReadU32(&bytes[offsetof(MaterialWire, infoPadding)]);
    std::memcpy(loaded->stateBitsEntry, &bytes[offsetof(MaterialWire, stateBitsEntry)], sizeof(loaded->stateBitsEntry));
    loaded->textureCount = bytes[0x3D];
    loaded->constantCount = bytes[0x3E];
    loaded->stateBitsCount = bytes[0x3F];
    loaded->stateFlags = bytes[offsetof(MaterialWire, stateFlags)];
    loaded->cameraRegion = bytes[offsetof(MaterialWire, cameraRegion)];
    loaded->materialType = bytes[offsetof(MaterialWire, materialType)];
    loaded->subMaterialCount = bytes[0x43];
    loaded->techniqueSet = WirePointer<TechniqueSet>(&bytes[0x44]);
    loaded->textures = WirePointer<MaterialTextureDef>(&bytes[0x48]);
    loaded->constants = WirePointer<MaterialConstantDef>(&bytes[0x4C]);
    loaded->states = WirePointer<MaterialStateBits>(&bytes[0x50]);
    loaded->subMaterialNames = WirePointer<const char*>(&bytes[0x54]);

    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(0x00u));
    m_stream.AddPointerLookup(&loaded->techniqueSet, fill.BlockBuffer(0x44u));
    m_stream.AddPointerLookup(&loaded->textures, fill.BlockBuffer(0x48u));
    m_stream.AddPointerLookup(&loaded->constants, fill.BlockBuffer(0x4Cu));
    m_stream.AddPointerLookup(&loaded->states, fill.BlockBuffer(0x50u));
    m_stream.AddPointerLookup(&loaded->subMaterialNames, fill.BlockBuffer(0x54u));

    if (!loaded->name)
        Reject("material name pointer", 0);
    *asset = loaded;
    LoadBody(*loaded);
}

void Loader_Material::LoadBody(Material& asset)
{
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset.name;
    LoadXString(false);
    if (!asset.name)
        Reject("material name pointer", 0);

    Loader_TechniqueSet techniqueLoader(m_zone, m_stream, m_context);
    techniqueLoader.Load(&asset.techniqueSet);
    LoadTextures(asset.textures, asset.textureCount);
    LoadConstants(asset.constants, asset.constantCount);
    LoadStates(asset.states, asset.stateBitsCount);
    LoadSubMaterialNames(asset.subMaterialNames, asset.subMaterialCount);
    CollectDependencies(asset);
    m_stream.PopBlock();
}

void Loader_Material::LoadTextures(MaterialTextureDef*& value, const std::uint8_t count)
{
    if (!value)
        return;
    if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(value)) != FOLLOWING)
    {
        value = ResolveNonAsset(m_stream, value);
        return;
    }

    auto* loaded = m_stream.AllocOutOfBlock<MaterialTextureDef>(4u, count);
    const auto fill = m_stream.LoadWithFill(static_cast<size_t>(count) * TEXTURE_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    for (size_t index = 0; index < count; ++index)
    {
        auto& texture = loaded[index];
        const auto offset = index * TEXTURE_WIRE_SIZE;
        texture.nameHash = ReadU32(&bytes[offset]);
        texture.nameStart = bytes[offset + 4u];
        texture.nameEnd = bytes[offset + 5u];
        texture.samplerState = bytes[offset + 6u];
        texture.semantic = bytes[offset + 7u];
        texture.u.data = WirePointer<void>(&bytes[offset + 8u]);
        m_stream.AddPointerLookup(&texture, fill.BlockBuffer(offset));
        m_stream.AddPointerLookup(&texture.u.data, fill.BlockBuffer(offset + 8u));
    }
    value = loaded;
    for (size_t index = 0; index < count; ++index)
        LoadTexture(value[index]);
}

void Loader_Material::LoadTexture(MaterialTextureDef& value)
{
    if (!value.u.data)
        return;
    if (value.semantic == 11u)
    {
        const auto encoded = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(value.u.water));
        if (encoded == FOLLOWING)
            LoadWater(value.u.water);
        else
            value.u.water = ResolveNonAsset(m_stream, value.u.water);
        return;
    }

    // Non-water texture references are asset references, including INSERT.
    // Loader_Image owns the alias-table behavior for those pointer classes.
    Loader_Image imageLoader(m_zone, m_stream, m_context);
    imageLoader.Load(&value.u.image);
}

void Loader_Material::LoadWater(Water*& value)
{
    if (!value)
        return;
    const auto encoded = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(value));
    if (encoded != FOLLOWING)
    {
        value = ResolveNonAsset(m_stream, value);
        return;
    }

    auto* loaded = m_stream.AllocOutOfBlock<Water>(4u);
    const auto fill = m_stream.LoadWithFill(WATER_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    ReadFloat(loaded->floatTime, &bytes[0x00]);
    loaded->H0X = WirePointer<std::uint8_t>(&bytes[0x04]);
    loaded->H0Y = WirePointer<std::uint8_t>(&bytes[0x08]);
    loaded->wTerm = WirePointer<std::uint8_t>(&bytes[0x0C]);
    loaded->M = ReadU32(&bytes[0x10]);
    loaded->N = ReadU32(&bytes[0x14]);
    ReadFloat(loaded->Lx, &bytes[offsetof(WaterWire, Lx)]);
    ReadFloat(loaded->Lz, &bytes[offsetof(WaterWire, Lz)]);
    ReadFloat(loaded->gravity, &bytes[offsetof(WaterWire, gravity)]);
    ReadFloat(loaded->windvel, &bytes[offsetof(WaterWire, windvel)]);
    for (auto i = 0u; i < 2u; ++i)
        ReadFloat(loaded->winddir[i], &bytes[offsetof(WaterWire, winddir) + i * 4u]);
    ReadFloat(loaded->amplitude, &bytes[offsetof(WaterWire, amplitude)]);
    for (auto i = 0u; i < 4u; ++i)
        ReadFloat(loaded->codeConstant[i], &bytes[offsetof(WaterWire, codeConstant) + i * 4u]);
    loaded->image = WirePointer<Image>(&bytes[0x44]);
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->H0X, fill.BlockBuffer(0x04u));
    m_stream.AddPointerLookup(&loaded->H0Y, fill.BlockBuffer(0x08u));
    m_stream.AddPointerLookup(&loaded->wTerm, fill.BlockBuffer(0x0Cu));
    m_stream.AddPointerLookup(&loaded->image, fill.BlockBuffer(0x44u));
    value = loaded;

    LoadWaterArray(loaded->H0X, loaded->M, loaded->N);
    LoadWaterArray(loaded->H0Y, loaded->M, loaded->N);
    LoadWaterArray(loaded->wTerm, loaded->M, loaded->N);
    Loader_Image imageLoader(m_zone, m_stream, m_context);
    imageLoader.Load(&loaded->image);
}

void Loader_Material::LoadWaterArray(std::uint8_t*& value, const std::uint32_t width, const std::uint32_t height)
{
    if (!value)
        return;
    const auto maximum = std::numeric_limits<size_t>::max();
    if (height != 0u && static_cast<size_t>(width) > maximum / height)
        Reject("water raster dimensions", -1);
    const auto elements = static_cast<size_t>(width) * height;
    if (elements > maximum / 4u)
        Reject("water raster byte count", -1);
    const auto bytes = elements * 4u;

    // TU24 tests only for null here.  A non-null word does not select an
    // alias or following-pointer branch; it unconditionally consumes a fresh
    // raster payload in the current block.
    auto* loaded = m_stream.Alloc<std::uint8_t>(4u);
    m_stream.Load(loaded, bytes);
    value = loaded;
}

void Loader_Material::LoadConstants(MaterialConstantDef*& value, const std::uint8_t count)
{
    if (!value)
        return;
    if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(value)) != FOLLOWING)
    {
        value = ResolveNonAsset(m_stream, value);
        return;
    }
    auto* loaded = m_stream.AllocOutOfBlock<MaterialConstantDef>(16u, count);
    const auto fill = m_stream.LoadWithFill(static_cast<size_t>(count) * CONSTANT_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    for (size_t index = 0; index < count; ++index)
    {
        const auto* stored = &bytes[index * CONSTANT_WIRE_SIZE];
        auto& constant = loaded[index];
        constant.nameHash = ReadU32(stored);
        std::memcpy(constant.name, stored + offsetof(MaterialConstantDef, name), sizeof(constant.name));
        for (auto i = 0u; i < 4u; ++i)
            ReadFloat(constant.literal[i], stored + offsetof(MaterialConstantDef, literal) + i * 4u);
        m_stream.AddPointerLookup(&loaded[index], fill.BlockBuffer(index * CONSTANT_WIRE_SIZE));
    }
    value = loaded;
}

void Loader_Material::LoadStates(MaterialStateBits*& value, const std::uint8_t count)
{
    if (!value)
        return;
    if (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(value)) != FOLLOWING)
    {
        value = ResolveNonAsset(m_stream, value);
        return;
    }
    auto* loaded = m_stream.AllocOutOfBlock<MaterialStateBits>(4u, count);
    const auto fill = m_stream.LoadWithFill(static_cast<size_t>(count) * STATE_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    for (size_t index = 0; index < count; ++index)
    {
        loaded[index].loadBits[0] = ReadU32(&bytes[index * STATE_WIRE_SIZE]);
        loaded[index].loadBits[1] = ReadU32(&bytes[index * STATE_WIRE_SIZE + 4u]);
        m_stream.AddPointerLookup(&loaded[index], fill.BlockBuffer(index * STATE_WIRE_SIZE));
    }
    value = loaded;
}

void Loader_Material::LoadSubMaterialNames(const char**& value, const std::uint8_t count)
{
    if (!value)
        return;
    // 32-bit string words cannot be read into a host pointer array on x64.
    // The array itself is always inline when present in TU24.
    auto* loaded = m_stream.AllocOutOfBlock<const char*>(4u, count);
    const auto fill = m_stream.LoadWithFill(static_cast<size_t>(count) * 4u);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    for (size_t index = 0; index < count; ++index)
    {
        loaded[index] = WirePointer<const char>(&bytes[index * 4u]);
        m_stream.AddPointerLookup(&loaded[index], fill.BlockBuffer(index * 4u));
        varXString = &loaded[index];
        LoadXString(false);
    }
    value = loaded;
}

void Loader_Material::CollectDependencies(const Material& asset)
{
    std::unordered_map<const void*, XAssetInfoGeneric*> assets;
    for (auto* info : m_zone.m_pools)
        if (info->m_type == ASSET_TYPE_TECHNIQUE_SET || info->m_type == ASSET_TYPE_IMAGE)
            assets.emplace(info->m_ptr, info);

    std::unordered_set<const void*> seen;
    const auto add = [&](const void* object)
    {
        if (!object || !seen.emplace(object).second)
            return;
        const auto found = assets.find(object);
        if (found == assets.end())
            Reject("unregistered material dependency", -1);
        m_dependencies.push_back(found->second);
    };
    add(asset.techniqueSet);
    for (size_t index = 0; asset.textures && index < asset.textureCount; ++index)
    {
        const auto& texture = asset.textures[index];
        if (texture.semantic == 11u)
        {
            if (texture.u.water)
                add(texture.u.water->image);
        }
        else
            add(texture.u.image);
    }
}

XAssetInfo<Material>* Loader_Material::Link(Material** asset)
{
    auto* copy = m_memory.Alloc<Material>();
    std::memcpy(copy, *asset, sizeof(*copy));
    m_asset_info = reinterpret_cast<XAssetInfo<Material>*>(LinkAsset(copy->name, copy, m_dependencies, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
