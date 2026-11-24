#include "sound_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/loadedsound/loadedsound_load_db.h"
#include "Game/IW5Xenon/XAssets/soundcurve/soundcurve_load_db.h"
#include "Game/IW5Xenon/XAssets/speaker/speakermap_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

namespace
{
    [[noreturn]] void Reject(const char* field)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_SOUND, field, -1);
    }
} // namespace

Loader_Sound::Loader_Sound(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_SOUND, zone, stream, context),
      m_asset_info(nullptr),
      m_variant_count(0u)
{
}

LoadContext& Loader_Sound::Context() const
{
    return m_context;
}

XAssetInfo<Sound>* Loader_Sound::Load(Sound** value)
{
    assert(value);
    m_asset_info = nullptr;
    m_dependencies.clear();
    m_variant_count = 0u;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*value)
    {
        const auto type = GetZonePointerType(*value);
        if (type == ZonePointerType::FOLLOWING || type == ZonePointerType::INSERT)
        {
            const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
            LoadInline(value);
            if (type == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *value);
        }
        else
        {
            *value = m_stream.ConvertOffsetToAliasLookup(*value);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_SOUND, *value);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_Sound::LoadInline(Sound** value)
{
    const auto& context = Context().m_file_language_context;
    if (!context || context->VariantCount() == 0u)
        Reject("Sound missing or empty file language context");
    m_variant_count = context->VariantCount();
    auto* loaded = m_stream.AllocOutOfBlock<Sound>(4u);
    const auto fill = m_stream.LoadWithFill(sizeof(SoundWire));
    fill.FillPtr(loaded->name, 0u);
    EndianSwap(loaded->name);
    fill.FillPtr(loaded->aliases, 4u);
    EndianSwap(loaded->aliases);
    fill.Fill(loaded->count, 8u);
    EndianSwap(loaded->count);
    loaded->languageFlags = context->Flags();
    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->aliases, fill.BlockBuffer(4u));
    if (!loaded->name)
        Reject("Sound name");
    if (loaded->count < 0)
        Reject("Sound negative alias count");
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);
    LoadAliases(loaded->aliases, static_cast<size_t>(loaded->count));
    CollectDependencies(*loaded);
    m_stream.PopBlock();
    auto* copy = m_memory.Alloc<Sound>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<Sound>*>(LinkAsset(copy->name, copy, std::move(m_dependencies), {}, {}));
    *value = m_asset_info->Asset();
}

void Loader_Sound::LoadAliases(SoundAlias*& aliases, const size_t count)
{
    if (!aliases)
        return;
    auto& extents = Context().m_sound_alias_extents;
    if (GetZonePointerType(aliases) != ZonePointerType::FOLLOWING)
    {
        auto* resolved = static_cast<SoundAlias*>(m_stream.ConvertOffsetToPointerLookup(aliases).Expect());
        const auto extent = extents.find(resolved);
        if (extent == extents.end() || count > extent->second)
            Reject("Sound alias array extent");
        aliases = resolved;
        return;
    }
    if (count > std::numeric_limits<size_t>::max() / sizeof(SoundAliasWire) || count > std::numeric_limits<size_t>::max() / sizeof(SoundAlias))
        Reject("Sound alias array byte length");
    m_stream.Alloc<void>(4u);
    // Bound and read all wire roots before allocating expanded host records.
    const auto fill = m_stream.LoadWithFill(count * sizeof(SoundAliasWire));
    aliases = m_memory.Alloc<SoundAlias>(std::max(count, size_t{1u}));
    if (!count)
    {
        extents.emplace(aliases, 0u);
        return;
    }
    for (size_t i = 0u; i < count; ++i)
    {
        auto& alias = aliases[i];
        const auto root = fill.AtOffset(i * sizeof(SoundAliasWire));
        for (size_t j = 0u; j < 5u; ++j)
        {
            root.FillPtr(alias.strings[j], j * 4u);
            EndianSwap(alias.strings[j]);
            m_stream.AddPointerLookup(&alias.strings[j], root.BlockBuffer(j * 4u));
        }
        root.FillPtr(alias.files, 0x14u);
        EndianSwap(alias.files);
        root.FillArray(alias.opaque18, 0x18u);
        root.FillPtr(alias.curve, 0x5Cu);
        EndianSwap(alias.curve);
        root.FillArray(alias.opaque60, 0x60u);
        root.FillPtr(alias.speakers, 0x6Cu);
        EndianSwap(alias.speakers);
        m_stream.AddPointerLookup(&alias.files, root.BlockBuffer(0x14u));
        m_stream.AddPointerLookup(&alias.curve, root.BlockBuffer(0x5Cu));
        m_stream.AddPointerLookup(&alias.speakers, root.BlockBuffer(0x6Cu));
        extents.emplace(&alias, count - i);
    }
    Loader_SoundCurve curve(m_zone, m_stream, m_context);
    Loader_SpeakerMap speakers(m_zone, m_stream, m_context);
    for (size_t i = 0u; i < count; ++i)
    {
        auto& alias = aliases[i];
        for (auto& string : alias.strings)
        {
            varXString = &string;
            LoadXString(false);
        }
        LoadFiles(alias.files);
        curve.Load(&alias.curve);
        speakers.Load(&alias.speakers);
    }
}

