#include "AttachmentJsonDumperIW5Xenon.h"

#include "Game/IW5/Weapon/AttachmentJsonDumperIW5.h"
#include "Game/IW5Xenon/Weapon/PcStructuresIW5Xenon.h"

#include <string>
#include <vector>

using namespace IW5Xenon;

namespace attachment
{
    void JsonDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetAttachment::Type>& asset)
    {
        const auto& record = *asset.Asset();

        // The JSON form writes a display name and the world and view model arrays as empty values when they are null; a
        // stock attachment holds all three except the default attachment, which holds none of them. Name the ones that
        // are null, so the loader gives them back; without the list it creates them, as for every other attachment.
        std::vector<std::string> nullFields;
        if (!record.szDisplayName)
            nullFields.emplace_back("displayName");
        if (!record.worldModels)
            nullFields.emplace_back("worldModels");
        if (!record.viewModels)
            nullFields.emplace_back("viewModels");

        PcStructureConverter converter;
        attachment::JsonDumperIW5::DumpAttachment(context, asset.m_name, *converter.Convert(record), nullFields);
    }
} // namespace attachment
