#include "Game/IW5Xenon/IW5Xenon.h"
#include "MapModesIW5.h"
#include "MapPackager.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace IW5Xenon;

namespace
{
    std::string Modes(const std::string& entities)
    {
        std::string text;
        for (const auto& mode : map_packager::SupportedModesIW5(entities))
            text += (text.empty() ? "" : " ") + mode;
        return text;
    }

    // Entities as the stock Xbox 360 maps store them (classname 708, targetname 713) or with key names.
    std::string Entity(const char* classname, const char* targetname = nullptr, const bool numericKeys = true)
    {
        std::string text = "{\n";
        text += std::string(numericKeys ? "708" : "\"classname\"") + " \"" + classname + "\"\n";
        if (targetname)
            text += std::string(numericKeys ? "713" : "\"targetname\"") + " \"" + targetname + "\"\n";
        return text + "}\n";
    }

    const std::string TDM_SPAWNS = Entity("mp_tdm_spawn") + Entity("mp_tdm_spawn_allies_start") + Entity("mp_tdm_spawn_axis_start");

    TEST_CASE("MapPackager: game modes follow the spawn classnames of the mode scripts", "[iw5][xbox][system][mappackager]")
    {
        CHECK(Modes(Entity("mp_dm_spawn")) == "dm gun oic");
        CHECK(Modes(Entity("mp_tdm_spawn")) == "infect jugg");
        CHECK(Modes(TDM_SPAWNS) == "war conf tdef infect jugg tjugg");
        // Key names and script string numbers are the same keys.
        CHECK(Modes(Entity("mp_dm_spawn", nullptr, false)) == "dm gun oic");
        // A spawn name under any other key is not a spawn point.
        CHECK(Modes("{\n10656 \"mp_dm_spawn\"\n708 \"script_origin\"\n}\n").empty());
    }

    TEST_CASE("MapPackager: objective modes need the entities their scripts look up by targetname", "[iw5][xbox][system][mappackager]")
    {
        const auto sdSpawns = Entity("mp_sd_spawn_attacker") + Entity("mp_sd_spawn_defender");
        CHECK(Modes(sdSpawns).empty());
        CHECK(Modes(sdSpawns + Entity("trigger_use_touch", "bombzone") + Entity("trigger_multiple", "sd_bomb_pickup_trig")) == "sd");
        // The bomb zone named under script_gameobjectname only is not looked up by sd.gsc.
        CHECK(Modes(sdSpawns + "{\n10656 \"bombzone\"\n708 \"trigger_use_touch\"\n}\n" + Entity("trigger_multiple", "sd_bomb_pickup_trig")).empty());

        const auto domSpawns = Entity("mp_dom_spawn") + Entity("mp_dom_spawn_allies_start") + Entity("mp_dom_spawn_axis_start");
        CHECK(Modes(domSpawns + Entity("trigger_radius", "flag_primary")).empty());
        CHECK(Modes(domSpawns + Entity("trigger_radius", "flag_primary") + Entity("trigger_radius", "flag_secondary")) == "dom");

        const auto koth = Entity("mp_tdm_spawn") + Entity("trigger_radius", "radiotrigger") + Entity("script_model", "hq_hardpoint");
        CHECK(Modes(koth) == "infect jugg");
        CHECK(Modes(koth + Entity("script_model", "hq_hardpoint")) == "koth infect jugg");

        const auto grnd = TDM_SPAWNS + Entity("mp_sab_spawn_allies_start") + Entity("mp_sab_spawn_axis_start") + Entity("script_origin", "sab_bomb");
        CHECK(Modes(grnd) == "war conf tdef infect jugg tjugg");
        CHECK(Modes(grnd + Entity("script_origin", "grnd_dropZone")) == "war conf grnd tdef infect jugg tjugg");
    }

    TEST_CASE("MapPackager: the known modes are the TU24 mode scripts", "[iw5][xbox][system][mappackager]")
    {
        const std::vector<std::string> expected{
            "dm", "war", "sd", "dom", "koth", "sab", "ctf", "dd", "conf", "grnd", "tdef", "infect", "gun", "oic", "jugg", "tjugg"};
        CHECK(map_packager::KnownModesIW5() == expected);
    }

