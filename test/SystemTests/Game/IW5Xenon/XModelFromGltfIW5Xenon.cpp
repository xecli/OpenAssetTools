#include "Game/IW5Xenon/IW5Xenon.h"
#include "Gdt/GdtLookup.h"
#include "IObjLoader.h"
#include "SearchPath/MockSearchPath.h"
#include "XModel/Gltf/GltfBinOutput.h"
#include "XModel/Gltf/GltfWriter.h"
#include "XModel/XModelCommon.h"

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

using namespace IW5Xenon;

namespace
{
    std::string TriangleGlb()
    {
        XModelCommon common;
        common.m_name = "triangle";
        common.m_vertices = {
            {.coordinates = {10, 10, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {0, 0}},
            {.coordinates = {12, 10, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {1, 0}},
            {.coordinates = {10, 14, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {0, 1}},
        };
        XModelMaterial material{};
        material.ApplyDefaults();
        material.name = "material";
        common.m_materials.push_back(material);
        common.m_objects.push_back({.name = "triangle", .materialIndex = 0, .m_faces = {XModelFace{{0, 1, 2}}}});
        std::ostringstream modelData(std::ios::binary);
        const gltf::BinOutput modelOutput(modelData);
        gltf::Writer::CreateWriter(&modelOutput, "iw5xenon", "test")->Write(common);
        return modelData.str();
    }
} // namespace

// A model without a console model file (a new or edited model) is built from its JSON and glTF LOD files, as IW5 PC
// builds one, with the surfaces of each LOD in an XModelSurfs of their own.
TEST_CASE("IW5 Xbox 360 models are built from their JSON and glTF files without console files", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",    "iw5"                                          },
        {"_type",    "xmodel"                                       },
        {"_version", 2                                              },
        {"flags",    0                                              },
        {"lods",     {{{"file", "triangle.glb"}, {"distance", 250}}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("triangle.glb", TriangleGlb());
    searchPath.AddFileData("xmodel/triangle.json", metadata.dump());
    searchPath.AddFileData("partclassification.csv", "");
    Zone zone("models", 0, GameId::IW5XENON, GamePlatform::XBOX);
    AssetCreatorCollection creators(zone);
    GdtLookup gdt;
    IObjLoader::GetObjLoaderForGame(GameId::IW5XENON)->ConfigureCreatorCollection(creators, zone, searchPath, gdt);
    IgnoredAssetLookup ignored;
    ignored.m_ignored_asset_lookup.emplace("material", ASSET_TYPE_MATERIAL);
    AssetCreationContext context(zone, &creators, &ignored);

    REQUIRE(creators.CreateAsset(ASSET_TYPE_XMODEL, "triangle", context).HasBeenSuccessful());
    const auto* asset = zone.m_pools.GetAsset<AssetXModel>("triangle");
    REQUIRE(asset);
    const auto& model = *asset->Asset();
    CHECK(model.boneCount == 1u);
    CHECK(model.surfaceCount == 1u);
    CHECK(model.numLods == 1u);
    CHECK(model.lodInfo[0].dist == 250.0f);

    // Bounds: the centre and half size of the triangle.
    CHECK_THAT(model.bounds.midPoint.v[0], Catch::Matchers::WithinAbs(11.0f, 0.0001f));
    CHECK_THAT(model.bounds.midPoint.v[1], Catch::Matchers::WithinAbs(12.0f, 0.0001f));
    CHECK_THAT(model.bounds.halfSize.v[0], Catch::Matchers::WithinAbs(1.0f, 0.0001f));

    REQUIRE(model.lodInfo[0].modelSurfs);
    CHECK(zone.m_pools.GetAsset<AssetXModelSurfs>("triangle_lod0"));
    REQUIRE(model.lodInfo[0].modelSurfs->surfaces);
    const auto& surface = model.lodInfo[0].modelSurfs->surfaces[0];
    CHECK(surface.vertexCount == 3u);
    CHECK(surface.triangleCount == 1u);
    CHECK(surface.vertices);
    CHECK(surface.triangles);
}

namespace
{
    struct ModelCreation
    {
        explicit ModelCreation(MockSearchPath& searchPath)
            : zone("models", 0, GameId::IW5XENON, GamePlatform::XBOX),
              creators(zone)
        {
            searchPath.AddFileData("partclassification.csv", "");
            IObjLoader::GetObjLoaderForGame(GameId::IW5XENON)->ConfigureCreatorCollection(creators, zone, searchPath, gdt);
            ignored.m_ignored_asset_lookup.emplace("material", ASSET_TYPE_MATERIAL);
        }

        Zone zone;
        AssetCreatorCollection creators;
        GdtLookup gdt;
        IgnoredAssetLookup ignored;
    };
} // namespace

// The JSON names the XModelSurfs of a LOD (as the dump does, with the name the zone stores); the surfaces built from the
// glTF file take that name.
TEST_CASE("IW5 Xbox 360 models build each LOD's surfaces under the name the JSON gives", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",    "iw5"                                                                          },
        {"_type",    "xmodel"                                                                       },
        {"_version", 2                                                                              },
        {"flags",    0                                                                              },
        {"lods",     {{{"file", "triangle.glb"}, {"distance", 250}, {"surfaces", "triangle_shape"}}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("triangle.glb", TriangleGlb());
    searchPath.AddFileData("xmodel/named.json", metadata.dump());
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "named", context).HasBeenSuccessful());
    const auto* surfs = creation.zone.m_pools.GetAsset<AssetXModelSurfs>("triangle_shape");
    REQUIRE(surfs);
    CHECK_FALSE(creation.zone.m_pools.GetAsset<AssetXModelSurfs>("named_lod0"));
    CHECK(creation.zone.m_pools.GetAsset<AssetXModel>("named")->Asset()->lodInfo[0].modelSurfs == surfs->Asset());
}

// A zone may list a model's surfaces before the model: xmodelsurfs/<name>.json names the model that builds them.
TEST_CASE("IW5 Xbox 360 surfaces listed on their own are built by the model their JSON names", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",    "iw5"                                                                    },
        {"_type",    "xmodel"                                                                 },
        {"_version", 2                                                                        },
        {"flags",    0                                                                        },
        {"lods",     {{{"file", "triangle.glb"}, {"distance", 250}, {"surfaces", "fx_shape"}}}},
    };
    const nlohmann::json surfsMetadata{
        {"_type",    "xmodelsurfs"},
        {"_version", 1            },
        {"model",    "owner"      },
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("triangle.glb", TriangleGlb());
    searchPath.AddFileData("xmodel/owner.json", metadata.dump());
    searchPath.AddFileData("xmodelsurfs/fx_shape.json", surfsMetadata.dump());
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL_SURFS, "fx_shape", context).HasBeenSuccessful());
    const auto* model = creation.zone.m_pools.GetAsset<AssetXModel>("owner");
    const auto* surfs = creation.zone.m_pools.GetAsset<AssetXModelSurfs>("fx_shape");
    REQUIRE(model);
    REQUIRE(surfs);
    CHECK(model->Asset()->lodInfo[0].modelSurfs == surfs->Asset());
}

// A LOD whose surfaces are of another zone: no geometry file, the surfaces by name with the material of each surface, and
// the bounds, radius and quantization from the JSON; a model without any LOD file has the JSON's root bone.
TEST_CASE("IW5 Xbox 360 models use the surfaces of another zone as the JSON describes them", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",        "iw5"                                                                                           },
        {"_type",        "xmodel"                                                                                        },
        {"_version",     2                                                                                               },
        {"flags",        0                                                                                               },
        {"rootBoneName", "tag_origin"                                                                                    },
        {"lods",         {{{"distance", 300}, {"surfaces", "other_zone_surfs"}, {"materials", {"material", "material"}}}}},
        {"bounds",       {{"center", {1.0, 2.0, 3.0}}, {"halfSize", {4.0, 5.0, 6.0}}}                                    },
        {"radius",       9.0                                                                                             },
        {"quantization", 0.25                                                                                            },
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("xmodel/variant.json", metadata.dump());
    ModelCreation creation(searchPath);
    creation.ignored.m_ignored_asset_lookup.emplace("other_zone_surfs", ASSET_TYPE_XMODEL_SURFS);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "variant", context).HasBeenSuccessful());
    const auto& model = *creation.zone.m_pools.GetAsset<AssetXModel>("variant")->Asset();
    CHECK(model.boneCount == 1u);
    CHECK(model.surfaceCount == 2u);
    CHECK(model.lodInfo[0].numsurfs == 2u);
    REQUIRE(model.lodInfo[0].modelSurfs);
    CHECK(std::string(model.lodInfo[0].modelSurfs->name) == ",other_zone_surfs");
    CHECK(model.bounds.midPoint.v[0] == 1.0f);
    CHECK(model.bounds.halfSize.v[2] == 6.0f);
    CHECK(model.radius == 9.0f);
    CHECK(model.quantization == 0.25f);
}
