#include "Game/IW5Xenon/XModel/XModelDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    Material* GivenMaterial(Zone& zone, const char* name)
    {
        auto* material = zone.Memory().Alloc<Material>();
        material->name = zone.Memory().Dup(name);
        return material;
    }
} // namespace

// A LOD whose surfaces are of another zone has no geometry to export: the model JSON names the surfaces, lists the
// material of each surface and keeps the bounds, radius and quantization the model holds; with no LOD file the single
// bone is the root bone name.
TEST_CASE("XModelDumperIW5Xenon: Describes a LOD of another zone's surfaces in the model JSON", "[iw5xenon][xmodel][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.m_script_strings.AddScriptString("tag_origin");
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    auto* surfs = zone.Memory().Alloc<XModelSurfs>();
    surfs->name = zone.Memory().Dup(",shared_case_lod0");
    zone.m_pools.AddAsset<AssetXModelSurfs>(std::make_unique<XAssetInfo<XModelSurfs>>(ASSET_TYPE_XMODEL_SURFS, ",shared_case_lod0", surfs));

    auto* model = zone.Memory().Alloc<XModel>();
    model->name = zone.Memory().Dup("case_variant");
    model->boneCount = 1u;
    model->rootBoneCount = 1u;
    model->surfaceCount = 2u;
    model->numLods = 1u;
    model->collLod = 0xFFu;
    model->lodInfo[0].dist = 500.0f;
    model->lodInfo[0].numsurfs = 2u;
    for (auto i = 0u; i < 3u; i++)
    {
        model->bounds.midPoint.v[i] = static_cast<float>(i + 1u);
        model->bounds.halfSize.v[i] = static_cast<float>(i + 4u);
    }
    model->radius = 9.0f;
    model->quantization = 0.25f;
    auto* names = zone.Memory().Alloc<std::uint8_t>(2u);
    names[1] = static_cast<std::uint8_t>(zone.m_script_strings.AddOrGetScriptString("tag_origin"));
    model->boneData[0] = names;
    model->materials = zone.Memory().Alloc<Material*>(2u);
    model->materials[0] = GivenMaterial(zone, "case_body");
    model->materials[1] = GivenMaterial(zone, ",case_decal");
    model->lodInfo[0].modelSurfs = surfs;
    zone.m_pools.AddAsset<AssetXModel>(std::make_unique<XAssetInfo<XModel>>(ASSET_TYPE_XMODEL, "case_variant", model))->m_zone = &zone;

    xmodel::DumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* jsonFile = mockOutput.GetMockedFile("xmodel/case_variant.json");
    REQUIRE(jsonFile);
    const auto json = nlohmann::json::parse(jsonFile->AsString());
    REQUIRE(json.at("lods").size() == 1u);
    const auto& lod = json.at("lods")[0];
    CHECK_FALSE(lod.contains("file"));
    CHECK(lod.at("surfaces") == "shared_case_lod0");
    CHECK(lod.at("materials") == nlohmann::json({"case_body", "case_decal"}));
    CHECK(lod.at("distance") == 500.0f);
    CHECK(json.at("bounds").at("center") == nlohmann::json({1.0f, 2.0f, 3.0f}));
    CHECK(json.at("bounds").at("halfSize") == nlohmann::json({4.0f, 5.0f, 6.0f}));
    CHECK(json.at("radius") == 9.0f);
    CHECK(json.at("quantization") == 0.25f);
    CHECK(json.at("rootBoneName") == "tag_origin");
    CHECK_FALSE(mockOutput.GetMockedFile("model_export/case_variant_lod0.glb"));
}