    constexpr std::uint8_t LOADSCREEN_PNG[]{
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x08,
        0x06, 0x00, 0x00, 0x00, 0xa9, 0xf1, 0x9e, 0x7e, 0x00, 0x00, 0x00, 0x12, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0x38, 0xa1, 0xa1, 0xf1, 0x1f, 0x19,
        0x33, 0x90, 0x2e, 0x00, 0x00, 0x6c, 0x38, 0x21, 0x71, 0xb1, 0x2c, 0x05, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
    };

    void WriteFile(const fs::path& path, const void* data, const size_t size)
    {
        fs::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        file.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        REQUIRE(file.good());
    }

    std::string ReadFile(const fs::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    // A map folder: a map zone whose clipmap carries the given entities, a loading screen and map.json.
    fs::path MakeMapFolder(const std::string& testName, const std::string& zoneName, const std::string& entities, const std::string& mapJson)
    {
        const auto folder = oat::paths::GetTempDirectory(testName) / zoneName;
        fs::remove_all(folder);
        fs::create_directories(folder);
        {
            Zone zone(zoneName, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            const auto bspName = "maps/mp/" + zoneName + ".d3dbsp";
            auto* mapEnts = zone.Memory().Alloc<IW5::MapEnts>();
            mapEnts->name = zone.Memory().Dup(bspName.c_str());
            mapEnts->numEntityChars = static_cast<int>(entities.size() + 1u);
            mapEnts->entityString = zone.Memory().Dup(entities.c_str());
            zone.m_pools.AddAsset<AssetMapEnts>(std::make_unique<XAssetInfo<IW5::MapEnts>>(ASSET_TYPE_MAP_ENTS, mapEnts->name, mapEnts));
            auto* clipMap = zone.Memory().Alloc<ClipMap>();
            clipMap->name = mapEnts->name;
            clipMap->mapEnts = mapEnts;
            zone.m_pools.AddAsset<AssetClipMap>(std::make_unique<XAssetInfo<ClipMap>>(ASSET_TYPE_CLIPMAP, clipMap->name, clipMap));
            std::ofstream stream(folder / (zoneName + ".ff"), std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }
        WriteFile(folder / "loadscreen.png", LOADSCREEN_PNG, sizeof(LOADSCREEN_PNG));
        WriteFile(folder / "map.json", mapJson.data(), mapJson.size());
        return folder;
    }

    bool Run(const std::vector<std::string>& arguments)
    {
        std::vector<const char*> argv{"MapPackager"};
        for (const auto& argument : arguments)
            argv.emplace_back(argument.c_str());
        return RunMapPackager(static_cast<int>(argv.size()), argv.data());
    }

    TEST_CASE("MapPackager: packages a map folder", "[iw5][xbox][system][mappackager]")
    {
        const auto folder = MakeMapFolder("MapPackagerPackage",
                                          "mp_pkgtest",
                                          Entity("mp_dm_spawn") + TDM_SPAWNS,
                                          R"({"name": "Package Test", "description": "A test map", "modes": "war sd dm"})");
        REQUIRE(Run({folder.string()}));

        const auto package = folder / "package";
        for (const auto* file : {"mp_pkgtest.ff", "mp_pkgtest_load.ff", "mp_pkgtest_preview.ff"})
            CHECK(fs::is_regular_file(package / file));
        // sd is requested but the entities have no sd spawns: it is left out.
        CHECK(ReadFile(package / "map.arena")
              == "{\n\tmap\t\t\"mp_pkgtest\"\n\tlongname\t\"MPUI_PKGTEST\"\n\tdescription\t\"MPUI_DESC_MAP_PKGTEST\"\n\tgametype\t\"war "
                 "dm\"\n\tmapimage\t\"preview_mp_pkgtest\"\n}\n");
        CHECK(ReadFile(package / "mp_pkgtest.modes") == "war dm\n");

        const auto load = ZoneLoading::LoadZone((package / "mp_pkgtest_load.ff").string(), std::nullopt);
        REQUIRE(load);
        const auto* name = (*load)->m_pools.GetAsset<AssetLocalize>("MPUI_PKGTEST");
        REQUIRE(name);
        CHECK(std::string(name->Asset()->value) == "Package Test");
        const auto* material = (*load)->m_pools.GetAsset<AssetMaterial>("$levelbriefing");
        CHECK(material);

        // The map list of CoD Xe translates the keys of map.arena from the zones loaded at the menu: of this package
        // that is the preview zone only, so it carries the name and the description as well.
        const auto preview = ZoneLoading::LoadZone((package / "mp_pkgtest_preview.ff").string(), std::nullopt);
        REQUIRE(preview);
        for (const auto* zone : {load->get(), preview->get()})
        {
            const auto* longname = zone->m_pools.GetAsset<AssetLocalize>("MPUI_PKGTEST");
            REQUIRE(longname);
            CHECK(std::string(longname->Asset()->value) == "Package Test");
            const auto* description = zone->m_pools.GetAsset<AssetLocalize>("MPUI_DESC_MAP_PKGTEST");
            REQUIRE(description);
            CHECK(std::string(description->Asset()->value) == "A test map");
        }
        CHECK((*preview)->m_pools.GetAsset<AssetMaterial>("preview_mp_pkgtest"));

        // An existing output folder is not overwritten.
        CHECK_FALSE(Run({folder.string()}));
    }

    TEST_CASE("MapPackager: without requested modes map.arena lists the supported modes that fit CoD Xe's field", "[iw5][xbox][system][mappackager]")
    {
        const auto folder = MakeMapFolder("MapPackagerAllModes", "mp_pkgall", Entity("mp_dm_spawn") + TDM_SPAWNS, R"({"name": "All"})");
        REQUIRE(Run({folder.string()}));
        // dm war conf tdef infect gun oic jugg tjugg: 41 characters, all fit.
        CHECK(ReadFile(folder / "package" / "mp_pkgall.modes") == "dm war conf tdef infect gun oic jugg tjugg\n");
    }

    TEST_CASE("MapPackager: refuses names CoD Xe cannot list", "[iw5][xbox][system][mappackager]")
    {
        const auto entities = Entity("mp_dm_spawn");
        const auto json = R"({"name": "Bad"})";
        // Not mp_<name>.
        CHECK_FALSE(Run({MakeMapFolder("MapPackagerNames", "dm_pkgname", entities, json).string()}));
        // Upper case.
        CHECK_FALSE(Run({MakeMapFolder("MapPackagerNames", "mp_PkgName", entities, json).string()}));
        // 32 characters.
        CHECK_FALSE(Run({MakeMapFolder("MapPackagerNames", "mp_abcdefghijklmnopqrstuvwxyz012", entities, json).string()}));
        // 31 characters are accepted.
        CHECK(Run({MakeMapFolder("MapPackagerNames", "mp_abcdefghijklmnopqrstuvwxyz01", entities, json).string()}));
    }

    TEST_CASE("MapPackager: refuses per-map options with several folders and quotes in the name", "[iw5][xbox][system][mappackager]")
    {
        const auto entities = Entity("mp_dm_spawn");
        const auto first = MakeMapFolder("MapPackagerOptions", "mp_pkgone", entities, R"({"name": "One"})");
        const auto second = MakeMapFolder("MapPackagerOptions", "mp_pkgtwo", entities, R"({"name": "Two"})");
        CHECK_FALSE(Run({"--output", (first.parent_path() / "out").string(), first.string(), second.string()}));
        CHECK_FALSE(Run({"--name", "Same", first.string(), second.string()}));
        CHECK_FALSE(fs::exists(first / "package"));
        CHECK_FALSE(Run({"--name", "Say \"hi\"", first.string()}));
        CHECK_FALSE(Run({"--modes", "dm hc", first.string()}));
    }
} // namespace