void Loader_Sound::LoadFiles(SoundFile*& files)
{
    if (!files)
        return;
    auto& counts = Context().m_sound_file_counts;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    const auto type = GetZonePointerType(files);
    if (type != ZonePointerType::FOLLOWING && type != ZonePointerType::INSERT)
    {
        files = m_stream.ConvertOffsetToAliasLookup(files);
        const auto found = counts.find(files);
        if (found == counts.end() || found->second != m_variant_count)
            Reject("SoundFile alias variant extent");
        m_stream.PopBlock();
        return;
    }
    const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
    m_stream.Alloc<void>(4u);
    const auto fill = m_stream.LoadWithFill(size_t(m_variant_count) * sizeof(SoundFileWire));
    auto* variants = m_memory.Alloc<SoundFile>(m_variant_count);
    for (size_t i = 0u; i < m_variant_count; ++i)
    {
        auto& file = variants[i];
        const auto root = fill.AtOffset(i * sizeof(SoundFileWire));
        std::memcpy(&file.source, root.BlockBuffer(0u), sizeof(file.source));
        file.loaded = nullptr;
        file.directory = nullptr;
        file.filename = nullptr;
        if (file.source.type == 1u)
        {
            root.FillPtr(file.loaded, 4u);
            EndianSwap(file.loaded);
            m_stream.AddPointerLookup(&file.loaded, root.BlockBuffer(4u));
        }
        else if (file.source.data04 == 0u)
        {
            root.FillPtr(file.directory, 8u);
            EndianSwap(file.directory);
            root.FillPtr(file.filename, 12u);
            EndianSwap(file.filename);
            m_stream.AddPointerLookup(&file.directory, root.BlockBuffer(8u));
            m_stream.AddPointerLookup(&file.filename, root.BlockBuffer(12u));
        }
    }
    Loader_LoadedSound loaded(m_zone, m_stream, m_context);
    for (size_t i = 0u; i < m_variant_count; ++i)
    {
        auto& file = variants[i];
        m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
        if (file.source.type == 1u)
            loaded.Load(&file.loaded);
        else if (file.source.data04 == 0u)
        {
            varXString = &file.directory;
            LoadXString(false);
            varXString = &file.filename;
            LoadXString(false);
        }
        m_stream.PopBlock();
    }
    // The game's selected-variant copy uses a separate allocator (821EDD20).
    // Keep all variants for editing/writing; no serialized block is advanced.
    counts.emplace(variants, m_variant_count);
    files = variants;
    if (type == ZonePointerType::INSERT)
        m_stream.SetInsertedPointerAliasLookup(inserted, files);
    m_stream.PopBlock();
}

void Loader_Sound::CollectDependencies(const Sound& value)
{
    const auto add = [this](auto* asset, const XAssetType type)
    {
        if (!asset)
            return;
        auto* info = FindAssetInfoByPointer(m_zone, type, asset);
        if (!info)
            Reject("unregistered Sound dependency");
        if (std::find(m_dependencies.begin(), m_dependencies.end(), info) == m_dependencies.end())
            m_dependencies.push_back(info);
    };
    if (!value.aliases)
        return;
    for (size_t i = 0u; i < static_cast<size_t>(value.count); ++i)
    {
        const auto& alias = value.aliases[i];
        add(alias.curve, ASSET_TYPE_SOUND_CURVE);
        if (!alias.files)
            continue;
        const auto found = Context().m_sound_file_counts.find(alias.files);
        if (found == Context().m_sound_file_counts.end() || found->second != m_variant_count)
            Reject("SoundFile dependency extent");
        for (size_t j = 0u; j < m_variant_count; ++j)
            if (alias.files[j].source.type == 1u)
                add(alias.files[j].loaded, ASSET_TYPE_LOADED_SOUND);
    }
}
