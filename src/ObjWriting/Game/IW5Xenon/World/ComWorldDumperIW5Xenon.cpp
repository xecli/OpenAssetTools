#include "ComWorldDumperIW5Xenon.h"

#include "WorldDumpIW5Xenon.h"

using namespace IW5Xenon;

namespace
{
    nlohmann::ordered_json Vec3(const std::uint8_t* p)
    {
        auto j = nlohmann::ordered_json::array();
        for (size_t i = 0u; i < 3u; i++)
            j.push_back(WorldFloatToJson(std::bit_cast<float>(WorldReadBe32(p + i * 4u))));
        return j;
    }

    nlohmann::ordered_json Float(const std::uint8_t* p)
    {
        return WorldFloatToJson(std::bit_cast<float>(WorldReadBe32(p)));
    }
} // namespace

namespace com_world
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetComWorld::Type>& asset)
    {
        const auto& world = *asset.Asset();
        auto j = WorldJsonHeader("comworld");
        j["isInUse"] = WorldReadBe32(world.source + 4u);
        if (world.primaryLights)
        {
            auto& jLights = j["primaryLights"] = nlohmann::ordered_json::array();
            for (size_t i = 0u; i < world.primaryLightCount; i++)
            {
                const auto& light = world.primaryLights[i];
                const auto* s = light.source;
                nlohmann::ordered_json jLight;
                jLight["type"] = s[0];
                jLight["canUseShadowMap"] = s[1];
                jLight["exponent"] = s[2];
                jLight["unused"] = s[3];
                jLight["color"] = Vec3(s + 4u);
                jLight["dir"] = Vec3(s + 16u);
                jLight["up"] = Vec3(s + 28u);
                jLight["origin"] = Vec3(s + 40u);
                jLight["radius"] = Float(s + 52u);
                jLight["cosHalfFovOuter"] = Float(s + 56u);
                jLight["cosHalfFovInner"] = Float(s + 60u);
                jLight["cosHalfFovExpanded"] = Float(s + 64u);
                jLight["rotationLimit"] = Float(s + 68u);
                jLight["translationLimit"] = Float(s + 72u);
                jLight["defName"] = WorldName(light.definitionName);
                jLights.push_back(std::move(jLight));
            }
        }
        WriteWorldFiles(context, COMWORLD_FOLDER, asset.m_name, j, WorldBlobWriter());
    }
} // namespace com_world
