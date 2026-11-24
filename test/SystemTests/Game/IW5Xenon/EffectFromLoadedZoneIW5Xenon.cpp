/*
This makes sure that an effect taken from a loaded zone keeps the script strings of its models when an asset created
from files holds it.

- The zone `ZoneA` contains the effect `fx_a`, whose one element draws the model `fx_model` with the bone name
  `tag_fxbone`, after three script strings the effect does not use
- The zone `EffectFromLoadedZone` is built while loading `ZoneA` from the impact table file `impactfx/impacts_b.json`,
  which names `fx_a`; the table holds the effect and the effect its model
- The model's bone name is expected to be `tag_fxbone` in the new zone's script string table
*/

#include "Game/IW5Xenon/Fx/FxRecordIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "SystemTestsPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace IW5Xenon;

namespace
{
    void WriteEffectZone(const fs::path& zonePath)
    {
        Zone zone("ZoneA", 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
        for (const auto* unused : {"unused_a", "unused_b", "unused_c"})
            zone.m_script_strings.AddOrGetScriptString(unused);
        const auto bone = zone.m_script_strings.AddOrGetScriptString("tag_fxbone");

        auto* model = zone.Memory().Alloc<XModel>();
        model->name = "fx_model";
        model->boneCount = 1u;
        model->rootBoneCount = 1u;
        model->boneData[0] = zone.Memory().Alloc<std::uint8_t>(2u);
        model->boneData[0][0] = static_cast<std::uint8_t>(bone >> 8u);
        model->boneData[0][1] = static_cast<std::uint8_t>(bone);
        auto* modelInfo = zone.m_pools.AddAsset<AssetXModel>(std::make_unique<XAssetInfo<XModel>>(ASSET_TYPE_XMODEL, model->name, model));

        auto* effect = zone.Memory().Alloc<FxEffectDef>();
        effect->name = "fx_a";
        effect->counts[1] = 1u;
        effect->source.elemDefCounts[1].Set(1u);
        effect->elementCount = 1u;
        effect->elements = zone.Memory().Alloc<FxElement>();
        auto& element = effect->elements[0];
        element.type = fx_record::ELEM_TYPE_MODEL;
        element.source.elemType = fx_record::ELEM_TYPE_MODEL;
        element.visualCount = 1u;
        element.source.visualCount = 1u;
        element.visualSlots = 1u;
        element.visuals = zone.Memory().Alloc<FxVisual>();
        element.visuals->model = model;
        zone.m_pools.AddAsset<AssetFx>(std::make_unique<XAssetInfo<FxEffectDef>>(ASSET_TYPE_FX,
                                                                                 effect->name,
                                                                                 effect,
                                                                                 std::vector<XAssetInfoGeneric*>{modelInfo},
                                                                                 std::vector<scr_string_t>{},
                                                                                 std::vector<IndirectAssetReference>{}));

        std::ofstream stream(zonePath, std::ios::binary);
        REQUIRE(ZoneWriting::WriteZone(stream, zone));
    }

    TEST_CASE("An effect taken from a loaded zone keeps its models' script strings inside an asset from files (IW5 Xenon)", "[iw5][xbox][system][simple]")
    {
        const auto testDir = oat::paths::GetSystemTestsDirectory() / "Game/IW5Xenon/EffectFromLoadedZone";
        const auto outputPath = oat::paths::GetTempDirectory("EffectFromLoadedZoneIW5Xenon");
        WriteEffectZone(outputPath / "ZoneA.ff");

        const auto testDirStr = testDir.string();
        const auto outputPathStr = outputPath.string();
        const auto zoneAPathStr = (outputPath / "ZoneA.ff").string();
        std::vector<const char*> argStrings{
            "SystemTests",
            "--verbose",
            "--load",
            zoneAPathStr.c_str(),
            "--asset-search-path",
            testDirStr.c_str(),
            "--source-search-path",
            testDirStr.c_str(),
            "--output-folder",
            outputPathStr.c_str(),
            "EffectFromLoadedZone",
        };
        LinkerArgs args;
        bool shouldContinue = true;
        REQUIRE(args.ParseArgs(static_cast<int>(argStrings.size()), argStrings.data(), shouldContinue));
        REQUIRE(shouldContinue);
        REQUIRE(Linker::Create(std::move(args))->Start());

        auto maybeZone = ZoneLoading::LoadZone((outputPath / "EffectFromLoadedZone.ff").string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);

        const auto* table = zone->m_pools.GetAsset<AssetImpactFx>("impacts_b");
        REQUIRE(table);
        const auto* effect = table->Asset()->table[1].nonflesh[IW5::SURF_TYPE_DEFAULT];
        REQUIRE(effect);
        REQUIRE(effect->elementCount == 1u);
        const auto* model = effect->elements[0].visuals->model;
        REQUIRE(model);
        REQUIRE(model->boneCount == 1u);
        REQUIRE(model->BoneName(0u) < zone->m_script_strings.Count());
        REQUIRE(zone->m_script_strings.Value(model->BoneName(0u)) == "tag_fxbone");
    }
} // namespace
