#include "Game/IW5Xenon/Fx/LoaderFxIW5Xenon.h"

#include "Game/IW5Xenon/Fx/FxRecordIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    template<AssetDefinition Asset_t> typename Asset_t::Type* GivenAsset(Zone& zone, const std::string& name)
    {
        auto* asset = zone.Memory().Alloc<typename Asset_t::Type>();
        asset->name = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<Asset_t>(std::make_unique<XAssetInfo<typename Asset_t::Type>>(Asset_t::EnumEntry, name, asset));
        return asset;
    }

    class LoaderFixture
    {
    public:
        LoaderFixture()
            : zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              creators(zone),
              context(zone, &creators, &ignored),
              loader(fx::CreateLoaderIW5Xenon(zone.Memory(), searchPath))
        {
        }

        const FxEffectDef* Load(const std::string& name)
        {
            const auto result = loader->CreateAsset(name, context);
            if (!result.HasBeenSuccessful())
                return nullptr;
            return static_cast<const FxEffectDef*>(result.GetAssetInfo()->m_ptr);
        }

        Zone zone;
        MockSearchPath searchPath;
        AssetCreatorCollection creators;
        IgnoredAssetLookup ignored;
        AssetCreationContext context;
        std::unique_ptr<AssetCreator<AssetFx>> loader;
    };
} // namespace

TEST_CASE("LoaderFxIW5Xenon: Creates a hand-written effect with only the fields it uses", "[iw5xenon][fx][loading]")
{
    LoaderFixture fixture;
    auto* spark = GivenAsset<AssetMaterial>(fixture.zone, "gfx_test_spark");
    GivenAsset<AssetSound>(fixture.zone, "test_crackle");
    fixture.searchPath.AddFileData("fx/misc/test_new.json", R"({
        "_type": "fx", "_version": 1,
        "msecLoopingLife": 2000,
        "looping": [{
            "type": "sprite_billboard",
            "spawnLooping": {"intervalMsec": 100, "count": 1},
            "lifeSpanMsec": {"base": 500},
            "visuals": ["gfx_test_spark"],
            "visSamples": [{"base": {"color": [255, 128, 0, 255], "size": [4.0, 4.0], "scale": 1.0}}, {}]
        }],
        "oneShot": [{"type": "sound", "visuals": ["test_crackle"], "effectOnDeath": "misc/test_new"}]
    })");

    const auto* effect = fixture.Load("misc/test_new");
    REQUIRE(effect);
    CHECK(std::string(effect->name) == "misc/test_new");
    CHECK(effect->source.msecLoopingLife.Get() == 2000);
    // Without totalSize the effect takes the size of its parts: name, effect, two elements, two visual state samples
    CHECK(effect->source.totalSize.Get() == 14 + 52 + 2 * 256 + 2 * 48);
    CHECK(effect->counts[0] == 1u);
    CHECK(effect->counts[1] == 1u);
    CHECK(effect->counts[2] == 0u);
    CHECK(effect->source.elemDefCounts[0].Get() == 1u);
    CHECK(effect->source.elemDefCounts[1].Get() == 1u);
    REQUIRE(effect->elementCount == 2u);

    const auto& sprite = effect->elements[0];
    CHECK(sprite.type == 0u);
    CHECK(sprite.source.spawn.base.Get() == 100);
    CHECK(sprite.source.lifeSpanMsec.base.Get() == 500);
    CHECK(sprite.visualCount == 1u);
    CHECK(sprite.source.visualCount == 1u);
    REQUIRE(sprite.visuals);
    CHECK(sprite.visuals->material == spark);
    CHECK(sprite.velocity == nullptr);
    CHECK(sprite.stateCount == 1u);
    CHECK(sprite.source.visStateIntervalCount == 1u);
    REQUIRE(sprite.states);
    const auto& state = StoredRecordAt<FxVisStateSampleRecord>(sprite.states, 0u);
    CHECK(state.base.color[0] == 0xFFu);
    CHECK(state.base.color[1] == 0x80u);
    CHECK(state.base.color[2] == 0x00u);
    CHECK(state.base.color[3] == 0xFFu);
    CHECK(state.base.scale.Get() == 1.0f);

    const auto& sound = effect->elements[1];
    CHECK(sound.type == fx_record::ELEM_TYPE_SOUND);
    REQUIRE(sound.visuals);
    CHECK(std::string(sound.visuals->name) == "test_crackle");
    CHECK(std::string(sound.effectNames[1]) == "misc/test_new");

    // The material is held by the effect; the sound and the effect it names itself are named
    const auto* info = fixture.zone.m_pools.GetAsset(ASSET_TYPE_FX, "misc/test_new");
    REQUIRE(info);
    CHECK(info->m_dependencies.size() == 1u);
    CHECK(std::ranges::count(info->m_indirect_asset_references, IndirectAssetReference(ASSET_TYPE_SOUND, "test_crackle")) == 1);
    CHECK(std::ranges::count(info->m_indirect_asset_references, IndirectAssetReference(ASSET_TYPE_FX, "misc/test_new")) == 1);
}

