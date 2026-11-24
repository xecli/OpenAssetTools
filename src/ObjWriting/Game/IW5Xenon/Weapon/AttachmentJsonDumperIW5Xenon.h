#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace attachment
{
    // Dumps weapon attachments in the IW5 attachment JSON form through the IW5 attachment dumper.
    class JsonDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetAttachment>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetAttachment::Type>& asset) override;
    };
} // namespace attachment
