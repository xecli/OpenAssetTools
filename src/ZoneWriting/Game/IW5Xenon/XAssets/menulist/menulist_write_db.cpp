#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAsset_MenuList(IW5::MenuList* asset)
{
    const auto fill = m_stream->WriteWithFill(12u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, 12u);
    WriteBE32S(d, 4, asset->menuCount);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    WriteMenuString(asset->name, fill.Offset());
    // The game's linker gives every menu list its array of menus, an empty one too.
    if (asset->menuCount == 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(8));
    }
    else if (asset->menus)
    {
        const auto count = static_cast<size_t>(asset->menuCount);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(8));
        const auto pfill = m_stream->WriteWithFill(count * 4u);
        std::memset(pfill.Offset().Offset(), 0, count * 4u);
        for (size_t i = 0; i < count; ++i)
            WriteAssetPtr_MenuDef(asset->menus[i], pfill.Offset().AtOffset(i * 4u));
    }
    m_stream->PopBlock();
}
