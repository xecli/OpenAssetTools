#include "ContentWriterIW5Xenon.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Writing/WritingException.h"

#include <cassert>
#include <cstring>
#include <format>
#include <vector>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t RAWFILE_WIRE_SIZE = 16u;
    constexpr size_t SCRIPTFILE_WIRE_SIZE = 24u;
    constexpr size_t LOCALIZE_ENTRY_WIRE_SIZE = 8u;
    constexpr size_t STRING_TABLE_WIRE_SIZE = 16u;
    constexpr size_t STRING_TABLE_CELL_WIRE_SIZE = 8u;
    constexpr size_t LEADERBOARD_DEF_WIRE_SIZE = 32u;
    constexpr size_t LB_COLUMN_DEF_WIRE_SIZE = 40u;
} // namespace

ContentWriter::ContentWriter(const Zone& zone)
    : ContentWriterBase(zone),
      varXAssetList(nullptr),
      varXAsset(nullptr),
      varScriptStringList(nullptr)
{
}

void ContentWriter::CreateXAssetList(IW5::XAssetList& xAssetList, MemoryManager& memory) const
{
    if (!m_zone.m_script_strings.Empty())
    {
        assert(m_zone.m_script_strings.Count() <= SCR_STRING_MAX + 1);
        xAssetList.stringList.count = static_cast<int>(m_zone.m_script_strings.Count());
        xAssetList.stringList.strings = memory.Alloc<const char*>(m_zone.m_script_strings.Count());

        for (auto i = 0u; i < m_zone.m_script_strings.Count(); i++)
            xAssetList.stringList.strings[i] = m_zone.m_script_strings.CValue(i);
    }
    else
    {
        xAssetList.stringList.count = 0;
        xAssetList.stringList.strings = nullptr;
    }

    // The game's linker lists the assets of the zone source; the assets they use are written within the first asset that
    // uses them, not listed.
    std::vector<const XAssetInfoGeneric*> listed(m_zone.m_listed_assets.begin(), m_zone.m_listed_assets.end());
    if (listed.empty())
        listed.assign(m_zone.m_pools.begin(), m_zone.m_pools.end());

    const auto assetCount = listed.size();
    if (assetCount > 0)
    {
        xAssetList.assetCount = static_cast<int>(assetCount);
        xAssetList.assets = memory.Alloc<IW5::XAsset>(assetCount);

        auto index = 0u;
        for (const auto* listedAsset : listed)
        {
            auto& asset = xAssetList.assets[index++];
            asset.type = static_cast<IW5::XAssetType>(listedAsset->m_type);
            asset.header.data = listedAsset->m_ptr;
        }
    }
    else
    {
        xAssetList.assetCount = 0;
        xAssetList.assets = nullptr;
    }
}

void ContentWriter::WriteBigEndianXStringArray(const bool atStreamStart, const size_t count)
{
    if (atStreamStart)
    {
        assert(varXString != nullptr);
        varXStringWritten = m_stream->WriteWithFill(4u * count).Offset();
    }

    assert(varXStringWritten.Offset() != nullptr);

    for (size_t index = 0; index < count; index++)
    {
        WriteXString(false);
        varXString++;
        varXStringWritten.Inc(4u);
    }
}

void ContentWriter::WriteScriptStringList(const bool atStreamStart)
{
    assert(!atStreamStart);

    if (varScriptStringList->strings != nullptr)
    {
        m_stream->Align(4);
        // The strings of the script string table are not shared with the strings of the assets.
        varXString = varScriptStringList->strings;
        m_writing_script_strings = true;
        WriteBigEndianXStringArray(true, varScriptStringList->count);
        m_writing_script_strings = false;
        m_stream->MarkFollowing(varScriptStringListWritten.AtOffset(4));
    }
}

// ============================================================
// XAsset dispatch
// ============================================================

