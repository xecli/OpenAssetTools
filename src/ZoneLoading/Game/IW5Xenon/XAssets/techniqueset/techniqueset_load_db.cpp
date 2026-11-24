#include "techniqueset_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/pixelshader/pixelshader_load_db.h"
#include "Game/IW5Xenon/XAssets/pixelshader/vertexshader_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <unordered_set>

using namespace IW5Xenon;

namespace
{
    constexpr size_t TECHNIQUE_SET_WIRE_SIZE = 160u;
    constexpr size_t TECHNIQUE_WIRE_SIZE = 8u;
    constexpr size_t PASS_WIRE_SIZE = 108u;
    constexpr size_t DECLARATION_WIRE_SIZE = 88u;
    constexpr size_t ARGUMENT_WIRE_SIZE = 8u;

    std::uint16_t ReadU16(const std::uint8_t* bytes)
    {
        return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[0]) << 8u) | bytes[1]);
    }

    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    template<typename T> T* WirePointer(const std::uint8_t* bytes)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(ReadU32(bytes)));
    }

    template<typename T> T* ResolveNonAsset(ZoneInputStream& stream, T* value)
    {
        return static_cast<T*>(stream.ConvertOffsetToPointerLookup(static_cast<const void*>(value)).Expect());
    }

    template<typename T> T* ResolveAsset(ZoneInputStream& stream, T* value)
    {
        return stream.ConvertOffsetToAliasLookup(value);
    }

    [[noreturn]] void RejectPointer(const char* field, const void* value)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_TECHNIQUE_SET, field, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(value)));
    }
} // namespace

Loader_TechniqueSet::Loader_TechniqueSet(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_TECHNIQUE_SET, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<TechniqueSet>* Loader_TechniqueSet::Load(TechniqueSet** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_dependencies.clear();
    LoadPointer(asset);
    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_TECHNIQUE_SET, *asset);
    return m_asset_info;
}

void Loader_TechniqueSet::LoadPointer(TechniqueSet** asset)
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

            *asset = m_stream.AllocOutOfBlock<TechniqueSet>(4u);
            LoadStructure(**asset);
            LoadBody(**asset);
            Link(asset);

            if (pointerType == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertedLookup, *asset);
        }
        else
        {
            *asset = ResolveAsset(m_stream, *asset);
        }
    }
    m_stream.PopBlock();
}

void Loader_TechniqueSet::LoadStructure(TechniqueSet& asset)
{
    const auto fill = m_stream.LoadWithFill(TECHNIQUE_SET_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));

    asset.name = WirePointer<const char>(&bytes[0x00]);
    asset.worldVertFormat = bytes[0x04];
    std::memcpy(asset.unused, &bytes[0x05], sizeof(asset.unused));
    asset.remappedTechniqueSet = WirePointer<TechniqueSet>(&bytes[0x08]);
    m_stream.AddPointerLookup(&asset.name, fill.BlockBuffer(0x00u));
    m_stream.AddPointerLookup(&asset.remappedTechniqueSet, fill.BlockBuffer(0x08u));
    for (size_t index = 0u; index < 37u; ++index)
    {
        const auto offset = 0x0Cu + index * 4u;
        asset.techniques[index] = WirePointer<MaterialTechnique>(&bytes[offset]);
        m_stream.AddPointerLookup(&asset.techniques[index], fill.BlockBuffer(offset));
    }
    if (!asset.name)
        throw InvalidAssetLengthException(ASSET_TYPE_TECHNIQUE_SET, "invalid TechniqueSet name pointer", 0);
}

void Loader_TechniqueSet::LoadString(const char** value)
{
    varXString = value;
    LoadXString(false);
}

