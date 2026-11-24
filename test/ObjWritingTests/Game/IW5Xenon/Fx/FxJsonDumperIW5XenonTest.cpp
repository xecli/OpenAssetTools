#include "Game/IW5Xenon/Fx/FxJsonDumperIW5Xenon.h"

#include "Game/IW5Xenon/Fx/FxRecordIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    Material* GivenMaterial(Zone& zone, const std::string& name)
    {
        auto* material = zone.Memory().Alloc<Material>();
        material->name = zone.Memory().Dup(name.c_str());
        return material;
    }

    FxElement GivenElement(Zone& zone, const std::uint8_t type)
    {
        FxElement e{};
        e.type = type;
        e.source.elemType = type;
        e.visuals = zone.Memory().Alloc<FxVisual>(4);
        e.visualSlots = 1u;
        return e;
    }

    nlohmann::json DumpEffect(Zone& zone, FxEffectDef* effect)
    {
        zone.m_pools.AddAsset<AssetFx>(std::make_unique<XAssetInfo<FxEffectDef>>(ASSET_TYPE_FX, effect->name, effect));
        MockSearchPath mockObjPath;
        MockOutputPath mockOutput;
        AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
        fx::JsonDumperIW5Xenon dumper;
        dumper.Dump(context);
        const auto* file = mockOutput.GetMockedFile(std::string("fx/") + effect->name + ".json");
        REQUIRE(file);
        return nlohmann::json::parse(file->AsString());
    }
} // namespace

TEST_CASE("FxJsonDumperIW5Xenon: Dumps an effect's fields and elements by name", "[iw5xenon][fx][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* effect = zone.Memory().Alloc<FxEffectDef>();
    effect->name = "impacts/test_hit";
    effect->source.totalSize.Set(996);
    effect->counts[0] = 1u;
    effect->counts[1] = 1u;
    effect->elementCount = 2u;
    effect->elements = zone.Memory().Alloc<FxElement>(2);

    // A looping sprite with two velocity samples and a material, which names an effect on death
    auto& sprite = effect->elements[0];
    sprite = GivenElement(zone, 0u);
    sprite.source.spawn.base.Set(50);
    sprite.visualCount = 1u;
    sprite.visuals->material = GivenMaterial(zone, ",gfx_test_spark");
    sprite.velocityCount = 1u;
    sprite.velocity = zone.Memory().Alloc<std::uint8_t>(2 * FX_VEL_SAMPLE_SIZE);
    StoredRecordAt<FxVelStateSampleRecord>(sprite.velocity, 1u).local.velocity.base[2].Set(1.0f);
    sprite.effectNames[1] = "impacts/test_death";

    // A one-shot decal with two mark visuals and a spot light count without samples
    auto& decal = effect->elements[1];
    decal = GivenElement(zone, fx_record::ELEM_TYPE_DECAL);
    decal.source.spawn.base.Set(2);
    decal.visualCount = 2u;
    decal.visualSlots = 4u;
    decal.visuals[0].material = GivenMaterial(zone, "mark_a");
    decal.visuals[3].material = GivenMaterial(zone, "mark_d");
    decal.stateCount = 3u;

    const auto j = DumpEffect(zone, effect);
    CHECK(j["_type"] == "fx");
    CHECK(j["_version"] == 1);
    CHECK(j["totalSize"] == 996);
    REQUIRE(j["looping"].size() == 1u);
    REQUIRE(j["oneShot"].size() == 1u);
    CHECK(j["emission"].empty());

    const auto& jSprite = j["looping"][0];
    CHECK(jSprite["type"] == "sprite_billboard");
    CHECK(jSprite["spawnLooping"]["intervalMsec"] == 50);
    CHECK_FALSE(jSprite.contains("spawnOneShot"));
    CHECK(jSprite["visuals"] == nlohmann::json::array({"gfx_test_spark"}));
    CHECK_FALSE(jSprite.contains("visualCount"));
    REQUIRE(jSprite["velSamples"].size() == 2u);
    CHECK(jSprite["velSamples"][1]["local"]["velocity"]["base"][2] == 1.0);
    CHECK(jSprite["effectOnDeath"] == "impacts/test_death");
    CHECK_FALSE(jSprite.contains("effectOnImpact"));

    const auto& jDecal = j["oneShot"][0];
    CHECK(jDecal["type"] == "decal");
    CHECK(jDecal["spawnOneShot"]["base"] == 2);
    CHECK(jDecal["markVisuals"] == nlohmann::json::parse(R"([["mark_a", null], [null, "mark_d"]])"));
    CHECK_FALSE(jDecal.contains("visSamples"));
    CHECK(jDecal["visStateIntervalCount"] == 3);
}

TEST_CASE("FxJsonDumperIW5Xenon: Dumps trails, spark fountains and the visual count without visuals", "[iw5xenon][fx][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* effect = zone.Memory().Alloc<FxEffectDef>();
    effect->name = "misc/test_trail";
    // The size the game's tools give it: name, effect, three elements, the trail by its index count and the spark fountain
    effect->source.totalSize.Set(16 + 52 + 3 * 256 + 36 + 2 * 22 + 52);
    effect->counts[2] = 3u;
    effect->elementCount = 3u;
    effect->elements = zone.Memory().Alloc<FxElement>(3);

    auto& trailElem = effect->elements[0];
    trailElem = GivenElement(zone, fx_record::ELEM_TYPE_TRAIL);
    trailElem.trail = zone.Memory().Alloc<FxTrail>();
    trailElem.trail->source.scrollTimeMsec.Set(100);
    trailElem.trail->vertexCount = 1u;
    trailElem.trail->vertices = zone.Memory().Alloc<std::uint8_t>(FX_TRAIL_VERTEX_SIZE);
    StoredRecordAt<FxTrailVertexRecord>(trailElem.trail->vertices, 0u).texCoord.Set(0.5f);
    trailElem.trail->indexCount = 2u;
    trailElem.trail->indices = zone.Memory().Alloc<std::uint8_t>(4);
    trailElem.trail->indices[1] = 1u;
    trailElem.trail->indices[2] = 1u;

    auto& fountain = effect->elements[1];
    fountain = GivenElement(zone, fx_record::ELEM_TYPE_SPARK_FOUNTAIN);
    fountain.extendedSize = FX_SPARK_FOUNTAIN_DEF_SIZE;
    fountain.extended = zone.Memory().Alloc<std::uint8_t>(FX_SPARK_FOUNTAIN_DEF_SIZE);
    StoredRecordAt<FxSparkFountainRecord>(fountain.extended, 0u).sparkCount.Set(7);

    // An omni light draws nothing; its record still counts one visual
    auto& light = effect->elements[2];
    light = GivenElement(zone, fx_record::ELEM_TYPE_OMNI_LIGHT);
    light.visualCount = 1u;

    const auto j = DumpEffect(zone, effect);
    CHECK_FALSE(j.contains("totalSize"));
    REQUIRE(j["emission"].size() == 3u);
    const auto& jTrail = j["emission"][0]["trail"];
    CHECK(jTrail["scrollTimeMsec"] == 100);
    CHECK(jTrail["verts"][0]["texCoord"] == 0.5);
    CHECK(jTrail["inds"] == nlohmann::json::array({1, 256}));
    CHECK(j["emission"][0]["spawnOneShot"]["base"] == 0);
    CHECK(j["emission"][1]["sparkFountain"]["sparkCount"] == 7);
    CHECK_FALSE(j["emission"][2].contains("visuals"));
    CHECK(j["emission"][2]["visualCount"] == 1);
}
