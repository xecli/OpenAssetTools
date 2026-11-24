#include "font_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstring>
#include <limits>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::size_t FONT_WIRE_SIZE = 24u;
    constexpr std::size_t GLYPH_WIRE_SIZE = 24u;

    std::uint16_t ReadU16(const std::uint8_t* bytes)
    {
        return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[0]) << 8u) | static_cast<std::uint16_t>(bytes[1]));
    }

    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    float ReadFloat(const std::uint8_t* bytes)
    {
        return std::bit_cast<float>(ReadU32(bytes));
    }

    template<typename T> T* ReadPointer(const std::uint8_t* bytes)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(ReadU32(bytes)));
    }

    [[noreturn]] void Reject(const char* field, const std::int32_t value)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_FONT, field, value);
    }
} // namespace

Loader_Font::Loader_Font(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_FONT, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<Font>* Loader_Font::Load(Font** asset)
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
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_FONT, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_Font::LoadInline(Font** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<Font>(4u);
    const auto fill = m_stream.LoadWithFill(FONT_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));

    loaded->fontName = ReadPointer<const char>(bytes + 0x00u);
    loaded->pixelHeight = static_cast<std::int32_t>(ReadU32(bytes + 0x04u));
    loaded->glyphCount = static_cast<std::int32_t>(ReadU32(bytes + 0x08u));
    loaded->material = ReadPointer<Material>(bytes + 0x0Cu);
    loaded->glowMaterial = ReadPointer<Material>(bytes + 0x10u);
    loaded->glyphs = ReadPointer<Glyph>(bytes + 0x14u);

    m_stream.AddPointerLookup(&loaded->fontName, fill.BlockBuffer(0x00u));
    m_stream.AddPointerLookup(&loaded->material, fill.BlockBuffer(0x0Cu));
    m_stream.AddPointerLookup(&loaded->glowMaterial, fill.BlockBuffer(0x10u));
    m_stream.AddPointerLookup(&loaded->glyphs, fill.BlockBuffer(0x14u));

    if (!loaded->fontName)
        Reject("Font fontName pointer", 0);
    if (loaded->glyphCount < 0)
        Reject("Font negative glyph count", loaded->glyphCount);
    // The machine multiplies the count by the 24-byte glyph size in 32 bits;
    // reject anything that would wrap that product or the host array length.
    if (static_cast<std::uint32_t>(loaded->glyphCount) > std::numeric_limits<std::uint32_t>::max() / GLYPH_WIRE_SIZE)
        Reject("Font glyph array byte length", -1);
    if (static_cast<std::size_t>(loaded->glyphCount) > std::numeric_limits<std::size_t>::max() / GLYPH_WIRE_SIZE)
        Reject("Font glyph array byte length", -1);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->fontName;
    LoadXString(false);

    std::vector<XAssetInfoGeneric*> dependencies;
    const auto addDependency = [&dependencies](XAssetInfoGeneric* info)
    {
        if (info && std::find(dependencies.begin(), dependencies.end(), info) == dependencies.end())
            dependencies.push_back(info);
    };

    // The base loader resolves the two Material slots in root order (0x0C then
    // 0x10) and deduplicates the dependency list.
    Loader_Material materialLoader(m_zone, m_stream, m_context);
    for (auto** material : {&loaded->material, &loaded->glowMaterial})
    {
        if (!*material)
            continue;
        auto* info = materialLoader.Load(material);
        if (!*material || !info)
            Reject("Font unregistered Material dependency", -1);
        addDependency(info);
    }

    LoadGlyphs(loaded->glyphs, static_cast<std::size_t>(loaded->glyphCount));
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<Font>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<Font>*>(LinkAsset(copy->fontName, copy, std::move(dependencies), {}, {}));
    *asset = m_asset_info->Asset();
}

void Loader_Font::LoadGlyphs(Glyph*& glyphs, const std::size_t count)
{
    if (!glyphs)
        return;

    if (GetZonePointerType(glyphs) != ZonePointerType::FOLLOWING)
    {
        glyphs = static_cast<Glyph*>(m_stream.ConvertOffsetToPointerLookup(glyphs).Expect());
        return;
    }

    // AllocStreamPos(3): align the VIRTUAL position before the single
    // count * 24-byte read. The alignment and source lookup are consumed even
    // when count is zero.
    m_stream.Alloc<void>(4u);
    const auto fill = m_stream.LoadWithFill(count * GLYPH_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    // The retail loader allocates the aligned glyph destination even for a
    // zero-count FOLLOWING array. Keep that non-null destination so aliases
    // resolve to the same decoded pointer instead of being collapsed to null.
    auto* loaded = m_memory.Alloc<Glyph>(count ? count : 1u);
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    for (std::size_t index = 0u; index < count; ++index)
    {
        const auto* record = bytes + index * GLYPH_WIRE_SIZE;
        auto& glyph = loaded[index];
        glyph.letter = ReadU16(record + 0x00u);
        glyph.x0 = static_cast<std::int8_t>(record[0x02u]);
        glyph.y0 = static_cast<std::int8_t>(record[0x03u]);
        glyph.dx = record[0x04u];
        glyph.pixelWidth = record[0x05u];
        glyph.pixelHeight = record[0x06u];
        glyph.s0 = ReadFloat(record + 0x08u);
        glyph.t0 = ReadFloat(record + 0x0Cu);
        glyph.s1 = ReadFloat(record + 0x10u);
        glyph.t1 = ReadFloat(record + 0x14u);
    }
    glyphs = loaded;
}
