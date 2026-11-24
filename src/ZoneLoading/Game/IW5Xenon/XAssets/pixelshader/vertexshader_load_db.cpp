#include "vertexshader_load_db.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Utils/Endianness.h"

#include <cassert>

using namespace IW5Xenon;

Loader_VertexShader::Loader_VertexShader(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : ContentLoaderBase(zone, stream),
      m_context(context)
{
}

void Loader_VertexShader::Load(VertexShader** shader)
{
    assert(shader);

    if (!*shader)
        return;

    switch (GetZonePointerType(*shader))
    {
    case ZonePointerType::FOLLOWING:
        LoadInline(shader);
        return;
    case ZonePointerType::INSERT:
        throw InvalidAssetLengthException(ASSET_TYPE_PIXELSHADER, "vertex shader pointer class", -2);
    case ZonePointerType::OFFSET:
        *shader = m_stream.ConvertOffsetToPointerLookup(*shader).Expect();
        return;
    }
}

void Loader_VertexShader::LoadInline(VertexShader** shader)
{
    m_stream.Alloc<void>(4u);
    auto* loaded = m_memory.Alloc<VertexShader>();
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

    // Reusable shader pointers target the root position, so redirect its wire
    // address directly to the independent host object on every host ABI.
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    varXString = &loaded->name;
    LoadXString(false);
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_PIXELSHADER, "vertex shader name pointer", 0);
    LoadProgram(loaded->program);
    *shader = loaded;
}

void Loader_VertexShader::LoadProgram(ShaderLoadDef& definition)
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
