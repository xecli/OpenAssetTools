/*
This makes sure that a glass world keeps an array that is present without elements, as retail glass worlds have.

- The glass world `maps/mp/glass_empty.d3dbsp` has two pieces and a names array with no names
- After the zone is loaded again, the names array is still present and the pieces are kept
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon keeps a glass array without elements", "[iw5][xbox][system]")
    {
        const std::string name = "GlassEmptyArraysIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* glass = zone.Memory().Alloc<GlassWorld>();
            glass->name = "maps/mp/glass_empty.d3dbsp";
            glass->g_glassData = zone.Memory().Alloc<GlassData>();
            glass->g_glassData->pieceCount = 2u;
            StoredBytes(glass->g_glassData->source)[7] = 2u;
            glass->g_glassData->glassPieces = zone.Memory().Alloc<GlassPiece>(2u);
            StoredBytes(glass->g_glassData->glassPieces[1].source)[0] = 0x5Au;
            glass->g_glassData->glassNameCount = 0u;
            glass->g_glassData->glassNames = zone.Memory().Alloc<GlassName>(1u);
            zone.m_pools.AddAsset<AssetGlassWorld>(std::make_unique<XAssetInfo<GlassWorld>>(ASSET_TYPE_GLASSWORLD, glass->name, glass));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetGlassWorld>("maps/mp/glass_empty.d3dbsp");
        REQUIRE(info);
        const auto* data = info->Asset()->g_glassData;
        REQUIRE(data);
        CHECK(data->pieceCount == 2u);
        CHECK(StoredBytes(data->glassPieces[1].source)[0] == 0x5Au);
        CHECK(data->glassNameCount == 0u);
        CHECK(data->glassNames != nullptr);
    }
} // namespace