void ContentWriter::WriteXAsset(const bool atStreamStart)
{
    assert(varXAsset != nullptr);

    if (atStreamStart)
        varXAssetWritten = m_stream->WriteWithFill(sizeof(XAssetWire)).Offset();

    // Script strings of an asset taken from another zone, and of everything written within it (such as the bone names
    // of an effect's model), are indices into that zone's table.
    const AssetZoneScope zoneScope(*this, varXAsset->header.data);

    switch (static_cast<XAssetType>(varXAsset->type))
    {
    case ASSET_TYPE_RAWFILE:
    {
        auto* rawFile = static_cast<IW5::RawFile*>(varXAsset->header.data);
        m_stream->PushBlock(XFILE_BLOCK_TEMP);
        if (m_stream->ReusableShouldWrite(rawFile, varXAssetWritten.AtOffset(4)))
        {
            m_stream->Align(4);
            m_stream->ReusableAddOffset(rawFile);

            const auto fill = m_stream->WriteWithFill(RAWFILE_WIRE_SIZE);
            WriteBE32S(fill.Offset().Offset(), 4, rawFile->compressedLen);
            WriteBE32S(fill.Offset().Offset(), 8, rawFile->len);

            m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);

            varXString = &rawFile->name;
            varXStringWritten = fill.Offset();
            WriteXString(false);

            if (rawFile->buffer)
            {
                m_stream->Align(1);
                m_stream->MarkFollowing(fill.Offset().AtOffset(12));
                m_stream->Write<const char>(rawFile->buffer, rawFile->compressedLen);
            }

            m_stream->PopBlock();
            m_stream->MarkFollowing(varXAssetWritten.AtOffset(4));
        }
        m_stream->PopBlock();
        break;
    }

    case ASSET_TYPE_SCRIPTFILE:
    {
        auto* scriptFile = static_cast<IW5::ScriptFile*>(varXAsset->header.data);
        m_stream->PushBlock(XFILE_BLOCK_TEMP);
        if (m_stream->ReusableShouldWrite(scriptFile, varXAssetWritten.AtOffset(4)))
        {
            m_stream->Align(4);
            m_stream->ReusableAddOffset(scriptFile);

            const auto fill = m_stream->WriteWithFill(SCRIPTFILE_WIRE_SIZE);
            WriteBE32S(fill.Offset().Offset(), 4, scriptFile->compressedLen);
            WriteBE32S(fill.Offset().Offset(), 8, scriptFile->len);
            WriteBE32S(fill.Offset().Offset(), 12, scriptFile->bytecodeLen);

            m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
            varXString = &scriptFile->name;
            varXStringWritten = fill.Offset();
            WriteXString(false);

            m_stream->PushBlock(XFILE_BLOCK_SCRIPT);
            if (scriptFile->buffer)
            {
                m_stream->Align(1);
                m_stream->MarkFollowing(fill.Offset().AtOffset(16));
                m_stream->Write<const char>(scriptFile->buffer, scriptFile->compressedLen);
            }
            m_stream->PopBlock();

            m_stream->PushBlock(XFILE_BLOCK_SCRIPT);
            if (scriptFile->bytecode)
            {
                m_stream->Align(32);
                m_stream->MarkFollowing(fill.Offset().AtOffset(20));
                m_stream->Write<unsigned char>(scriptFile->bytecode, scriptFile->bytecodeLen);
            }
            m_stream->PopBlock();

            m_stream->PopBlock();
            m_stream->MarkFollowing(varXAssetWritten.AtOffset(4));
        }
        m_stream->PopBlock();
        break;
    }

    case ASSET_TYPE_LOCALIZE_ENTRY:
    {
        auto* localize = static_cast<IW5::LocalizeEntry*>(varXAsset->header.data);
        m_stream->PushBlock(XFILE_BLOCK_TEMP);
        if (m_stream->ReusableShouldWrite(localize, varXAssetWritten.AtOffset(4)))
        {
            m_stream->Align(4);
            m_stream->ReusableAddOffset(localize);

            const auto fill = m_stream->WriteWithFill(LOCALIZE_ENTRY_WIRE_SIZE);

            m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
            varXString = &localize->value;
            varXStringWritten = fill.Offset().AtOffset(0);
            WriteXString(false);
            varXString = &localize->name;
            varXStringWritten = fill.Offset().AtOffset(4);
            WriteXString(false);
            m_stream->PopBlock();

            m_stream->MarkFollowing(varXAssetWritten.AtOffset(4));
        }
        m_stream->PopBlock();
        break;
    }

    case ASSET_TYPE_STRINGTABLE:
    {
        auto* stringTable = static_cast<IW5::StringTable*>(varXAsset->header.data);
        m_stream->PushBlock(XFILE_BLOCK_TEMP);
        if (m_stream->ReusableShouldWrite(stringTable, varXAssetWritten.AtOffset(4)))
        {
            m_stream->Align(4);
            m_stream->ReusableAddOffset(stringTable);

            const auto fill = m_stream->WriteWithFill(STRING_TABLE_WIRE_SIZE);
            WriteBE32S(fill.Offset().Offset(), 4, stringTable->columnCount);
            WriteBE32S(fill.Offset().Offset(), 8, stringTable->rowCount);

            m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
            varXString = &stringTable->name;
            varXStringWritten = fill.Offset();
            WriteXString(false);

            // An empty table keeps its (empty) cell array, as stock string tables do.
            const auto cellCount = static_cast<size_t>(stringTable->columnCount) * stringTable->rowCount;
            if (stringTable->values)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(fill.Offset().AtOffset(12));
                const auto cellsFill = m_stream->WriteWithFill(cellCount * STRING_TABLE_CELL_WIRE_SIZE);
                for (size_t index = 0; index < cellCount; ++index)
                {
                    auto* cellDest = static_cast<char*>(cellsFill.Offset().Offset()) + index * STRING_TABLE_CELL_WIRE_SIZE;
                    WriteBE32(cellDest, 4, static_cast<uint32_t>(stringTable->values[index].hash));
                }
                for (size_t index = 0; index < cellCount; ++index)
                {
                    varXString = &stringTable->values[index].string;
                    varXStringWritten = cellsFill.Offset().AtOffset(index * STRING_TABLE_CELL_WIRE_SIZE);
                    WriteXString(false);
                }
            }
            m_stream->PopBlock();

            m_stream->MarkFollowing(varXAssetWritten.AtOffset(4));
        }
        m_stream->PopBlock();
        break;
    }

    case ASSET_TYPE_LEADERBOARD:
    {
        auto* leaderboard = static_cast<IW5::LeaderboardDef*>(varXAsset->header.data);
        m_stream->PushBlock(XFILE_BLOCK_TEMP);
        if (m_stream->ReusableShouldWrite(leaderboard, varXAssetWritten.AtOffset(4)))
        {
            m_stream->Align(4);
            m_stream->ReusableAddOffset(leaderboard);

            const auto fill = m_stream->WriteWithFill(LEADERBOARD_DEF_WIRE_SIZE);
            WriteBE32S(fill.Offset().Offset(), 4, leaderboard->id);
            WriteBE32S(fill.Offset().Offset(), 8, leaderboard->columnCount);
            WriteBE32S(fill.Offset().Offset(), 12, leaderboard->xpColId);
            WriteBE32S(fill.Offset().Offset(), 16, leaderboard->prestigeColId);
            WriteBE32S(fill.Offset().Offset(), 24, leaderboard->updateType);
            WriteBE32S(fill.Offset().Offset(), 28, leaderboard->trackTypes);

            m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
            varXString = &leaderboard->name;
            varXStringWritten = fill.Offset();
            WriteXString(false);

            const auto count = static_cast<size_t>(leaderboard->columnCount);
            if (leaderboard->columns && count > 0)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(fill.Offset().AtOffset(20));
                const auto colsFill = m_stream->WriteWithFill(count * LB_COLUMN_DEF_WIRE_SIZE);
                for (size_t index = 0; index < count; ++index)
                {
                    auto* colDest = static_cast<char*>(colsFill.Offset().Offset()) + index * LB_COLUMN_DEF_WIRE_SIZE;
                    const auto& col = leaderboard->columns[index];
                    WriteBE32S(colDest, 4, col.id);
                    WriteBE32S(colDest, 8, col.propertyId);
                    colDest[12] = col.hidden ? 1 : 0; // bool, followed by three bytes of padding
                    WriteBE32S(colDest, 20, col.type);
                    WriteBE32S(colDest, 24, col.precision);
                    WriteBE32S(colDest, 28, col.agg);
                    WriteBE32S(colDest, 32, col.uiCalColX);
                    WriteBE32S(colDest, 36, col.uiCalColY);
                }
                for (size_t index = 0; index < count; ++index)
                {
                    varXString = &leaderboard->columns[index].name;
                    varXStringWritten = colsFill.Offset().AtOffset(index * LB_COLUMN_DEF_WIRE_SIZE);
                    WriteXString(false);
                    varXString = &leaderboard->columns[index].statName;
                    varXStringWritten = colsFill.Offset().AtOffset(index * LB_COLUMN_DEF_WIRE_SIZE + 16);
                    WriteXString(false);
                }
            }
            m_stream->PopBlock();

            m_stream->MarkFollowing(varXAssetWritten.AtOffset(4));
        }
        m_stream->PopBlock();
        break;
    }

