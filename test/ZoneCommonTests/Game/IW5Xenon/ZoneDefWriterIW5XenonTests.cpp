#include "Game/IW5Xenon/IW5Xenon.h"
#include "Zone/Definition/ZoneDefWriter.h"

#include <catch2/catch_test_macros.hpp>
#include <sstream>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    template<AssetDefinition Asset_t> void GivenAsset(Zone& zone, const std::string& name, std::vector<IndirectAssetReference> indirectAssetReferences = {})
    {
        auto* asset = zone.Memory().Alloc<typename Asset_t::Type>();
        zone.m_pools.AddAsset(std::make_unique<XAssetInfo<typename Asset_t::Type>>(
            Asset_t::EnumEntry, name, asset, std::vector<XAssetInfoGeneric*>(), std::vector<scr_string_t>(), std::move(indirectAssetReferences)));
    }

    std::string WriteZoneDefinition(const Zone& zone)
    {
        std::ostringstream stream;
        IZoneDefWriter::GetZoneDefWriterForGame(GameId::IW5XENON)->WriteZoneDef(stream, zone, false, false);
        return stream.str();
    }
} // namespace

TEST_CASE("ZoneDefWriterIW5Xenon: Writes the assets a zone without a map world loads from files as entries", "[iw5xenon][zonedefinition]")
{
    Zone zone("files_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetPixelShader>(zone, "simple.hlsl");
    GivenAsset<AssetTechniqueSet>(zone, "simple");
    GivenAsset<AssetScript>(zone, "maps/mp/gametypes/dm");
    GivenAsset<AssetWeapon>(zone, "iw5_m4_mp");
    GivenAsset<AssetLightDef>(zone, "light_point_linear");

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\npixelshader,simple.hlsl\n") != std::string::npos);
    CHECK(definition.find("\ntechniqueset,simple\n") != std::string::npos);
    CHECK(definition.find("\nscriptfile,maps/mp/gametypes/dm\n") != std::string::npos);
    CHECK(definition.find("\nweapon,iw5_m4_mp\n") != std::string::npos);
    CHECK(definition.find("\nlightdef,light_point_linear\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Ignores the assets of other zones that assets of the zone name", "[iw5xenon][zonedefinition]")
{
    Zone zone("weapons_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetSound>(zone, "weap_held_sound");
    GivenAsset<AssetWeapon>(zone,
                            "iw5_m4_mp",
                            {
                                IndirectAssetReference(ASSET_TYPE_SOUND, "weap_held_sound"),
                                IndirectAssetReference(ASSET_TYPE_SOUND, "weap_pickup"),
                                IndirectAssetReference(ASSET_TYPE_XANIMPARTS, "viewmodel_m4_idle"),
                            });
    GivenAsset<AssetWeapon>(zone, "iw5_m4_mp_alt", {IndirectAssetReference(ASSET_TYPE_SOUND, "weap_pickup")});

    const auto* writer = IZoneDefWriter::GetZoneDefWriterForGame(GameId::IW5XENON);
    const auto externalAssets = writer->GetExternalAssets(zone);

    REQUIRE(externalAssets.m_entries.size() == 2u);
    CHECK(externalAssets.m_entries[0].m_type == ASSET_TYPE_SOUND);
    CHECK(externalAssets.m_entries[0].m_name == "weap_pickup");
    CHECK(externalAssets.m_entries[1].m_type == ASSET_TYPE_XANIMPARTS);
    CHECK(externalAssets.m_entries[1].m_name == "viewmodel_m4_idle");

    CHECK(IZoneDefWriter::GetExternalAssetListName(zone.m_name) == "weapons_zone_external");
    CHECK(WriteZoneDefinition(zone).find("\nignore,weapons_zone_external\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes no ignore entry when the zone holds every asset its assets name", "[iw5xenon][zonedefinition]")
{
    Zone zone("complete_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetSound>(zone, "weap_held_sound");
    GivenAsset<AssetWeapon>(zone, "iw5_m4_mp", {IndirectAssetReference(ASSET_TYPE_SOUND, "weap_held_sound")});

    CHECK(IZoneDefWriter::GetZoneDefWriterForGame(GameId::IW5XENON)->GetExternalAssets(zone).m_entries.empty());
    CHECK(WriteZoneDefinition(zone).find("ignore,") == std::string::npos);
}

namespace
{
    template<AssetDefinition Asset_t> XAssetInfoGeneric* GivenListedAsset(Zone& zone, const std::string& name, const bool listed)
    {
        auto* asset = zone.Memory().Alloc<typename Asset_t::Type>();
        auto* info = zone.m_pools.AddAsset(std::make_unique<XAssetInfo<typename Asset_t::Type>>(Asset_t::EnumEntry, name, asset));
        if (listed)
            zone.m_listed_assets.emplace_back(info);
        return info;
    }
} // namespace

TEST_CASE("ZoneDefWriterIW5Xenon: Writes only the listed assets of a map zone, in list order", "[iw5xenon][zonedefinition]")
{
    Zone zone("map_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenListedAsset<AssetImage>(zone, "wall_col", false);
    GivenListedAsset<AssetImage>(zone, ",shared_spec", false);
    auto* material = GivenListedAsset<AssetMaterial>(zone, "wall", false);
    GivenListedAsset<AssetClipMap>(zone, "maps/mp/map_zone.d3dbsp", true);
    zone.m_listed_assets.emplace_back(material);

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nclipmap,maps/mp/map_zone.d3dbsp\nmaterial,wall\n") != std::string::npos);
    CHECK(definition.find("wall_col") == std::string::npos);
    CHECK(definition.find("shared_spec") == std::string::npos);

    // The unlisted reference is written within the material: it is linked as a reference again.
    const auto externalAssets = IZoneDefWriter::GetZoneDefWriterForGame(GameId::IW5XENON)->GetExternalAssets(zone);
    REQUIRE(externalAssets.m_entries.size() == 1u);
    CHECK(externalAssets.m_entries[0].m_type == ASSET_TYPE_IMAGE);
    CHECK(externalAssets.m_entries[0].m_name == "shared_spec");
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes only the listed assets of a zone whose other assets load from files", "[iw5xenon][zonedefinition]")
{
    Zone zone("files_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenListedAsset<AssetPixelShader>(zone, "simple.hlsl", false);
    GivenListedAsset<AssetTechniqueSet>(zone, "simple", true);

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\ntechniqueset,simple\n") != std::string::npos);
    CHECK(definition.find("simple.hlsl") == std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes only the listed assets of a zone whose unlisted streamed image loads from its stream file",
          "[iw5xenon][zonedefinition]")
{
    Zone zone("load_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* imageInfo = GivenListedAsset<AssetImage>(zone, "loadscreen", false);
    // A streamed image keeps its pixels in a pak; the dump writes its stream file.
    std::uint8_t streamRecords[48]{};
    static_cast<Image*>(imageInfo->m_ptr)->streamFileNames = streamRecords;
    GivenListedAsset<AssetMaterial>(zone, "$levelbriefing", true);

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nmaterial,$levelbriefing\n") != std::string::npos);
    CHECK(definition.find("loadscreen") == std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes every asset of a zone linked from files when an unlisted asset has no file", "[iw5xenon][zonedefinition]")
{
    Zone zone("weapons_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenListedAsset<AssetMapEnts>(zone, "maps/test.d3dbsp", false);
    GivenListedAsset<AssetWeapon>(zone, "iw5_m4_mp", true);

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nmapents,,maps/test.d3dbsp\nweapon,iw5_m4_mp\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Names each localized string where the zone lists it", "[iw5xenon][zonedefinition]")
{
    Zone zone("localized_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenListedAsset<AssetLocalize>(zone, "MP_FIRST", true);
    GivenListedAsset<AssetStringTable>(zone, "mp/table.csv", true);
    GivenListedAsset<AssetLocalize>(zone, "MP_SECOND", true);

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nlocalize,MP_FIRST\nstringtable,mp/table.csv\nlocalize,MP_SECOND\n") != std::string::npos);
    CHECK(definition.find("localize,localized_zone") == std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes animations, models, their surfaces and collision maps as entries", "[iw5xenon][zonedefinition]")
{
    Zone zone("models_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetXAnim>(zone, "pb_stand_alert");
    GivenAsset<AssetXModelSurfs>(zone, "viewmodel_m4_lod010");
    GivenAsset<AssetXModel>(zone, "viewmodel_m4");
    GivenAsset<AssetPhysCollMap>(zone, "crate_collmap");

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nxanim,pb_stand_alert\n") != std::string::npos);
    CHECK(definition.find("\nxmodelsurfs,viewmodel_m4_lod010\n") != std::string::npos);
    CHECK(definition.find("\nxmodel,viewmodel_m4\n") != std::string::npos);
    // Collision maps load from their files (physcollmap/<name>.json).
    CHECK(definition.find("\nphyscollmap,crate_collmap\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes a water image neither as an entry nor as a reference", "[iw5xenon][zonedefinition]")
{
    Zone zone("water_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* imageInfo = GivenListedAsset<AssetImage>(zone, "water_setup", false);
    imageInfo->m_zone = &zone;
    auto* image = static_cast<Image*>(imageInfo->m_ptr);
    image->selectorBytePlus39 = 11u; // pixels filled at run time
    auto* materialInfo = GivenListedAsset<AssetMaterial>(zone, "water", true);
    auto* material = static_cast<Material*>(materialInfo->m_ptr);
    auto* water = zone.Memory().Alloc<Water>();
    water->image = image;
    material->textureCount = 1u;
    material->textures = zone.Memory().Alloc<MaterialTextureDef>(1u);
    material->textures[0].semantic = 11u; // water
    material->textures[0].u.water = water;

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nmaterial,water\n") != std::string::npos);
    CHECK(definition.find("water_setup") == std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes the build time of the zone as an optional property", "[iw5xenon][zonedefinition]")
{
    Zone zone("timed_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK(WriteZoneDefinition(zone).find(">build_time,") == std::string::npos);

    zone.m_build_time = 0x01C0FFEE12345678ull;
    CHECK(WriteZoneDefinition(zone).find("\n>build_time,01C0FFEE12345678\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes effects as entries", "[iw5xenon][zonedefinition]")
{
    Zone zone("fx_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetFx>(zone, "impacts/small_concrete");

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nfx,impacts/small_concrete\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes impact tables as entries", "[iw5xenon][zonedefinition]")
{
    Zone zone("impactfx_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetImpactFx>(zone, "default");

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\nimpactfx,default\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes addon map entities as entries with and without brush collision", "[iw5xenon][zonedefinition]")
{
    Zone zone("so_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetAddonMapEnts>(zone, "maps/so_plain.mapents");
    auto* plain = static_cast<AddonMapEnts*>(zone.m_pools.GetAsset(ASSET_TYPE_ADDON_MAP_ENTS, "maps/so_plain.mapents")->m_ptr);
    plain->info = zone.Memory().Alloc<ClipInfo>();
    plain->info->leafbrushNodesCount = 1u;
    plain->info->leafbrushNodes = zone.Memory().Alloc<ClipMapLeafBrushNode>();

    GivenAsset<AssetAddonMapEnts>(zone, "maps/so_brushes.mapents");
    auto* brushes = static_cast<AddonMapEnts*>(zone.m_pools.GetAsset(ASSET_TYPE_ADDON_MAP_ENTS, "maps/so_brushes.mapents")->m_ptr);
    brushes->info = zone.Memory().Alloc<ClipInfo>();
    brushes->info->leafbrushNodesCount = 1u;
    brushes->info->leafbrushNodes = zone.Memory().Alloc<ClipMapLeafBrushNode>();
    brushes->info->numBrushes = 1u;

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\naddonmapents,maps/so_plain.mapents\n") != std::string::npos);
    CHECK(definition.find("\naddonmapents,maps/so_brushes.mapents\n") != std::string::npos);
}

TEST_CASE("ZoneDefWriterIW5Xenon: Writes the world assets of a zone as entries", "[iw5xenon][zonedefinition]")
{
    Zone zone("world_zone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenAsset<AssetComWorld>(zone, "maps/mp/world.d3dbsp");
    GivenAsset<AssetFxWorld>(zone, "maps/mp/world.d3dbsp");
    GivenAsset<AssetGfxWorld>(zone, "maps/mp/world.d3dbsp");
    GivenAsset<AssetGlassWorld>(zone, "maps/mp/world.d3dbsp");
    GivenAsset<AssetClipMap>(zone, "maps/mp/world.d3dbsp");

    const auto definition = WriteZoneDefinition(zone);

    CHECK(definition.find("\ncomworld,maps/mp/world.d3dbsp\n") != std::string::npos);
    CHECK(definition.find("\nfxworld,maps/mp/world.d3dbsp\n") != std::string::npos);
    CHECK(definition.find("\ngfxworld,maps/mp/world.d3dbsp\n") != std::string::npos);
    CHECK(definition.find("\nglassworld,maps/mp/world.d3dbsp\n") != std::string::npos);
    CHECK(definition.find("\nclipmap,maps/mp/world.d3dbsp\n") != std::string::npos);
}
