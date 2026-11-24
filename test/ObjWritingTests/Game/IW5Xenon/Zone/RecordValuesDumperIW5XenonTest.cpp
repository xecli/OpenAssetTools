#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/RawFile/RawFileDumperIW5Xenon.h"
#include "Game/IW5Xenon/Sound/SndDriverGlobalsDumperIW5Xenon.h"
#include "Game/IW5Xenon/StructuredDataDef/StructuredDataDefDumperIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/AttachmentJsonDumperIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

// The values the IW5 Xbox 360 dumpers write for records the common file forms cannot describe; each is optional for the
// loaders.

TEST_CASE("RawFileDumperIW5Xenon: Writes an empty rawfile as an empty file except the zone's own", "[iw5xenon][rawfile][dumper]")
{
    Zone zone("code_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    // Nothing compressed at level 9.
    static constexpr char EMPTY[8]{'\x78', '\xDA', '\x03', '\x00', '\x00', '\x00', '\x00', '\x01'};
    for (const auto* name : {"codescripts/$default", "code_zone"})
    {
        auto* rawFile = zone.Memory().Alloc<IW5::RawFile>();
        rawFile->name = zone.Memory().Dup(name);
        rawFile->compressedLen = 8;
        rawFile->len = 0;
        rawFile->buffer = EMPTY;
        zone.m_pools.AddAsset<AssetRawFile>(std::make_unique<XAssetInfo<IW5::RawFile>>(ASSET_TYPE_RAWFILE, name, rawFile));
    }

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    raw_file::DumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("codescripts/$default");
    REQUIRE(file);
    CHECK(file->AsString().empty());
    CHECK_FALSE(mockOutput.GetMockedFile("code_zone"));
}

TEST_CASE("SndDriverGlobalsDumperIW5Xenon: Writes the block as stored", "[iw5xenon][sound][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* globals = zone.Memory().Alloc<SndDriverGlobals>();
    globals->name = "singleton";
    globals->reverbSettings = zone.Memory().Alloc<XaReverbSettings>(SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT);
    globals->reverbSettings[0].presetOverridden = 0x00560000;
    zone.m_pools.AddAsset<AssetSndDriverGlobals>(std::make_unique<XAssetInfo<SndDriverGlobals>>(ASSET_TYPE_SNDDRIVER_GLOBALS, "singleton", globals));

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    snd_driver_globals::DumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("snddriverglobals/singleton.bin");
    REQUIRE(file);
    const auto data = file->AsString();
    REQUIRE(data.size() == 0x548u);
    CHECK(static_cast<std::uint8_t>(data[1]) == 0x56u);
}

TEST_CASE("StructuredDataDefDumperIW5Xenon: Writes the values the text form has no field for", "[iw5xenon][structureddatadef][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();
    auto& memory = zone.Memory();

    auto* def = memory.Alloc<IW5::StructuredDataDef>();
    def->version = 1;
    def->indexedArrayCount = 2;
    def->indexedArrays = memory.Alloc<IW5::StructuredDataIndexedArray>(2);
    def->indexedArrays[0] = {
        .arraySize = 3, .elementType = {.type = IW5::DATA_INT, .u = {0u}},
             .elementSize = 4u
    };
    def->indexedArrays[1] = {
        .arraySize = 3, .elementType = {.type = IW5::DATA_INT, .u = {16777216u}},
             .elementSize = 4u
    };
    def->structCount = 1;
    def->structs = memory.Alloc<IW5::StructuredDataStruct>();
    def->structs[0].propertyCount = 3;
    def->structs[0].bitOffset = 96u;
    def->structs[0].size = 32;
    def->structs[0].properties = memory.Alloc<IW5::StructuredDataStructProperty>(3);
    def->structs[0].properties[0] = {
        .name = "alpha", .type = {.type = IW5::DATA_INDEXED_ARRAY, .u = {1u}},
             .offset = 8u, .validation = IW5::VALIDATION_NONE
    };
    def->structs[0].properties[1] = {
        .name = "beta", .type = {.type = IW5::DATA_INDEXED_ARRAY, .u = {0u}},
             .offset = 20u, .validation = IW5::VALIDATION_NONE
    };
    def->structs[0].properties[2] = {
        .name = "gamma", .type = {.type = IW5::DATA_INT, .u = {2427807232u}},
             .offset = 0u, .validation = IW5::VALIDATION_XP
    };
    def->rootType = {.type = IW5::DATA_STRUCT, .u = {0u}};
    def->size = 32u;

    auto* set = memory.Alloc<IW5::StructuredDataDefSet>();
    set->name = "mp/test.def";
    set->defCount = 1u;
    set->defs = def;
    zone.m_pools.AddAsset<AssetStructuredDataDefSet>(
        std::make_unique<XAssetInfo<IW5::StructuredDataDefSet>>(ASSET_TYPE_STRUCTURED_DATA_DEF, "mp/test.def", set));

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    structured_data_def::DumperIW5Xenon dumper;
    dumper.Dump(context);

    REQUIRE(mockOutput.GetMockedFile("mp/test.def"));
    const auto* file = mockOutput.GetMockedFile("mp/test.def.json");
    REQUIRE(file);
    const auto j = nlohmann::json::parse(file->AsString());
    CHECK(j["_type"] == "structureddatadefvalues");
    const auto& jDef = j["defs"][0];
    CHECK(jDef["def"] == 0);
    CHECK(jDef["indexedArrayOrder"] == nlohmann::json::parse("[[0, 0, 3, 4], [0, 16777216, 3, 4]]"));
    CHECK(jDef["structs"] == nlohmann::json::parse(R"([{"index": 0, "bitOffset": 96}])"));
    CHECK(jDef["properties"] == nlohmann::json::parse(R"([{"struct": 0, "name": "alpha", "array": 1}, {"struct": 0, "name": "beta", "array": 0},
                {"struct": 0, "name": "gamma", "validation": "xp", "typeData": 2427807232}])"));
}

TEST_CASE("AttachmentJsonDumperIW5Xenon: Names the null fields of the default attachment", "[iw5xenon][attachment][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* bare = zone.Memory().Alloc<WeaponAttachment>();
    bare->szInternalName = "defaultattachment";
    zone.m_pools.AddAsset<AssetAttachment>(std::make_unique<XAssetInfo<WeaponAttachment>>(ASSET_TYPE_ATTACHMENT, "defaultattachment", bare));
    auto* plain = zone.Memory().Alloc<WeaponAttachment>();
    plain->szInternalName = "plain";
    plain->szDisplayName = "WEAPON_PLAIN";
    plain->worldModels = zone.Memory().Alloc<XModel*>(16u);
    plain->viewModels = zone.Memory().Alloc<XModel*>(16u);
    zone.m_pools.AddAsset<AssetAttachment>(std::make_unique<XAssetInfo<WeaponAttachment>>(ASSET_TYPE_ATTACHMENT, "plain", plain));

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    attachment::JsonDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* bareFile = mockOutput.GetMockedFile("attachment/defaultattachment.json");
    const auto* plainFile = mockOutput.GetMockedFile("attachment/plain.json");
    REQUIRE(bareFile);
    REQUIRE(plainFile);
    CHECK(nlohmann::json::parse(bareFile->AsString())["nullFields"] == nlohmann::json::parse(R"(["displayName", "worldModels", "viewModels"])"));
    CHECK_FALSE(nlohmann::json::parse(plainFile->AsString()).contains("nullFields"));
}