#define XENON_ASSET_CASE(type_enum, cast_type, header_field, writeMethod)                                                                                      \
    case type_enum:                                                                                                                                            \
    {                                                                                                                                                          \
        auto* asset = static_cast<cast_type*>(varXAsset->header.data);                                                                                         \
        m_stream->PushBlock(XFILE_BLOCK_TEMP);                                                                                                                 \
        if (m_stream->ReusableShouldWrite(asset, varXAssetWritten.AtOffset(4)))                                                                                \
        {                                                                                                                                                      \
            m_stream->Align(4);                                                                                                                                \
            m_stream->ReusableAddOffset(asset);                                                                                                                \
            writeMethod(asset);                                                                                                                                \
            m_stream->MarkFollowing(varXAssetWritten.AtOffset(4));                                                                                             \
        }                                                                                                                                                      \
        m_stream->PopBlock();                                                                                                                                  \
        break;                                                                                                                                                 \
    }

        XENON_ASSET_CASE(ASSET_TYPE_PHYSPRESET, IW5::PhysPreset, physPreset, WriteAsset_PhysPreset)
        XENON_ASSET_CASE(ASSET_TYPE_PHYSCOLLMAP, PhysCollmap, physCollmap, WriteAsset_PhysCollmap)
        XENON_ASSET_CASE(ASSET_TYPE_XANIMPARTS, XAnimParts, parts, WriteAsset_XAnimParts)
        XENON_ASSET_CASE(ASSET_TYPE_XMODEL_SURFS, XModelSurfs, modelSurfs, WriteAsset_XModelSurfs)
        XENON_ASSET_CASE(ASSET_TYPE_XMODEL, XModel, model, WriteAsset_XModel)
        XENON_ASSET_CASE(ASSET_TYPE_MATERIAL, Material, material, WriteAsset_Material)
        XENON_ASSET_CASE(ASSET_TYPE_PIXELSHADER, PixelShader, pixelShader, WriteAsset_PixelShader)
        XENON_ASSET_CASE(ASSET_TYPE_TECHNIQUE_SET, TechniqueSet, techniqueSet, WriteAsset_TechniqueSet)
        XENON_ASSET_CASE(ASSET_TYPE_IMAGE, Image, image, WriteAsset_Image)
        XENON_ASSET_CASE(ASSET_TYPE_SOUND, Sound, sound, WriteAsset_Sound)
        XENON_ASSET_CASE(ASSET_TYPE_SOUND_CURVE, SoundCurve, soundCurve, WriteAsset_SoundCurve)
        XENON_ASSET_CASE(ASSET_TYPE_LOADED_SOUND, LoadedSound, loadedSound, WriteAsset_LoadedSound)
        XENON_ASSET_CASE(ASSET_TYPE_CLIPMAP, ClipMap, clipMap, WriteAsset_ClipMap)
        XENON_ASSET_CASE(ASSET_TYPE_COMWORLD, ComWorld, comWorld, WriteAsset_ComWorld)
        XENON_ASSET_CASE(ASSET_TYPE_GLASSWORLD, GlassWorld, glassWorld, WriteAsset_GlassWorld)
        XENON_ASSET_CASE(ASSET_TYPE_PATHDATA, IW5::PathData, pathData, WriteAsset_PathData)
        XENON_ASSET_CASE(ASSET_TYPE_MAP_ENTS, IW5::MapEnts, mapEnts, WriteAsset_MapEnts)
        XENON_ASSET_CASE(ASSET_TYPE_FXWORLD, FxWorld, fxWorld, WriteAsset_FxWorld)
        XENON_ASSET_CASE(ASSET_TYPE_GFXWORLD, GfxWorld, gfxWorld, WriteAsset_GfxWorld)
        XENON_ASSET_CASE(ASSET_TYPE_LIGHT_DEF, LightDef, lightDef, WriteAsset_LightDef)
        XENON_ASSET_CASE(ASSET_TYPE_FONT, Font, font, WriteAsset_Font)
        XENON_ASSET_CASE(ASSET_TYPE_MENULIST, IW5::MenuList, menuList, WriteAsset_MenuList)
        XENON_ASSET_CASE(ASSET_TYPE_MENU, IW5::menuDef_t, menu, WriteAsset_MenuDef)
        XENON_ASSET_CASE(ASSET_TYPE_ATTACHMENT, WeaponAttachment, attachment, WriteAsset_WeaponAttachment)
        XENON_ASSET_CASE(ASSET_TYPE_WEAPON, WeaponCompleteDef, weapon, WriteAsset_WeaponCompleteDef)
        XENON_ASSET_CASE(ASSET_TYPE_SNDDRIVER_GLOBALS, SndDriverGlobals, sndDriverGlobals, WriteAsset_SndDriverGlobals)
        XENON_ASSET_CASE(ASSET_TYPE_FX, FxEffectDef, fx, WriteAsset_FxEffectDef)
        XENON_ASSET_CASE(ASSET_TYPE_IMPACT_FX, FxImpactTable, impactFx, WriteAsset_FxImpactTable)
        XENON_ASSET_CASE(ASSET_TYPE_SURFACE_FX, SurfaceFxTable, surfaceFx, WriteAsset_SurfaceFxTable)
        XENON_ASSET_CASE(ASSET_TYPE_VEHICLE_TRACK, IW5::VehicleTrack, vehicleTrack, WriteAsset_VehicleTrack)
        XENON_ASSET_CASE(ASSET_TYPE_TRACER, TracerDef, tracerDef, WriteAsset_TracerDef)
        XENON_ASSET_CASE(ASSET_TYPE_VEHICLE, Vehicle, vehicle, WriteAsset_Vehicle)
        XENON_ASSET_CASE(ASSET_TYPE_STRUCTURED_DATA_DEF, IW5::StructuredDataDefSet, structuredDataDefSet, WriteAsset_StructuredDataDefSet)
        XENON_ASSET_CASE(ASSET_TYPE_ADDON_MAP_ENTS, AddonMapEnts, addonMapEnts, WriteAsset_AddonMapEnts)

