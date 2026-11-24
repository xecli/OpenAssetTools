#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5/IW5.h"

#include <string>
#include <vector>

namespace attachment
{
    class JsonDumperIW5 final : public AbstractAssetDumper<IW5::AssetAttachment>
    {
    public:
        // Dumps an attachment given as an IW5 structure.
        static void DumpAttachment(AssetDumpingContext& context, const std::string& assetName, const IW5::WeaponAttachment& attachment);

        // As above; nullFields names the record's pointer fields that are null although the JSON form writes them as empty
        // values (written as "nullFields" when not empty).
        static void DumpAttachment(AssetDumpingContext& context,
                                   const std::string& assetName,
                                   const IW5::WeaponAttachment& attachment,
                                   const std::vector<std::string>& nullFields);

    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5::AssetAttachment::Type>& asset) override;
    };
} // namespace attachment
