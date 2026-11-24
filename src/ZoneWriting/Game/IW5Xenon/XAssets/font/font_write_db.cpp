#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

namespace
{
    constexpr size_t FONT_WIRE_SIZE = 24u;
    constexpr size_t GLYPH_WIRE_SIZE = 24u;
} // namespace

// ============================================================
// Font — 24-byte wire with name + 2 Materials + glyph array
// ============================================================

void ContentWriter::WriteAsset_Font(Font* asset)
{
    const auto fill = m_stream->WriteWithFill(FONT_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, FONT_WIRE_SIZE);
    WriteBE32S(d, 4, asset->pixelHeight);
    WriteBE32S(d, 8, asset->glyphCount);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->fontName;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    WriteAssetPtr_Material(asset->material, fill.Offset().AtOffset(12));
    WriteAssetPtr_Material(asset->glowMaterial, fill.Offset().AtOffset(16));

    if (asset->glyphs && asset->glyphCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(20));
        // Glyphs are 24-byte records with big-endian floats.
        // Glyph has the stored layout (24 bytes).
        // Float fields need byte-swapping.
        for (int i = 0; i < asset->glyphCount; ++i)
        {
            const auto gfill = m_stream->WriteWithFill(GLYPH_WIRE_SIZE);
            auto* gd = static_cast<uint8_t*>(gfill.Offset().Offset());
            const auto& g = asset->glyphs[i];
            WriteBE16(gd, 0, g.letter);
            gd[2] = static_cast<uint8_t>(g.x0);
            gd[3] = static_cast<uint8_t>(g.y0);
            gd[4] = g.dx;
            gd[5] = g.pixelWidth;
            gd[6] = g.pixelHeight;
            gd[7] = 0;
            WriteBEFloat(gd, 8, g.s0);
            WriteBEFloat(gd, 12, g.t0);
            WriteBEFloat(gd, 16, g.s1);
            WriteBEFloat(gd, 20, g.t1);
        }
    }
    m_stream->PopBlock();
}
