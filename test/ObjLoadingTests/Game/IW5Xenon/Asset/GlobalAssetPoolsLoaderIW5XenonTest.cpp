#include "Game/IW5Xenon/IW5Xenon.h"
#include "Gdt/GdtLookup.h"
#include "IObjLoader.h"
#include "SearchPath/MockSearchPath.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <vector>

using namespace IW5Xenon;

namespace
{
    // A model of a loaded zone that uses a phys preset of that zone.
    void GivenLoadedModelWithPreset(Zone& loaded)
    {
        auto& memory = loaded.Memory();
        auto* preset = memory.Alloc<IW5::PhysPreset>();
        preset->name = memory.Dup("adopted_preset");
        preset->mass = 7.0f;
        auto* presetInfo =
            loaded.m_pools.AddAsset<AssetPhysPreset>(std::make_unique<XAssetInfo<IW5::PhysPreset>>(ASSET_TYPE_PHYSPRESET, "adopted_preset", preset));
        presetInfo->m_zone = &loaded;

        auto* model = memory.Alloc<XModel>();
        model->name = memory.Dup("adopted_model");
        model->physPreset = preset;
        auto* modelInfo = loaded.m_pools.AddAsset<AssetXModel>(std::make_unique<XAssetInfo<XModel>>(ASSET_TYPE_XMODEL,
                                                                                                    "adopted_model",
                                                                                                    model,
                                                                                                    std::vector<XAssetInfoGeneric*>{presetInfo},
                                                                                                    std::vector<scr_string_t>(),
                                                                                                    std::vector<IndirectAssetReference>()));
        modelInfo->m_zone = &loaded;
        loaded.Register();
    }
} // namespace

// An asset taken from a loaded zone uses the new zone's own assets where the new zone has them: here the phys preset loads
// from its file, so the zone writer writes that preset for the model, and data the preset shares with other assets of the
// new zone stays shared.
TEST_CASE("GlobalAssetPoolsLoaderIW5Xenon: An adopted asset depends on the new zone's own assets", "[iw5xenon][loading]")
{
    Zone loaded("LoadedZoneForAdoption", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedModelWithPreset(loaded);

    Zone zone("NewZoneForAdoption", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("physic/adopted_preset", R"(PHYSIC\mass\3.0)");
    AssetCreatorCollection creators(zone);
    GdtLookup gdt;
    IObjLoader::GetObjLoaderForGame(GameId::IW5XENON)->ConfigureCreatorCollection(creators, zone, searchPath, gdt);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    REQUIRE(creators.CreateAsset(ASSET_TYPE_XMODEL, "adopted_model", context).HasBeenSuccessful());
    const auto* model = zone.m_pools.GetAsset<AssetXModel>("adopted_model");
    const auto* preset = zone.m_pools.GetAsset<AssetPhysPreset>("adopted_preset");
    REQUIRE(model);
    REQUIRE(preset);
    CHECK(preset->m_zone == &zone);
    CHECK(preset->Asset()->mass == 3.0f);
    CHECK(std::ranges::find(model->m_dependencies, preset) != model->m_dependencies.end());
}

// Without an asset of its own, the new zone takes the loaded zone's asset as before.
TEST_CASE("GlobalAssetPoolsLoaderIW5Xenon: An adopted asset keeps the loaded zone's assets the new zone does not have", "[iw5xenon][loading]")
{
    Zone loaded("LoadedZoneForAdoption2", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedModelWithPreset(loaded);

    Zone zone("NewZoneForAdoption2", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    AssetCreatorCollection creators(zone);
    GdtLookup gdt;
    IObjLoader::GetObjLoaderForGame(GameId::IW5XENON)->ConfigureCreatorCollection(creators, zone, searchPath, gdt);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    REQUIRE(creators.CreateAsset(ASSET_TYPE_XMODEL, "adopted_model", context).HasBeenSuccessful());
    const auto* model = zone.m_pools.GetAsset<AssetXModel>("adopted_model");
    const auto* preset = zone.m_pools.GetAsset<AssetPhysPreset>("adopted_preset");
    REQUIRE(model);
    REQUIRE(preset);
    CHECK(preset->Asset() == loaded.m_pools.GetAsset<AssetPhysPreset>("adopted_preset")->Asset());
    CHECK(model->Asset()->physPreset == preset->Asset());
}
