#include "ImpactFxJsonDumperIW5Xenon.h"

#include "Game/IW5/Weapon/WeaponFields.h"
#include "Game/IW5Xenon/Fx/JsonImpactFxIW5Xenon.h"

#include <iomanip>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

static_assert(std::extent_v<decltype(IMPACT_FX_SURFACE_NAMES)> == IW5::SURF_TYPE_COUNT);
static_assert(std::extent_v<decltype(IMPACT_FX_FLESH_NAMES)> == IW5::FX_FLESHTYPE_COUNT);
static_assert(std::extent_v<decltype(IW5::impactTypeNames)> <= IMPACT_FX_TABLE_ROWS);

namespace
{
    std::string EffectName(const FxEffectDef* effect)
    {
        const char* name = effect->name;
        return name[0] == ',' ? std::string(&name[1]) : std::string(name);
    }

    std::string RowName(const size_t row)
    {
        return row < std::extent_v<decltype(IW5::impactTypeNames)> ? IW5::impactTypeNames[row] : std::to_string(row);
    }
} // namespace

namespace impact_fx
{
    void JsonDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetImpactFx::Type>& asset)
    {
        const auto& table = *asset.Asset();
        const auto assetFile = context.OpenAssetFile(GetImpactFxJsonFileName(asset.m_name));
        if (!assetFile)
            return;

        nlohmann::ordered_json jRoot;
        jRoot["_type"] = "impactfx";
        jRoot["_version"] = 1;
        jRoot["_game"] = "iw5xenon";
        if (table.table)
        {
            auto& jTable = jRoot["table"] = nlohmann::ordered_json::object();
            for (size_t row = 0u; row < IMPACT_FX_TABLE_ROWS; row++)
            {
                const auto& entry = table.table[row];
                auto jRow = nlohmann::ordered_json::object();
                for (size_t i = 0u; i < IW5::SURF_TYPE_COUNT; i++)
                {
                    if (entry.nonflesh[i])
                        jRow["nonflesh"][IMPACT_FX_SURFACE_NAMES[i]] = EffectName(entry.nonflesh[i]);
                }
                for (size_t i = 0u; i < IW5::FX_FLESHTYPE_COUNT; i++)
                {
                    if (entry.flesh[i])
                        jRow["flesh"][IMPACT_FX_FLESH_NAMES[i]] = EffectName(entry.flesh[i]);
                }
                if (!jRow.empty())
                    jTable[RowName(row)] = std::move(jRow);
            }
        }
        *assetFile << std::setw(4) << jRoot << "\n";
    }
} // namespace impact_fx