#undef XENON_ASSET_CASE

    default:
        throw WritingException(std::format("IW5 Xenon zone writing: unsupported asset type {}.", static_cast<unsigned>(varXAsset->type)));
    }
}

void ContentWriter::WriteXAssetArray(const bool atStreamStart, const size_t count)
{
    assert(varXAsset != nullptr);

    if (atStreamStart)
    {
        const auto fill = m_stream->WriteWithFill(sizeof(XAssetWire) * count);
        varXAssetWritten = fill.Offset();

        for (size_t index = 0; index < count; index++)
        {
            const auto offset = index * sizeof(XAssetWire);
            auto* dest = static_cast<char*>(fill.Offset().Offset()) + offset;
            WriteBE32S(dest, 0, static_cast<int32_t>(varXAsset[index].type));
        }
    }

    for (size_t index = 0; index < count; index++)
    {
        WriteXAsset(false);
        varXAsset++;
        varXAssetWritten.Inc(sizeof(XAssetWire));
    }
}

void ContentWriter::IndexZoneAssets()
{
    for (auto& map : m_zone_assets)
        map.clear();
    m_string_values.clear();
    for (auto& buffers : m_surface_buffers)
        buffers.clear();
    m_asset_zones.clear();
    const auto end = m_zone.m_pools.end();
    for (auto i = m_zone.m_pools.begin(); i != end; ++i)
    {
        m_asset_zones.emplace((*i)->m_ptr, (*i)->m_zone);
        const auto type = static_cast<int>((*i)->m_type);
        if (type < 0 || type >= ASSET_TYPE_COUNT)
            continue;
        std::string name = (*i)->m_name;
        if (!name.empty() && name[0] == ',')
            name.erase(0, 1);
        m_zone_assets[type].emplace(std::move(name), (*i)->m_ptr);
    }
}

