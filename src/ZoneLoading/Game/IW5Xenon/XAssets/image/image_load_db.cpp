#include "image_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "Utils/Endianness.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <iterator>

using namespace IW5Xenon;

namespace
{
    constexpr size_t IMAGE_WIRE_SIZE = sizeof(ImageWire);
}

Loader_Image::Loader_Image(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_IMAGE, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<Image>* Loader_Image::Load(Image** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    LoadPointer(asset);

    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_IMAGE, *asset);

    return m_asset_info;
}

void Loader_Image::LoadPointer(Image** asset)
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

// TU24 rule (DB_LinkXAssetEntry 0x821EA3F0 -> image link callback 0x821F2748 -> record
// consumer 0x821A7880): when an image is linked after its load, a non-zero GfxImage::cached
// (+0x47) takes the next four records (one per streams[] part) of the console language's
// block, in load order. Names starting with ',' (default references) return before the
// callback and take none. The counter starts at zero for every zone.
bool Loader_Image::IsStreamed(const Image& image)
{
    return image.opaque40To47[7] != 0u && !(image.name && image.name[0] == ',');
}

void Loader_Image::AssignStreamRecords(Image& image)
{
    image.streamFileNames = nullptr;
    image.streamLanguageFlags = 0u;
    std::memset(image.streamTableTail, 0, sizeof(image.streamTableTail));
    auto& context = m_context;
    if (!IsStreamed(image))
        return;
    if (context.m_image_stream_table.empty() && context.m_image_stream_count == 0u && !context.m_file_language_context)
        return; // not loaded from a fastfile (unit tests feed records explicitly)
    const auto index = context.m_image_stream_next++;
    const auto languages = context.m_image_stream_languages;
    if (languages == 0u || (index + 1u) * 4u > context.m_image_stream_count)
        throw InvalidAssetLengthException(ASSET_TYPE_IMAGE, "streamed image table record", static_cast<std::int32_t>(index));
    constexpr std::size_t RECORD = 12u, PARTS = 4u;
    auto* records = static_cast<std::uint8_t*>(m_zone.Memory().AllocRaw(RECORD * PARTS * languages));
    for (unsigned language = 0u; language < languages; ++language)
        std::memcpy(records + language * RECORD * PARTS,
                    &context.m_image_stream_table[(language * std::size_t{context.m_image_stream_count} + index * PARTS) * RECORD],
                    RECORD * PARTS);
    image.streamFileNames = records;
    image.streamLanguageFlags = context.m_file_language_context ? context.m_file_language_context->Flags() : 0u;
    std::memcpy(image.streamTableTail, context.m_image_stream_tail.data(), sizeof(image.streamTableTail));
}

void Loader_Image::LoadInline(Image** asset)
{
    // The console aligns the root's TEMP placement before its 112-byte wire
    // read. The host object must remain outside that block because its native
    // pointer widths differ from the Xenon record.
    m_stream.Alloc<void>(4u);
    auto* loaded = m_stream.AllocOutOfBlock<Image>(4u);
    const auto fill = m_stream.LoadWithFill(IMAGE_WIRE_SIZE);

    fill.FillArray(loaded->opaque00To38, 0x00u);
    fill.Fill(loaded->selectorBytePlus39, 0x39u);
    fill.FillArray(loaded->opaque3ATo3B, 0x3Au);
    fill.Fill(loaded->byteCountPlus3C, 0x3Cu);
    fill.FillArray(loaded->opaque40To47, 0x40u);
    fill.FillPtr(loaded->pixels, 0x48u);
    fill.FillArray(loaded->opaque4CTo6B, 0x4Cu);
    fill.FillPtr(loaded->name, 0x6Cu);

    loaded->byteCountPlus3C = endianness::FromBigEndian(loaded->byteCountPlus3C);
    auto encodedPixels = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(loaded->pixels));
    encodedPixels = endianness::FromBigEndian(encodedPixels);
    loaded->pixels = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(encodedPixels));
    auto encodedName = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(loaded->name));
    encodedName = endianness::FromBigEndian(encodedName);
    loaded->name = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(encodedName));

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_IMAGE, "image name pointer", 0);
    LoadPixels(*loaded);
    m_stream.PopBlock();
    // The game takes the records when the loaded image is linked.
    AssignStreamRecords(*loaded);
    *asset = loaded;
}

void Loader_Image::LoadPixels(Image& asset)
{
    if (!asset.pixels)
        return;

    // TU24 selects runtime block 2 only for selector byte 0x39 == 11. Runtime
    // blocks reserve and zero-fill bytes; they do not consume serialized data.
    const auto block = asset.selectorBytePlus39 == 11u ? XFILE_BLOCK_RUNTIME : XFILE_BLOCK_PHYSICAL;
    m_stream.PushBlock(block);
    asset.pixels = m_stream.Alloc<std::uint8_t>(4096u);
    m_stream.Load(asset.pixels, static_cast<size_t>(asset.byteCountPlus3C));
    m_stream.PopBlock();
}

XAssetInfo<Image>* Loader_Image::Link(Image** asset)
{
    auto* copy = m_memory.Alloc<Image>();
    std::memcpy(copy, *asset, sizeof(*copy));

    m_asset_info = reinterpret_cast<XAssetInfo<Image>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
