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
    constexpr size_t LIGHTDEF_WIRE_SIZE = 24u;
} // namespace

void ContentWriter::WriteAssetPtr_LightDef(LightDef* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<LightDef*>(ResolveZoneAsset(ptr, ASSET_TYPE_LIGHT_DEF, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_LightDef(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// LightDef — 24-byte wire with name + 2 Image pointers
// ============================================================

void ContentWriter::WriteAsset_LightDef(LightDef* asset)
{
    const auto fill = m_stream->WriteWithFill(LIGHTDEF_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, LIGHTDEF_WIRE_SIZE);
    std::memcpy(d + 8, asset->opaque08, 4);
    std::memcpy(d + 16, asset->opaque10, 4);
    WriteBE32(d, 20, asset->word14);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);
    WriteAssetPtr_Image(asset->attenuation, fill.Offset().AtOffset(4));
    WriteAssetPtr_Image(asset->cucoloris, fill.Offset().AtOffset(12));
    m_stream->PopBlock();
}