void Loader_TechniqueSet::LoadBody(TechniqueSet& asset)
{
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);

    LoadString(&asset.name);

    for (auto& technique : asset.techniques)
        LoadTechnique(&technique);

    // Reused techniques consume no source bytes, but their shaders are still
    // dependencies of this set. Resolve by object identity: a later shader
    // with the same name must not replace an earlier referenced object here.
    std::unordered_map<const void*, XAssetInfoGeneric*> pixelAssets;
    for (auto* info : m_zone.m_pools)
        if (info->m_type == ASSET_TYPE_PIXELSHADER)
            pixelAssets.emplace(info->m_ptr, info);
    std::unordered_set<const PixelShader*> seen;
    for (const auto* technique : asset.techniques)
    {
        if (!technique)
            continue;
        for (size_t index = 0u; index < technique->passCount; ++index)
        {
            const auto* pixel = technique->passArray[index].pixelShader;
            if (!pixel || !seen.emplace(pixel).second)
                continue;
            const auto found = pixelAssets.find(pixel);
            if (found == pixelAssets.end())
                throw InvalidAssetLengthException(ASSET_TYPE_TECHNIQUE_SET, "unregistered pixel shader dependency", -1);
            m_dependencies.push_back(found->second);
        }
    }

    m_stream.PopBlock();
}

void Loader_TechniqueSet::LoadTechnique(MaterialTechnique** technique)
{
    if (!*technique)
        return;

    const auto pointerType = GetZonePointerType(*technique);
    if (pointerType == ZonePointerType::INSERT)
        RejectPointer("Technique insert selector", *technique);
    if (pointerType == ZonePointerType::OFFSET)
    {
        *technique = ResolveNonAsset(m_stream, *technique);
        return;
    }

    auto* loaded = m_stream.AllocOutOfBlock<MaterialTechnique>(4u);
    const auto fill = m_stream.LoadWithFill(TECHNIQUE_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    loaded->name = WirePointer<const char>(&bytes[0x00]);
    loaded->flags = ReadU16(&bytes[0x04]);
    loaded->passCount = ReadU16(&bytes[0x06]);
    loaded->passArray = nullptr;
    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(0x00u));
    *technique = loaded;
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));

    LoadPasses(loaded->passArray, loaded->passCount);
    LoadString(&loaded->name);
}

void Loader_TechniqueSet::LoadPasses(MaterialPass*& passes, const std::uint16_t count)
{
    if (!count)
        return;

    const auto wireBytes = static_cast<size_t>(count) * PASS_WIRE_SIZE;
    passes = m_stream.AllocOutOfBlock<MaterialPass>(4u, count);
    const auto fill = m_stream.LoadWithFill(wireBytes);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    for (size_t index = 0u; index < count; ++index)
    {
        auto& pass = passes[index];
        const auto base = index * PASS_WIRE_SIZE;
        pass.vertexDecl = WirePointer<VertexDeclaration>(&bytes[base + 0x00]);
        m_stream.AddPointerLookup(&pass.vertexDecl, fill.BlockBuffer(base + 0x00));
        for (size_t shader = 0u; shader < 21u; ++shader)
        {
            const auto offset = base + 0x04u + shader * 4u;
            pass.vertexShader[shader] = WirePointer<VertexShader>(&bytes[offset]);
            m_stream.AddPointerLookup(&pass.vertexShader[shader], fill.BlockBuffer(offset));
        }
        pass.vertexShaderMain = WirePointer<VertexShader>(&bytes[base + 0x58]);
        pass.pixelShader = WirePointer<PixelShader>(&bytes[base + 0x5C]);
        pass.perPrimArgCount = bytes[base + 0x60];
        pass.perObjArgCount = bytes[base + 0x61];
        pass.stableArgCount = bytes[base + 0x62];
        pass.customSamplerFlags = bytes[base + 0x63];
        pass.precompiledIndex = bytes[base + 0x64];
        std::memcpy(pass.opaque65To67, &bytes[base + 0x65], sizeof(pass.opaque65To67));
        pass.args = WirePointer<ShaderArgument>(&bytes[base + 0x68]);
        m_stream.AddPointerLookup(&pass.vertexShaderMain, fill.BlockBuffer(base + 0x58));
        m_stream.AddPointerLookup(&pass.pixelShader, fill.BlockBuffer(base + 0x5C));
        m_stream.AddPointerLookup(&pass.args, fill.BlockBuffer(base + 0x68));
    }

    for (size_t index = 0u; index < count; ++index)
        LoadPassBody(passes[index]);
}

