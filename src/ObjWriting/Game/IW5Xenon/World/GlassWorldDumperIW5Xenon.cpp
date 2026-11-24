#include "GlassWorldDumperIW5Xenon.h"

#include "WorldDumpIW5Xenon.h"

#include <algorithm>

using namespace IW5Xenon;

namespace glass_world
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetGlassWorld::Type>& asset)
    {
        const auto& world = *asset.Asset();
        auto j = WorldJsonHeader("glassworld");
        if (const auto* data = world.g_glassData)
        {
            auto& jData = j["glassData"] = nlohmann::ordered_json::object();
            const auto& record = data->source;
            jData["damageToWeaken"] = record.damageToWeaken.Get();
            jData["damageToDestroy"] = record.damageToDestroy.Get();
            if (std::any_of(std::begin(record.pad14),
                            std::end(record.pad14),
                            [](const std::uint8_t b)
                            {
                                return b != 0u;
                            }))
                jData["pad"] = WorldHex(record.pad14, sizeof(record.pad14));
            if (data->glassPieces)
            {
                auto& jPieces = jData["pieces"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < data->pieceCount; i++)
                {
                    const auto& p = data->glassPieces[i].source;
                    nlohmann::ordered_json jPiece;
                    jPiece["damageTaken"] = p.damageTaken.Get();
                    jPiece["collapseTime"] = p.collapseTime.Get();
                    jPiece["lastStateChangeTime"] = p.lastStateChangeTime.Get();
                    jPiece["impactDir"] = p.impactDir;
                    jPiece["impactPos"] = {p.impactPos[0], p.impactPos[1]};
                    if (p.pad0B)
                        jPiece["pad"] = p.pad0B;
                    jPieces.push_back(std::move(jPiece));
                }
            }
            else if (data->pieceCount)
                jData["pieceCount"] = data->pieceCount;
            if (data->glassNames)
            {
                auto& jNames = jData["names"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < data->glassNameCount; i++)
                {
                    const auto& name = data->glassNames[i];
                    nlohmann::ordered_json jName;
                    jName["name"] = WorldName(name.nameStr);
                    jName["scriptName"] = name.source.name.Get();
                    if (name.pieceIndices)
                    {
                        auto& jIndices = jName["pieceIndices"] = nlohmann::ordered_json::array();
                        for (size_t k = 0u; k < name.pieceCount; k++)
                            jIndices.push_back(name.pieceIndices[k]);
                    }
                    else if (name.pieceCount)
                        jName["pieceCount"] = name.pieceCount;
                    jNames.push_back(std::move(jName));
                }
            }
            else if (data->glassNameCount)
                jData["nameCount"] = data->glassNameCount;
        }
        WriteWorldFiles(context, GLASSWORLD_FOLDER, asset.m_name, j, WorldBlobWriter());
    }
} // namespace glass_world
