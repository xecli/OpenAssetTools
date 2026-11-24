#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;

namespace
{
    constexpr size_t SNDDRIVER_GLOBALS_WIRE_SIZE = 8u;
} // namespace

// ============================================================
// SndDriverGlobals — name + reverb settings table
// ============================================================

void ContentWriter::WriteAsset_SndDriverGlobals(SndDriverGlobals* asset)
{
    const auto fill = m_stream->WriteWithFill(SNDDRIVER_GLOBALS_WIRE_SIZE);

    std::memset(fill.Offset().Offset(), 0, SNDDRIVER_GLOBALS_WIRE_SIZE);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    if (asset->reverbSettings)
    {
        // A fixed table of reverb settings, one per preset.
        XaReverbSettings stored[SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT];
        std::memcpy(stored, asset->reverbSettings, sizeof(stored));
        for (auto& settings : stored)
            EndianSwapXaReverbSettings(settings);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0));
        m_stream->Write<const uint8_t>(reinterpret_cast<const uint8_t*>(stored), sizeof(stored));
    }
    varXString = &asset->name;
    varXStringWritten = fill.Offset().AtOffset(4);
    WriteXString(false);
    m_stream->PopBlock();
}