void Loader_TechniqueSet::LoadPassBody(MaterialPass& pass)
{
    if (pass.vertexDecl)
    {
        const auto pointerType = GetZonePointerType(pass.vertexDecl);
        if (pointerType == ZonePointerType::FOLLOWING)
        {
            pass.vertexDecl = m_stream.AllocOutOfBlock<VertexDeclaration>(4u);
            const auto fill = m_stream.LoadWithFill(DECLARATION_WIRE_SIZE);
            std::memcpy(pass.vertexDecl, fill.BlockBuffer(0u), DECLARATION_WIRE_SIZE);
            m_stream.AddPointerLookup(pass.vertexDecl, fill.BlockBuffer(0u));
        }
        else if (pointerType == ZonePointerType::INSERT)
            RejectPointer("vertex declaration insert selector", pass.vertexDecl);
        else
            pass.vertexDecl = ResolveNonAsset(m_stream, pass.vertexDecl);
    }

    Loader_VertexShader vertexLoader(m_zone, m_stream, m_context);
    for (auto& shader : pass.vertexShader)
        vertexLoader.Load(&shader);
    vertexLoader.Load(&pass.vertexShaderMain);

    Loader_PixelShader pixelLoader(m_zone, m_stream, m_context);
    pixelLoader.Load(&pass.pixelShader);

    LoadArguments(pass.args, pass.perPrimArgCount, pass.perObjArgCount, pass.stableArgCount);
}

void Loader_TechniqueSet::LoadArguments(ShaderArgument*& args, const std::uint8_t perPrim, const std::uint8_t perObj, const std::uint8_t stable)
{
    if (!args)
        return;
    const auto count = static_cast<size_t>(perPrim) + perObj + stable;
    args = m_stream.AllocOutOfBlock<ShaderArgument>(4u, count);
    const auto fill = m_stream.LoadWithFill(count * ARGUMENT_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    for (size_t index = 0u; index < count; ++index)
    {
        const auto offset = index * ARGUMENT_WIRE_SIZE;
        args[index].type = ReadU16(&bytes[offset + 0x00]);
        args[index].dest = ReadU16(&bytes[offset + 0x02]);
        const auto word = ReadU32(&bytes[offset + 0x04]);
        if (args[index].type == 1u || args[index].type == 8u)
            args[index].u.literalConst = reinterpret_cast<const float (*)[4]>(static_cast<std::uintptr_t>(word));
        else if (args[index].type == 4u || args[index].type == 6u)
        {
            args[index].u.codeConst.index = ReadU16(&bytes[offset + 0x04]);
            args[index].u.codeConst.firstRow = bytes[offset + 0x06];
            args[index].u.codeConst.rowCount = bytes[offset + 0x07];
        }
        else
            args[index].u.nameHash = word;
        m_stream.AddPointerLookup(&args[index].u.literalConst, fill.BlockBuffer(offset + 0x04));
    }

    for (size_t index = 0u; index < count; ++index)
        LoadLiteralArgument(args[index]);
}

void Loader_TechniqueSet::LoadLiteralArgument(ShaderArgument& argument)
{
    if (argument.type != 1u && argument.type != 8u)
        return;
    if (!argument.u.literalConst)
        return;

    const auto pointerType = GetZonePointerType(argument.u.literalConst);
    if (pointerType == ZonePointerType::FOLLOWING)
    {
        auto* literal = m_stream.Alloc<float>(4u);
        m_stream.Load(literal, 4u);
        for (size_t index = 0u; index < 4u; ++index)
            EndianSwap(literal[index]);
        argument.u.literalConst = reinterpret_cast<const float (*)[4]>(literal);
        m_stream.AddPointerLookup(literal, literal);
        return;
    }
    if (pointerType == ZonePointerType::INSERT)
        RejectPointer("literal shader argument insert selector", argument.u.literalConst);
    argument.u.literalConst = ResolveNonAsset(m_stream, argument.u.literalConst);
}

XAssetInfo<TechniqueSet>* Loader_TechniqueSet::Link(TechniqueSet** asset)
{
    auto* copy = m_memory.Alloc<TechniqueSet>();
    std::memcpy(copy, *asset, sizeof(*copy));
    m_asset_info = reinterpret_cast<XAssetInfo<TechniqueSet>*>(LinkAsset(copy->name, copy, m_dependencies, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
