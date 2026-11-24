#include "Game/IW5Xenon/StructuredDataDef/LoaderStructuredDataDefIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    constexpr auto DEF_TEXT = R"(version 3
{
  enum ENUM_0
  {
    "first",
    "second"
  };

  struct root
  {
    int alpha[3];
    int beta[3];
    bool flags[ENUM_0];
    int gamma;
  };
}
)";

    const IW5::StructuredDataDefSet* LoadSet(MockSearchPath& searchPath, Zone& zone)
    {
        AssetCreatorCollection creators(zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(zone, &creators, &ignored);
        const auto loader = structured_data_def::CreateLoaderIW5Xenon(zone.Memory(), searchPath);
        if (!loader->CreateAsset("mp/test.def", context).HasBeenSuccessful())
            return nullptr;

        const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_STRUCTURED_DATA_DEF, "mp/test.def");
        return info ? static_cast<const IW5::StructuredDataDefSet*>(info->m_ptr) : nullptr;
    }

    const IW5::StructuredDataStructProperty* FindProperty(const IW5::StructuredDataStruct& gameStruct, const std::string& name)
    {
        for (auto i = 0; i < gameStruct.propertyCount; i++)
        {
            if (gameStruct.properties[i].name == name)
                return &gameStruct.properties[i];
        }
        return nullptr;
    }
} // namespace

TEST_CASE("LoaderStructuredDataDefIW5Xenon: Loads a definition from the common text form", "[iw5xenon][structureddatadef][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("mp/test.def", DEF_TEXT);

    const auto* set = LoadSet(searchPath, zone);
    REQUIRE(set);
    REQUIRE(set->defCount == 1u);
    const auto& def = set->defs[0];
    CHECK(def.version == 3);
    REQUIRE(def.enumCount == 1);
    REQUIRE(def.structCount == 1);

    // The reader makes an array for each property that uses one; every array table is allocated, as the game's linker
    // does.
    CHECK(def.indexedArrayCount == 2);
    CHECK(def.enumedArrayCount == 1);
    CHECK(def.indexedArrays != nullptr);

    const auto* gamma = FindProperty(def.structs[0], "gamma");
    REQUIRE(gamma);
    CHECK(gamma->validation == IW5::VALIDATION_NONE);
    CHECK(gamma->type.u.stringDataLength == 0u);
    CHECK(def.structs[0].bitOffset == 0u);
}

TEST_CASE("LoaderStructuredDataDefIW5Xenon: Applies the optional values file", "[iw5xenon][structureddatadef][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("mp/test.def", DEF_TEXT);
    // Two stored arrays of one shape (the reader makes one), the properties naming theirs, a validation, an unused type
    // word and a struct bit offset.
    searchPath.AddFileData("mp/test.def.json", R"({
    "_type": "structureddatadefvalues",
    "_version": 1,
    "_game": "iw5",
    "defs": [
        {
            "def": 0,
            "properties": [
                { "struct": 0, "name": "alpha", "array": 1 },
                { "struct": 0, "name": "beta", "array": 0 },
                { "struct": 0, "name": "gamma", "validation": "increaseclamp", "typeData": 2427807232 }
            ],
            "indexedArrayOrder": [ [0, 0, 3, 4], [0, 16777216, 3, 4] ],
            "structs": [ { "index": 0, "bitOffset": 96 } ]
        }
    ]
})");

    const auto* set = LoadSet(searchPath, zone);
    REQUIRE(set);
    const auto& def = set->defs[0];
    REQUIRE(def.indexedArrayCount == 2);
    CHECK(def.indexedArrays[0].arraySize == 3);
    CHECK(def.indexedArrays[0].elementType.type == IW5::DATA_INT);
    CHECK(def.indexedArrays[1].elementType.u.stringDataLength == 16777216u);
    CHECK(def.indexedArrays[1].elementSize == 4u);

    const auto& root = def.structs[0];
    CHECK(root.bitOffset == 96u);
    const auto* alpha = FindProperty(root, "alpha");
    const auto* beta = FindProperty(root, "beta");
    const auto* gamma = FindProperty(root, "gamma");
    REQUIRE(alpha);
    REQUIRE(beta);
    REQUIRE(gamma);
    CHECK(alpha->type.u.indexedArrayIndex == 1);
    CHECK(beta->type.u.indexedArrayIndex == 0);
    CHECK(gamma->validation == IW5::VALIDATION_INCREASECLAMP);
    CHECK(gamma->type.u.stringDataLength == 2427807232u);
}

TEST_CASE("LoaderStructuredDataDefIW5Xenon: Refuses a values file naming a property that does not exist", "[iw5xenon][structureddatadef][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("mp/test.def", DEF_TEXT);
    searchPath.AddFileData(
        "mp/test.def.json",
        R"({"_type": "structureddatadefvalues", "_version": 1, "_game": "iw5", "defs": [{"def": 0, "properties": [{"struct": 0, "name": "delta", "validation": "xp"}]}]})");

    CHECK_FALSE(LoadSet(searchPath, zone));
}