// The game's linker writes a string of the assets once: every later string of the same value, of any asset, aliases it. A reference
// asset (name starting with ',') that shares a name with another, for example the image and the physics preset that are
// both named ",default", shares its name the same way. Hides ContentWriterBase::WriteXString for the asset writers of
// this game.
void ContentWriter::WriteXString(const bool atStreamStart)
{
    const char* string = *varXString;
    if (string && !m_writing_script_strings)
        string = m_string_values.emplace(string, string).first->second;
    auto* const field = varXString;
    varXString = &string;
    ContentWriterBase::WriteXString(atStreamStart);
    varXString = field;
}

ContentWriter::AssetZoneScope::AssetZoneScope(ContentWriter& writer, const void* asset)
    : m_writer(writer),
      m_previous(writer.m_script_string_zone)
{
    // A sub-asset that is not an asset of this zone was loaded with the asset that holds it.
    const auto found = writer.m_asset_zones.find(asset);
    if (found != writer.m_asset_zones.end())
        writer.m_script_string_zone = found->second != &writer.m_zone ? found->second : nullptr;
}

ContentWriter::AssetZoneScope::~AssetZoneScope()
{
    m_writer.m_script_string_zone = m_previous;
}

// An asset taken from another zone holds indices into that zone's script string table. An index that holds the same
// string in this zone's table is written as it is; any other is written as the index of its string here, which the
// global asset pools loader added when it took the asset over.
IW5::ScriptString ContentWriter::ZoneScriptString(const IW5::ScriptString value) const
{
    if (!m_script_string_zone)
        return value;

    const auto& source = m_script_string_zone->m_script_strings;
    const auto& target = m_zone.m_script_strings;
    if (value >= source.Count())
        throw WritingException(std::format("Script string {} is not in the table of zone \"{}\"", value, m_script_string_zone->m_name));

    const auto* string = source.CValue(value);
    if (value < target.Count())
    {
        const auto* same = target.CValue(value);
        if (same == string || (same && string && std::strcmp(same, string) == 0))
            return value;
    }

    try
    {
        return static_cast<IW5::ScriptString>(target.GetScriptString(string));
    }
    catch (const std::runtime_error&)
    {
        throw WritingException(std::format(
            "Script string \"{}\" of zone \"{}\" is not in the table of the zone being written", string ? string : "", m_script_string_zone->m_name));
    }
}

