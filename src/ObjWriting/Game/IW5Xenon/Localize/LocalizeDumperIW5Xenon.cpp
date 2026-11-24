#include "LocalizeDumperIW5Xenon.h"

#include "Dumping/Localize/StringFileDumper.h"
#include "Localize/LocalizeCommon.h"
#include "Utils/Logging/Log.h"

#include <format>
#include <vector>

using namespace IW5Xenon;

namespace localize
{
    void DumperIW5Xenon::Dump(AssetDumpingContext& context)
    {
        // Entries are written in zone order, so a zone linked from the dumped file holds them in the same order.
        std::vector<const XAssetInfo<AssetLocalize::Type>*> localizeAssets;
        for (const auto* info : context.m_zone.m_pools)
        {
            if (info->m_type == AssetLocalize::EnumEntry)
                localizeAssets.emplace_back(reinterpret_cast<const XAssetInfo<AssetLocalize::Type>*>(info));
        }
        if (localizeAssets.empty())
            return;

        const auto language = LocalizeCommon::GetNameOfLanguage(context.m_zone.m_language);
        const auto assetFile = context.OpenAssetFile(std::format("{}/localizedstrings/{}.str", language, context.m_zone.m_name));

        if (assetFile)
        {
            StringFileDumper stringFileDumper(context.m_zone, *assetFile);

            stringFileDumper.SetLanguageName(language);

            // Magic string. Original string files do have this config file. The purpose of the config file is unknown though.
            stringFileDumper.SetConfigFile(R"(C:/trees/cod3/cod3/bin/StringEd.cfg)");

            stringFileDumper.SetNotes("");

            for (const auto* localizeEntry : localizeAssets)
            {
                stringFileDumper.WriteLocalizeEntry(localizeEntry->m_name, localizeEntry->Asset()->value);
            }

            stringFileDumper.Finalize();
        }
        else
        {
            con::error("Could not create string file for dumping localized strings of zone '{}'", context.m_zone.m_name);
        }

        context.IncrementProgress();
    }
} // namespace localize
