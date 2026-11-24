#include "Game/IW5Xenon/Fx/FxRecordIW5Xenon.h"

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    JsonFxElem GivenElem()
    {
        JsonFxElem elem;
        elem.type = "spark_fountain";
        elem.flags = 0x12345678u;
        elem.spawnOneShot = JsonFxIntRange{.base = 3, .amplitude = -2};
        elem.spawnRange = {.base = 1.5f, .amplitude = -0.25f};
        elem.spawnFrustumCullRadius = 64.0f;
        elem.lifeSpanMsec = {.base = 1000, .amplitude = 250};
        elem.spawnOrigin[2] = {.base = -0.0f, .amplitude = 8.0f};
        elem.angularVelocity[1] = {.base = 90.0f, .amplitude = 0.0f};
        elem.reflectionFactor = {.base = 1.0f, .amplitude = 0.0f};
        elem.atlas = {.behavior = 2u, .index = 1u, .fps = 30u, .loopCount = 4u, .colIndexBits = 2u, .rowIndexBits = 3u, .entryCount = -7};
        elem.collBounds.halfSize = {1.0f, 2.0f, 3.0f};
        elem.emitDistVariance = {.base = 0.5f, .amplitude = 0.125f};
        elem.sortOrder = 5u;
        elem.lightingFrac = 255u;
        elem.useItemClip = 1u;
        elem.fadeInfo = 2u;
        elem.randomSeed = -1;
        return elem;
    }
} // namespace

TEST_CASE("FxRecordIW5Xenon: Writes element fields big-endian at the record offsets", "[iw5xenon][fx]")
{
    FxElemDefRecord record{};
    std::string error;
    REQUIRE(fx_record::WriteElem(GivenElem(), false, record, error));

    CHECK(fx_record::GetU32(StoredBytes(record), 0x00u) == 0x12345678u);
    CHECK(fx_record::GetU32(StoredBytes(record), 0x04u) == 3u);
    CHECK(fx_record::GetU32(StoredBytes(record), 0x08u) == 0xFFFFFFFEu);
    CHECK(fx_record::GetU32(StoredBytes(record), 0x0Cu) == 0x3FC00000u);
    CHECK(fx_record::GetU32(StoredBytes(record), 0x30u) == 1000u);
    CHECK(fx_record::GetU32(StoredBytes(record), 0x48u) == 0x80000000u);
    CHECK(StoredBytes(record)[0xA8u] == 2u);
    CHECK(StoredBytes(record)[0xAAu] == 30u);
    CHECK(StoredBytes(record)[0xAEu] == 0xFFu);
    CHECK(StoredBytes(record)[0xAFu] == 0xF9u);
    CHECK(record.elemType == fx_record::ELEM_TYPE_SPARK_FOUNTAIN);
    CHECK(fx_record::GetU32(StoredBytes(record), 0xD4u) == 0x40400000u);
    CHECK(StoredBytes(record)[0xF8u] == 5u);
    CHECK(StoredBytes(record)[0xF9u] == 255u);
    CHECK(fx_record::GetU32(StoredBytes(record), 0xFCu) == 0xFFFFFFFFu);
    // Pointers and the counts next to the arrays are left to the loader
    CHECK(record.velSamples.Get() == 0u);
    CHECK(record.visualCount == 0u);
}

TEST_CASE("FxRecordIW5Xenon: Reads back the fields it writes", "[iw5xenon][fx]")
{
    const auto elem = GivenElem();
    FxElemDefRecord record{};
    std::string error;
    REQUIRE(fx_record::WriteElem(elem, false, record, error));

    JsonFxElem read;
    fx_record::ReadElem(record, false, read);
    CHECK(nlohmann::json(read) == nlohmann::json(elem));
    // -0.0 keeps its sign
    CHECK(std::signbit(read.spawnOrigin[2].base));
}