// Rewrites an array of big-endian script strings that was copied from a source image.
void ContentWriter::WriteZoneScriptStrings(void* dest, const size_t count) const
{
    if (!m_script_string_zone || !dest)
        return;
    auto* bytes = static_cast<uint8_t*>(dest);
    for (size_t i = 0; i < count; ++i)
    {
        const auto value = static_cast<IW5::ScriptString>((bytes[i * 2u] << 8u) | bytes[i * 2u + 1u]);
        WriteBE16(bytes, i * 2u, ZoneScriptString(value));
    }
}

void* ContentWriter::ResolveZoneAsset(void* ptr, const int type, const char* name) const
{
    if (!ptr || !name || type < 0 || type >= ASSET_TYPE_COUNT)
        return ptr;
    if (name[0] == ',')
        ++name;
    const auto found = m_zone_assets[type].find(name);
    return found != m_zone_assets[type].end() ? found->second : ptr;
}

// The CALLBACK block is the memory the game hands out while a zone loads (TU24 0x821E8D20: align the used size, then add
// the request; the size in the header is not checked). The writer replays every request in load order:
//   - sound file arrays, 16 bytes aligned to 4 (0x821E9000);
//   - vertex declarations: the D3D declarations created for each routing (0x8241F1E8, below);
//   - material and model link callbacks (0x821F4410, 0x821F46A0) once the asset is loaded.
// No other routine the loader reaches takes memory from it: D3D buffer and texture headers are filled in place, and
// shaders are not created while loading.
size_t ContentWriter::CallbackRequest(const size_t used, const size_t size, const size_t alignment)
{
    return (used + alignment - 1u) / alignment * alignment + size;
}

void ContentWriter::CallbackAlloc(const size_t size, const size_t alignment)
{
    m_callback_size = CallbackRequest(m_callback_size, size, alignment);
}

// TU24 0x8241F1E8 creates one D3D vertex declaration for each of 21 vertex shader routings. Routing r uses a stream
// whose source s has a register in row r of the table at 0x82048D28 (255: none); a routing that cannot place every
// stream of the declaration is skipped. Each declaration takes 12 bytes per stream plus 56 (D3D 0x820A8DC8, which
// counts the elements before the end marker), allocated with 16-byte alignment (XMemAlloc attributes 0x24800000).
void ContentWriter::CallbackAllocVertexDeclaration(const VertexDeclaration& declaration)
{
    m_callback_size = CallbackVertexDeclaration(m_callback_size, declaration);
}