TEST_CASE("LoaderFxIW5Xenon: Creates decals, trails and spot lights", "[iw5xenon][fx][loading]")
{
    LoaderFixture fixture;
    auto* markA = GivenAsset<AssetMaterial>(fixture.zone, "mark_a");
    auto* light = GivenAsset<AssetLightDef>(fixture.zone, "light_test");
    fixture.searchPath.AddFileData("fx/misc/test_parts.json", R"({
        "_type": "fx", "_version": 1,
        "oneShot": [
            {"type": "decal", "markVisuals": [["mark_a", null], [null, "mark_a"]]},
            {"type": "trail", "trail": {"repeatDist": 8, "verts": [{"pos": [1.0, 0.0]}], "inds": [0, 1, 513]}},
            {"type": "spot_light", "visuals": ["light_test"], "spotLight": {"exponent": 2}},
            {"type": "omni_light", "visualCount": 1}
        ]
    })");

    const auto* effect = fixture.Load("misc/test_parts");
    REQUIRE(effect);
    REQUIRE(effect->elementCount == 4u);

    const auto& decal = effect->elements[0];
    CHECK(decal.visualCount == 2u);
    REQUIRE(decal.visualSlots == 4u);
    CHECK(decal.visuals[0].material == markA);
    CHECK(decal.visuals[1].material == nullptr);
    CHECK(decal.visuals[3].material == markA);

    const auto& trail = effect->elements[1];
    REQUIRE(trail.trail);
    CHECK(trail.trail->source.repeatDist.Get() == 8);
    CHECK(trail.trail->vertexCount == 1u);
    CHECK(trail.trail->source.vertCount.Get() == 1u);
    CHECK(StoredRecordAt<FxTrailVertexRecord>(trail.trail->vertices, 0u).pos[0].Get() == 1.0f);
    CHECK(trail.trail->indexCount == 3u);
    CHECK(trail.trail->indices[4] == 2u);
    CHECK(trail.trail->indices[5] == 1u);

    const auto& spot = effect->elements[2];
    CHECK(spot.visuals->light == light);
    CHECK(spot.extendedSize == FX_SPOT_LIGHT_DEF_SIZE);
    CHECK(StoredRecordAt<FxSpotLightRecord>(spot.extended, 0u).exponent.Get() == 2);

    const auto& omni = effect->elements[3];
    CHECK(omni.visualCount == 1u);
    CHECK(omni.visuals->material == nullptr);
}

TEST_CASE("LoaderFxIW5Xenon: Rejects an effect whose parts do not fit its elements", "[iw5xenon][fx][loading]")
{
    LoaderFixture fixture;
    fixture.searchPath.AddFileData("fx/bad/trail_on_sprite.json", R"({"_type": "fx", "_version": 1, "oneShot": [{"type": "sprite_oriented", "trail": {}}]})");
    fixture.searchPath.AddFileData("fx/bad/visual_count.json",
                                   R"({"_type": "fx", "_version": 1, "oneShot": [{"type": "cloud", "visualCount": 3, "visuals": ["a", "b"]}]})");
    fixture.searchPath.AddFileData("fx/bad/samples.json", R"({"_type": "fx", "_version": 1, "oneShot": [{"velSamples": []}]})");
    fixture.searchPath.AddFileData("fx/bad/type.json", R"({"_type": "material", "_version": 1})");

    CHECK_FALSE(fixture.Load("bad/trail_on_sprite"));
    CHECK_FALSE(fixture.Load("bad/visual_count"));
    CHECK_FALSE(fixture.Load("bad/samples"));
    CHECK_FALSE(fixture.Load("bad/type"));
    CHECK_FALSE(fixture.loader->CreateAsset("bad/missing", fixture.context).HasTakenAction());
}