TEST_CASE("FxRecordIW5Xenon: The spawn field follows the element's list", "[iw5xenon][fx]")
{
    FxElemDefRecord record{};
    std::string error;
    JsonFxElem looping;
    looping.spawnLooping = JsonFxSpawnLooping{.intervalMsec = 200, .count = 4};
    REQUIRE(fx_record::WriteElem(looping, true, record, error));
    CHECK(fx_record::GetU32(StoredBytes(record), 0x04u) == 200u);
    CHECK(fx_record::GetU32(StoredBytes(record), 0x08u) == 4u);

    JsonFxElem read;
    fx_record::ReadElem(record, true, read);
    REQUIRE(read.spawnLooping);
    CHECK(read.spawnLooping->intervalMsec == 200);
    CHECK_FALSE(read.spawnOneShot);

    CHECK_FALSE(fx_record::WriteElem(looping, false, record, error));
    CHECK(error == "an element that is not looping has spawnLooping");
}

TEST_CASE("FxRecordIW5Xenon: Rejects values that do not fit their fields", "[iw5xenon][fx]")
{
    FxElemDefRecord record{};
    std::string error;

    auto elem = GivenElem();
    elem.sortOrder = 256u;
    CHECK_FALSE(fx_record::WriteElem(elem, false, record, error));
    CHECK(error == "value 256 does not fit in a byte");

    elem = GivenElem();
    elem.atlas.entryCount = 40000;
    CHECK_FALSE(fx_record::WriteElem(elem, false, record, error));
    CHECK(error == "value 40000 does not fit in 16 bits");

    elem = GivenElem();
    elem.type = "beam";
    CHECK_FALSE(fx_record::WriteElem(elem, false, record, error));
    CHECK(error == "unknown element type \"beam\"");
}

TEST_CASE("FxRecordIW5Xenon: Writes samples, trails and extended definitions at their offsets", "[iw5xenon][fx]")
{
    JsonFxVelStateSample vel;
    vel.world.totalDelta.amplitude[2] = 2.0f;
    FxVelStateSampleRecord velRecord{};
    fx_record::WriteVelSample(vel, velRecord);
    CHECK(fx_record::GetU32(StoredBytes(velRecord), 0x5Cu) == 0x40000000u);

    JsonFxVisStateSample vis;
    vis.amplitude.color = {1u, 2u, 3u, 4u};
    vis.base.scale = 1.0f;
    FxVisStateSampleRecord visRecord{};
    std::string error;
    REQUIRE(fx_record::WriteVisSample(vis, visRecord, error));
    CHECK(fx_record::GetU32(StoredBytes(visRecord), 0x14u) == 0x3F800000u);
    CHECK(fx_record::GetU32(StoredBytes(visRecord), 0x18u) == 0x01020304u);

    JsonFxTrail trail;
    trail.repeatDist = 12;
    trail.invSplitTime = 0.5f;
    FxTrailDefRecord trailRecord{};
    fx_record::WriteTrail(trail, trailRecord);
    CHECK(fx_record::GetU32(StoredBytes(trailRecord), 0x04u) == 12u);
    CHECK(fx_record::GetU32(StoredBytes(trailRecord), 0x10u) == 0x3F000000u);

    JsonFxSparkFountain fountain;
    fountain.sparkCount = 9;
    fountain.boostFactor = 1.0f;
    FxSparkFountainRecord fountainRecord{};
    fx_record::WriteSparkFountain(fountain, fountainRecord);
    CHECK(fx_record::GetU32(StoredBytes(fountainRecord), 0x14u) == 9u);
    CHECK(fx_record::GetU32(StoredBytes(fountainRecord), 0x30u) == 0x3F800000u);

    JsonFxSpotLight spotLight;
    spotLight.exponent = 3;
    FxSpotLightRecord spotLightRecord{};
    fx_record::WriteSpotLight(spotLight, spotLightRecord);
    CHECK(fx_record::GetU32(StoredBytes(spotLightRecord), 0x14u) == 3u);
}

TEST_CASE("FxRecordIW5Xenon: Names effect files so that every asset name keeps its own file", "[iw5xenon][fx]")
{
    CHECK(GetFxJsonFileName("props/books/nol_postcard") == "fx/props/books/nol_postcard.json");
    CHECK(GetFxJsonFileName("/props/books/nol_postcard") == "fx/%2Fprops/books/nol_postcard.json");
    CHECK(GetFxJsonFileName("misc//odd%name") == "fx/misc/%2Fodd%25name.json");
}
