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
#include <optional>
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

// A camo model ("surfacesFrom") points at the surfaces and bone arrays of its base model and has materials of its own.
TEST_CASE("IW5 Xbox 360 models with surfacesFrom share the base model's surfaces and bones", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json base{
        {"_game",    "iw5"                                          },
        {"_type",    "xmodel"                                       },
        {"_version", 2                                              },
        {"flags",    0                                              },
        {"lods",     {{{"file", "triangle.glb"}, {"distance", 250}}}},
    };
    const nlohmann::json camo{
        {"_game",        "iw5"                             },
        {"_type",        "xmodel"                          },
        {"_version",     2                                 },
        {"surfacesFrom", "base"                            },
        {"materials",    {{"material", "camo_material"}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("triangle.glb", TriangleGlb());
    searchPath.AddFileData("xmodel/base.json", base.dump());
    searchPath.AddFileData("xmodel/camo.json", camo.dump());
    ModelCreation creation(searchPath);
    creation.ignored.m_ignored_asset_lookup.emplace("camo_material", ASSET_TYPE_MATERIAL);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "camo", context).HasBeenSuccessful());
    const auto* baseAsset = creation.zone.m_pools.GetAsset<AssetXModel>("base");
    const auto* camoAsset = creation.zone.m_pools.GetAsset<AssetXModel>("camo");
    REQUIRE(baseAsset);
    REQUIRE(camoAsset);
    const auto& baseModel = *baseAsset->Asset();
    const auto& camoModel = *camoAsset->Asset();
    CHECK(std::string(camoModel.name) == "camo");
    CHECK(camoModel.lodInfo[0].modelSurfs == baseModel.lodInfo[0].modelSurfs);
    CHECK(camoModel.lodInfo[0].dist == 250.0f);
    for (auto i = 0u; i < 6u; i++)
        CHECK(camoModel.boneData[i] == baseModel.boneData[i]);
    CHECK(camoModel.radius == baseModel.radius);
    REQUIRE(camoModel.surfaceCount == 1u);
    REQUIRE(camoModel.materials[0]);
    CHECK(std::string(camoModel.materials[0]->name) == ",camo_material");
    CHECK(std::string(baseModel.materials[0]->name) == ",material");
}

// A material the base model does not use is refused, so a misspelt name does not leave the base material.
TEST_CASE("IW5 Xbox 360 models with surfacesFrom refuse materials the base model does not have", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json base{
        {"_game",    "iw5"                                          },
        {"_type",    "xmodel"                                       },
        {"_version", 2                                              },
        {"flags",    0                                              },
        {"lods",     {{{"file", "triangle.glb"}, {"distance", 250}}}},
    };
    const nlohmann::json camo{
        {"_game",        "iw5"                             },
        {"_type",        "xmodel"                          },
        {"_version",     2                                 },
        {"surfacesFrom", "base"                            },
        {"materials",    {{"materail", "camo_material"}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("triangle.glb", TriangleGlb());
    searchPath.AddFileData("xmodel/base.json", base.dump());
    searchPath.AddFileData("xmodel/camo.json", camo.dump());
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    CHECK(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "camo", context).HasFailed());
    CHECK_FALSE(creation.zone.m_pools.GetAsset<AssetXModel>("camo"));
}

namespace
{
    // A triangle on a skeleton whose bones are in a stored XModel order that is not breadth first: j_b (a child of
    // j_a) comes before j_c (a child of the root).
    std::string SkinnedTriangleGlb()
    {
        XModelCommon common;
        common.m_name = "skinned";
        common.m_vertices = {
            {.coordinates = {10, 10, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {0, 0}},
            {.coordinates = {12, 10, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {1, 0}},
            {.coordinates = {10, 14, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {0, 1}},
        };
        const auto bone = [](const char* name, const std::optional<unsigned> parent, const float z)
        {
            return XModelBone{
                .name = name,
                .parentIndex = parent,
                .scale = {1.0f, 1.0f, 1.0f},
                .globalOffset = {0.0f, 0.0f, z},
                .localOffset = {0.0f, 0.0f, 0.0f},
                .globalRotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f},
                .localRotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f},
            };
        };
        common.m_bones = {bone("tag_origin", std::nullopt, 0.0f), bone("j_a", 0u, 1.0f), bone("j_b", 1u, 2.0f), bone("j_c", 0u, 3.0f)};
        common.CalculateBoneLocalsFromGlobals();
        common.m_bone_weight_data.weights = {XModelBoneWeight{.boneIndex = 2u, .weight = 1.0f}};
        common.m_vertex_bone_weights = {
            {.weightOffset = 0u, .weightCount = 1u},
            {.weightOffset = 0u, .weightCount = 1u},
            {.weightOffset = 0u, .weightCount = 1u},
        };
        XModelMaterial material{};
        material.ApplyDefaults();
        material.name = "material";
        common.m_materials.push_back(material);
        common.m_objects.push_back({.name = "skinned", .materialIndex = 0, .m_faces = {XModelFace{{0, 1, 2}}}});
        std::ostringstream modelData(std::ios::binary);
        const gltf::BinOutput modelOutput(modelData);
        gltf::Writer::CreateWriter(&modelOutput, "iw5xenon", "test")->Write(common);
        return modelData.str();
    }
} // namespace

// A dumped model's bones are in the order the model stored them; linked again, they keep that order.
TEST_CASE("IW5 Xbox 360 models keep the stored bone order of their glTF skin", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",    "iw5"                                          },
        {"_type",    "xmodel"                                       },
        {"_version", 2                                              },
        {"flags",    0                                              },
        {"type",     "animated"                                     },
        {"lods",     {{{"file", "skinned.glb"}, {"distance", 250}}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("skinned.glb", SkinnedTriangleGlb());
    searchPath.AddFileData("xmodel/skinned.json", metadata.dump());
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "skinned", context).HasBeenSuccessful());
    const auto& model = *creation.zone.m_pools.GetAsset<AssetXModel>("skinned")->Asset();
    REQUIRE(model.boneCount == 4u);
    const auto& strings = creation.zone.m_script_strings;
    CHECK(strings[model.BoneName(0)] == "tag_origin");
    CHECK(strings[model.BoneName(1)] == "j_a");
    CHECK(strings[model.BoneName(2)] == "j_b");
    CHECK(strings[model.BoneName(3)] == "j_c");
}

// As the stock models: bones the table does not name take the hit location of their parent (a model named mp_... uses
// the multiplayer table), and the radius is the largest distance of a vertex from the origin.
TEST_CASE("IW5 Xbox 360 models inherit hit locations and take the stock radius", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",    "iw5"                                          },
        {"_type",    "xmodel"                                       },
        {"_version", 2                                              },
        {"flags",    0                                              },
        {"type",     "animated"                                     },
        {"lods",     {{{"file", "skinned.glb"}, {"distance", 250}}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("skinned.glb", SkinnedTriangleGlb());
    searchPath.AddFileData("xmodel/mp_skinned.json", metadata.dump());
    searchPath.AddFileData("partclassification_mp.csv", "J_A,torso_lower\n");
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "mp_skinned", context).HasBeenSuccessful());
    const auto& model = *creation.zone.m_pools.GetAsset<AssetXModel>("mp_skinned")->Asset();
    REQUIRE(model.boneCount == 4u);
    const auto* classes = model.boneData[4];
    CHECK(classes[0] == 0u); // tag_origin: not in the table, no parent
    CHECK(classes[1] == 5u); // j_a: torso_lower
    CHECK(classes[2] == 5u); // j_b: inherited from j_a
    CHECK(classes[3] == 0u); // j_c: inherited from tag_origin
    CHECK_THAT(model.radius, Catch::Matchers::WithinAbs(19.8997f, 0.001f));
}

// Stock first-person arms have no hit locations.
TEST_CASE("IW5 Xbox 360 viewhands have no hit locations", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",    "iw5"                                          },
        {"_type",    "xmodel"                                       },
        {"_version", 2                                              },
        {"flags",    0                                              },
        {"type",     "viewhands"                                    },
        {"lods",     {{{"file", "skinned.glb"}, {"distance", 250}}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("skinned.glb", SkinnedTriangleGlb());
    searchPath.AddFileData("xmodel/viewhands_skinned.json", metadata.dump());
    searchPath.AddFileData("partclassification.csv", "J_A,torso_lower\n");
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "viewhands_skinned", context).HasBeenSuccessful());
    const auto& model = *creation.zone.m_pools.GetAsset<AssetXModel>("viewhands_skinned")->Asset();
    REQUIRE(model.boneCount == 4u);
    for (auto i = 0u; i < 4u; i++)
        CHECK(model.boneData[4][i] == 0u);
}

namespace
{
    // A triangle whose vertices are blended: one vertex with one bone, two with two bones.
    std::string BlendedTriangleGlb()
    {
        XModelCommon common;
        common.m_name = "blended";
        common.m_vertices = {
            {.coordinates = {10, 10, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {0, 0}},
            {.coordinates = {12, 10, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {1, 0}},
            {.coordinates = {10, 14, 10}, .normal = {0, 0, 1}, .color = {1, 1, 1, 1}, .uv = {0, 1}},
        };
        const auto bone = [](const char* name, const std::optional<unsigned> parent, const float z)
        {
            return XModelBone{
                .name = name,
                .parentIndex = parent,
                .scale = {1.0f, 1.0f, 1.0f},
                .globalOffset = {0.0f, 0.0f, z},
                .localOffset = {0.0f, 0.0f, 0.0f},
                .globalRotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f},
                .localRotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f},
            };
        };
        common.m_bones = {bone("tag_origin", std::nullopt, 0.0f), bone("j_a", 0u, 1.0f), bone("j_b", 1u, 2.0f), bone("j_c", 2u, 3.0f)};
        common.CalculateBoneLocalsFromGlobals();
        common.m_bone_weight_data.weights = {
            XModelBoneWeight{.boneIndex = 1u, .weight = 1.0f },
            XModelBoneWeight{.boneIndex = 1u, .weight = 0.75f},
            XModelBoneWeight{.boneIndex = 2u, .weight = 0.25f},
            XModelBoneWeight{.boneIndex = 2u, .weight = 0.5f },
            XModelBoneWeight{.boneIndex = 3u, .weight = 0.5f },
        };
        common.m_vertex_bone_weights = {
            {.weightOffset = 0u, .weightCount = 1u},
            {.weightOffset = 1u, .weightCount = 2u},
            {.weightOffset = 3u, .weightCount = 2u},
        };
        XModelMaterial material{};
        material.ApplyDefaults();
        material.name = "material";
        common.m_materials.push_back(material);
        common.m_objects.push_back({.name = "blended", .materialIndex = 0, .m_faces = {XModelFace{{0, 1, 2}}}});
        std::ostringstream modelData(std::ios::binary);
        const gltf::BinOutput modelOutput(modelData);
        gltf::Writer::CreateWriter(&modelOutput, "iw5xenon", "test")->Write(common);
        return modelData.str();
    }

    std::uint16_t Be16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>(p[0] << 8u | p[1]);
    }
} // namespace

// The game skins blended vertices in pairs and needs an even vertex count for every weight count of a surface; the
// stock models fill an odd one up with a vertex of zeros that no triangle uses. Without it the game draws the vertices
// of the following weight counts from shifted data.
TEST_CASE("IW5 Xbox 360 blended surfaces have an even vertex count for every weight count", "[iw5xenon][system][xmodel]")
{
    const nlohmann::json metadata{
        {"_game",    "iw5"                                          },
        {"_type",    "xmodel"                                       },
        {"_version", 2                                              },
        {"flags",    0                                              },
        {"type",     "animated"                                     },
        {"lods",     {{{"file", "blended.glb"}, {"distance", 250}}}},
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("blended.glb", BlendedTriangleGlb());
    searchPath.AddFileData("xmodel/blended.json", metadata.dump());
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "blended", context).HasBeenSuccessful());
    const auto& model = *creation.zone.m_pools.GetAsset<AssetXModel>("blended")->Asset();
    REQUIRE(model.lodInfo[0].modelSurfs);
    REQUIRE(model.lodInfo[0].modelSurfs->surfaces);
    const auto& surface = model.lodInfo[0].modelSurfs->surfaces[0];

    // One real vertex with one bone and the fill vertex; two vertices with two bones.
    CHECK(surface.blendCounts[0] == 2);
    CHECK(surface.blendCounts[1] == 2);
    CHECK(surface.blendCounts[2] == 0);
    CHECK(surface.blendCounts[3] == 0);
    REQUIRE(surface.vertexCount == 4u);
    REQUIRE(surface.vertexStride == 20u);
    CHECK(Be16(surface.source + 0x02u) == 4u);
    CHECK(Be16(surface.source + 0x10u) == 2u);
    CHECK(Be16(surface.source + 0x12u) == 2u);

    // The fill vertex is the last of its weight count: zero bytes, bone offset 0.
    REQUIRE(surface.vertices);
    for (auto i = 0u; i < 20u; i++)
        CHECK(surface.vertices[20u + i] == 0u);
    REQUIRE(surface.blends);
    CHECK(Be16(surface.blends) == 1u * 64u); // the real vertex: j_a
    CHECK(Be16(surface.blends + 2u) == 0u);  // the fill vertex

    // No triangle uses it, and it sets no part bit (bone 0 has no vertex here).
    REQUIRE(surface.triangleCount == 1u);
    REQUIRE(surface.triangles);
    for (auto i = 0u; i < 3u; i++)
        CHECK(Be16(surface.triangles + i * 2u) != 1u);
    CHECK(surface.source[0x68u] == 0x70u); // bones 1, 2 and 3
    CHECK(model.lodInfo[0].modelSurfs->source[12u] == 0x70u);
}

// The game reads one half float per surface (XModel surface info) of every model it loads, without a null check, and
// every stock model has its memory use. Skinned and rigid models get both.
TEST_CASE("IW5 Xbox 360 models built from glTF have surface info and memory use", "[iw5xenon][system][xmodel]")
{
    const auto metadata = [](const char* file, const char* type)
    {
        return nlohmann::json{
            {"_game",    "iw5"                               },
            {"_type",    "xmodel"                            },
            {"_version", 2                                   },
            {"flags",    0                                   },
            {"type",     type                                },
            {"lods",     {{{"file", file}, {"distance", 250}}}},
        };
    };
    MockSearchPath searchPath;
    searchPath.AddFileData("skinned.glb", SkinnedTriangleGlb());
    searchPath.AddFileData("triangle.glb", TriangleGlb());
    searchPath.AddFileData("xmodel/skinned.json", metadata("skinned.glb", "animated").dump());
    searchPath.AddFileData("xmodel/triangle.json", metadata("triangle.glb", "rigid").dump());
    ModelCreation creation(searchPath);
    AssetCreationContext context(creation.zone, &creation.creators, &creation.ignored);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "skinned", context).HasBeenSuccessful());
    const auto& skinned = *creation.zone.m_pools.GetAsset<AssetXModel>("skinned")->Asset();
    REQUIRE(skinned.surfaceCount == 1u);
    REQUIRE(skinned.surfaceInfo);
    CHECK(Be16(skinned.surfaceInfo) != 0u);
    CHECK(skinned.memUsage > 292);

    REQUIRE(creation.creators.CreateAsset(ASSET_TYPE_XMODEL, "triangle", context).HasBeenSuccessful());
    const auto& rigid = *creation.zone.m_pools.GetAsset<AssetXModel>("triangle")->Asset();
    REQUIRE(rigid.surfaceCount == 1u);
    REQUIRE(rigid.surfaceInfo);
    CHECK(Be16(rigid.surfaceInfo) != 0u);
    CHECK(rigid.memUsage > 292);
}
