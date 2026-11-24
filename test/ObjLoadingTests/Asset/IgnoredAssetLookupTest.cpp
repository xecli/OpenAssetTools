#include "Asset/AssetCreationContext.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <catch2/catch_test_macros.hpp>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IgnoredAssetLookup: Ignores an asset whatever the case of its name", "[assets]")
    {
        AssetList assetList;
        assetList.m_entries.emplace_back(ASSET_TYPE_XANIMPARTS, "viewmodel_fnfiveseven_ads_up", false);
        const IgnoredAssetLookup lookup(assetList);

        // Stock weapons name some of their animations in another case than the animation is listed in.
        CHECK(lookup.IsAssetIgnored(ASSET_TYPE_XANIMPARTS, "viewmodel_fnfiveseven_ADS_up"));
        CHECK(lookup.IsAssetIgnored(ASSET_TYPE_XANIMPARTS, "viewmodel_fnfiveseven_ads_up"));
        CHECK_FALSE(lookup.IsAssetIgnored(ASSET_TYPE_SOUND, "viewmodel_fnfiveseven_ads_up"));
        CHECK_FALSE(lookup.IsAssetIgnored(ASSET_TYPE_XANIMPARTS, "viewmodel_fnfiveseven_ads_down"));
    }

    TEST_CASE("IgnoredAssetLookup: Ignores an asset added by name whatever the case of its name", "[assets]")
    {
        IgnoredAssetLookup lookup;
        lookup.Ignore<AssetSound>("Weap_Pickup");

        CHECK(lookup.IsAssetIgnored(ASSET_TYPE_SOUND, "weap_pickup"));
        CHECK(lookup.IsAssetIgnored(ASSET_TYPE_SOUND, "WEAP_PICKUP"));
    }
} // namespace
