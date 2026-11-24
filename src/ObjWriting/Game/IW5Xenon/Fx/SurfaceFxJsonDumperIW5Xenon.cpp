#include "SurfaceFxJsonDumperIW5Xenon.h"

#include "Game/IW5Xenon/Fx/JsonSurfaceFxIW5Xenon.h"

#include <iomanip>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

namespace surface_fx
{
    void JsonDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetSurfaceFx::Type>& asset)
    {
        const auto& table = *asset.Asset();
        const auto assetFile = context.OpenAssetFile(GetSurfaceFxJsonFileName(asset.m_name));
        if (!assetFile)
            return;

        nlohmann::ordered_json jRoot;
        jRoot["_type"] = "surfacefx";
        jRoot["_version"] = 1;
        jRoot["_game"] = "iw5xenon";
        if (table.table)
        {
            auto& jTable = jRoot["table"] = nlohmann::ordered_json::array();
            for (size_t entry = 0u; entry < SURFACE_FX_TABLE_ENTRIES; entry++)
            {
                auto jEntry = nlohmann::ordered_json::object();
                for (size_t i = 0u; i < IW5::SURF_TYPE_COUNT; i++)
                {
                    const auto* effect = table.table[entry].surfaceEffect[i];
                    if (effect)
                        jEntry[IMPACT_FX_SURFACE_NAMES[i]] = effect->name[0] == ',' ? std::string(&effect->name[1]) : std::string(effect->name);
                }
                jTable.push_back(std::move(jEntry));
            }
        }
        *assetFile << std::setw(4) << jRoot << "\n";
    }
} // namespace surface_fx
