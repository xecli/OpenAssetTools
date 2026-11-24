#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <bit>
#include <cstring>
#include <vector>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t SOUND_WIRE_SIZE = 12u;
    constexpr size_t SOUNDALIAS_WIRE_SIZE = 112u;
    constexpr size_t SOUNDFILE_WIRE_SIZE = 16u;
} // namespace

void ContentWriter::WriteAssetPtr_Sound(Sound* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<Sound*>(ResolveZoneAsset(ptr, ASSET_TYPE_SOUND, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_Sound(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// Sound — SoundWire 12 bytes + nested aliases
// ============================================================

void ContentWriter::WriteAsset_Sound(Sound* asset)
{
    const auto fill = m_stream->WriteWithFill(SOUND_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, SOUND_WIRE_SIZE);
    WriteBE32S(d, 8, asset->count);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    const unsigned variantCount = std::popcount(asset->languageFlags & 0x7FFFu);

    if (asset->aliases && asset->count > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        std::vector<ZoneOutputOffset> aliasOffsets;
        aliasOffsets.reserve(asset->count);
        for (int32_t i = 0; i < asset->count; ++i)
        {
            const auto& alias = asset->aliases[i];
            const auto afill = m_stream->WriteWithFill(SOUNDALIAS_WIRE_SIZE);
            auto* ad = static_cast<uint8_t*>(afill.Offset().Offset());
            std::memset(ad, 0, SOUNDALIAS_WIRE_SIZE);
            std::memcpy(ad + 0x18, alias.opaque18, 68);
            std::memcpy(ad + 0x60, alias.opaque60, 12);
            aliasOffsets.push_back(afill.Offset());
        }
        for (int32_t i = 0; i < asset->count; ++i)
        {
            const auto& alias = asset->aliases[i];
            const auto& aoff = aliasOffsets[i];
            for (int s = 0; s < 5; ++s)
            {
                if (alias.strings[s])
                {
                    varXString = const_cast<const char**>(&alias.strings[s]);
                    varXStringWritten = aoff.AtOffset(s * 4);
                    WriteXString(false);
                }
            }
            WriteSoundFiles(alias.files, variantCount, aoff.AtOffset(0x14));
            WriteAssetPtr_SoundCurve(alias.curve, aoff.AtOffset(0x5C));
            WriteSpeakerMap(alias.speakers, aoff.AtOffset(0x6C));
        }
    }
    m_stream->PopBlock();
}

void ContentWriter::WriteSoundFiles(SoundFile* files, unsigned variantCount, ZoneOutputOffset ptrWritten)
{
    if (!files || variantCount == 0)
        return;
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (!m_stream->ReusableShouldWrite(files, ptrWritten))
    {
        m_stream->PopBlock();
        return;
    }
    m_stream->Align(4);
    m_stream->ReusableAddOffset(files, variantCount);
    // TU24 0x821E9000 copies the selected language's 16-byte record of the array into CALLBACK.
    CallbackAlloc(16u, 4u);
    m_stream->MarkFollowing(ptrWritten);
    const auto fill = m_stream->WriteWithFill(variantCount * SOUNDFILE_WIRE_SIZE);
    for (unsigned i = 0; i < variantCount; ++i)
    {
        auto* fd = static_cast<uint8_t*>(fill.Offset().AtOffset(i * SOUNDFILE_WIRE_SIZE).Offset());
        std::memcpy(fd, &files[i].source, SOUNDFILE_WIRE_SIZE);
        // Only a loaded sound (offset 4) or a named stream file (offsets 8 and 12) is reached through pointers; a stream
        // file given by number keeps its words.
        if (files[i].source.type == 1u)
            ZeroPtrs(fd, {4});
        else if (files[i].source.data04 == 0u)
            ZeroPtrs(fd, {8, 12});
    }
    for (unsigned i = 0; i < variantCount; ++i)
    {
        auto& file = files[i];
        m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
        if (file.source.type == 1u)
            WriteAssetPtr_LoadedSound(file.loaded, fill.Offset().AtOffset(i * SOUNDFILE_WIRE_SIZE + 4));
        else if (file.source.data04 == 0u)
        {
            if (file.directory)
            {
                varXString = &file.directory;
                varXStringWritten = fill.Offset().AtOffset(i * SOUNDFILE_WIRE_SIZE + 8);
                WriteXString(false);
            }
            if (file.filename)
            {
                varXString = &file.filename;
                varXStringWritten = fill.Offset().AtOffset(i * SOUNDFILE_WIRE_SIZE + 12);
                WriteXString(false);
            }
        }
        m_stream->PopBlock();
    }
    m_stream->PopBlock();
}