size_t ContentWriter::CallbackVertexDeclaration(size_t used, const VertexDeclaration& declaration)
{
    static constexpr uint8_t ROUTING_REGISTER[21][9]{
        {0, 0,   0, 0,   255, 255, 255, 255, 255},
        {0, 0,   0, 0,   0,   255, 255, 255, 255},
        {0, 0,   0, 0,   0,   255, 255, 255, 255},
        {0, 0,   0, 0,   0,   255, 255, 255, 255},
        {0, 1,   1, 0,   0,   255, 255, 255, 255},
        {0, 1,   1, 0,   0,   255, 255, 255, 255},
        {0, 0,   0, 0,   0,   255, 255, 255, 255},
        {0, 0,   0, 0,   0,   255, 255, 255, 255},
        {0, 0,   0, 0,   0,   255, 255, 255, 255},
        {0, 0,   0, 0,   0,   1,   255, 255, 255},
        {0, 0,   0, 0,   0,   1,   255, 1,   255},
        {0, 0,   0, 0,   0,   1,   255, 255, 255},
        {0, 0,   0, 0,   0,   1,   255, 1,   255},
        {0, 0,   0, 0,   0,   1,   255, 1,   1  },
        {0, 0,   0, 0,   0,   1,   1,   255, 255},
        {0, 0,   0, 0,   0,   1,   1,   1,   255},
        {0, 0,   0, 0,   0,   1,   1,   1,   1  },
        {0, 0,   0, 0,   0,   1,   1,   255, 255},
        {0, 0,   0, 0,   0,   1,   1,   1,   255},
        {0, 0,   0, 0,   0,   1,   1,   1,   1  },
        {0, 255, 0, 255, 255, 255, 255, 255, 255},
    };
    const auto streamCount = declaration.streamCount;
    if (streamCount > VERTEX_DECLARATION_STREAM_COUNT)
        throw WritingException(std::format("Vertex declaration has {} streams; the game supports 13", streamCount));
    for (const auto& routing : ROUTING_REGISTER)
    {
        auto placed = true;
        for (size_t i = 0; i < streamCount && placed; ++i)
        {
            const auto source = declaration.routing[i].source;
            if (source >= std::size(routing))
                throw WritingException(std::format("Vertex declaration stream source {} is out of range", source));
            placed = routing[source] != 255u;
        }
        if (placed)
            used = CallbackRequest(used, 12u * streamCount + 56u, 16u);
    }
    return used;
}

void ContentWriter::ReserveCallbackBlock()
{
    const auto callback = (m_callback_size + 3u) & ~size_t{3u};

    m_stream->PushBlock(XFILE_BLOCK_CALLBACK);
    m_stream->IncBlockPos(callback);
    m_stream->PopBlock();
}

void ContentWriter::WriteContent(ZoneOutputStream& stream)
{
    m_stream = &stream;
    // As the game's linker: an asset written within another is aliased at the pointer that is followed by it, and only a
    // pointer in temp memory needs an insert pointer.
    m_stream->AliasPointerFields();
    IndexZoneAssets();
    m_callback_size = 0;

    MemoryManager memory;
    IW5::XAssetList assetList{};

    CreateXAssetList(assetList, memory);

    varXAssetList = &assetList;

    // TEMP holds no stream data; its size in the header is what the game reserves for it. The game
    // uses TEMP as a stack (leaving a TEMP block restores the position it had on entry), so a zone
    // needs its deepest nesting of TEMP records. The stock linker counts the asset list record in
    // front of that, although the game reads it into a global: stock sizes are the deepest
    // nesting plus the size of this record. Entering TEMP here reproduces that value.
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    const auto fillAccessor = m_stream->WriteWithFill(sizeof(XAssetListWire));
    varXAssetListWritten = fillAccessor.Offset();

    varScriptStringList = &varXAssetList->stringList;
    WriteBE32S(fillAccessor.Offset().Offset(), 0, varScriptStringList->count);
    WriteBE32S(fillAccessor.Offset().Offset(), 8, varXAssetList->assetCount);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);

    varScriptStringList = &varXAssetList->stringList;
    varScriptStringListWritten = varXAssetListWritten.AtOffset(0);
    WriteScriptStringList(false);

    // The game's linker gives every zone its asset array, an empty one too (the TU24 patch zones that change nothing).
    m_stream->Align(4);
    if (varXAssetList->assets != nullptr)
    {
        varXAsset = varXAssetList->assets;
        WriteXAssetArray(true, varXAssetList->assetCount);
    }
    m_stream->MarkFollowing(varXAssetListWritten.AtOffset(12));

    m_stream->PopBlock();
    m_stream->PopBlock();

    ReserveCallbackBlock();
}
