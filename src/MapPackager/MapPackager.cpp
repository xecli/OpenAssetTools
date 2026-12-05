#include "MapPackager.h"

#include "Game/IW5/CommonIW5.h"
#include "Game/IW5/IW5_Assets.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "GitVersion.h"
#include "Image/BlockCompressor.h"
#include "Image/DdsWriter.h"
#include "Linker.h"
#include "MapModesIW5.h"
#include "Utils/Arguments/ArgumentParser.h"
#include "Utils/Arguments/UsageInformation.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"
#include "ZoneLoading.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <stb_image.h>
#include <string>
#include <type_traits>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    // An IW5 Xbox 360 map package for the usermaps folder of CoD Xe:
    //   <zone>.ff          the map zone, copied unchanged;
    //   <zone>_load.ff     the loading screen: localized name and description, loadscreen_<zone> and the materials
    //                      $levelbriefing and preview_<zone> that show it;
    //   <zone>_preview.ff  preview_<zone> (map list and game setup), preview_<zone>_lobby (lobby background: the stock
    //                      lobby menus draw <map image>_lobby) and preview_<zone>_vote (map vote), each with its own image,
    //                      and the localized name and description once more: CoD Xe loads this zone at the menu, where
    //                      the map list translates the keys of map.arena, and the loading screen zone only with the map;
    //   map.arena          map, longname, description, gametype (the requested modes the entities support), mapimage;
    //   <zone>.modes       every mode the map's entities support.
    // The zones reference the 2d technique set every install has instead of shipping one and contain no arena file.
    // Their sources are written to sources/ next to them and linked with the Linker: once from the files, and once
    // more from that zone, which stores each image inside the material that uses it, as stock zones do.

    // The usermaps contract of CoD Xe: a map folder and its zone are named mp_<name> with at most 31 characters from
    // [a-z0-9_] (longer names are not listed); the map.arena values and the <zone>.modes line are read into 48-byte
    // fields, so each holds at most 47 characters. The Xbox 360 FATX file system allows 42 characters per file name.
    constexpr size_t MAX_ZONE_NAME = 31u;
    constexpr size_t MAX_FIELD = 47u;
    constexpr size_t MAX_FATX_NAME = 42u;

    bool CheckZoneName(const fs::path& folder, const std::string& zone)
    {
        const auto shaped = zone.size() > 3u && zone.starts_with("mp_")
                            && std::ranges::all_of(zone,
                                                   [](const char c)
                                                   {
                                                       return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
                                                   });
        if (!shaped || zone.size() > MAX_ZONE_NAME)
        {
            con::error("{}: the map zone \"{}\" must be named mp_<name> with at most {} characters from a-z, 0-9 and _ (CoD Xe lists no other name)",
                       folder.string(),
                       zone,
                       MAX_ZONE_NAME);
            return false;
        }
        for (const auto& file : {zone + "_preview.ff", zone + "_load.ff", zone + ".modes", zone + ".ff"})
        {
            if (file.size() > MAX_FATX_NAME)
            {
                con::error("{}: the file name {} is longer than the {} characters the Xbox 360 file system allows", folder.string(), file, MAX_FATX_NAME);
                return false;
            }
        }
        return true;
    }

    bool CheckField(const char* field, const std::string& value)
    {
        if (value.size() <= MAX_FIELD)
            return true;
        con::error("{} \"{}\" has {} characters; CoD Xe reads at most {}", field, value, value.size(), MAX_FIELD);
        return false;
    }

    struct Inputs
    {
        std::string zone;
        fs::path mapZone;
        fs::path loadscreen;
        fs::path preview;
        fs::path vote;
        fs::path lobby;
        std::string name;
        std::string description;
        std::vector<std::string> modes;
    };

    std::string Upper(std::string text)
    {
        utils::MakeStringUpperCase(text);
        return text;
    }

    std::string LocalizeStem(const std::string& zone)
    {
        return Upper(zone.starts_with("mp_") ? zone.substr(3u) : zone);
    }

    std::optional<fs::path> FindImage(const fs::path& folder, const std::vector<std::string>& stems)
    {
        for (const auto& stem : stems)
            for (const auto* extension : {".dds", ".png"})
                if (const auto path = folder / (stem + extension); fs::is_regular_file(path))
                    return path;
        return std::nullopt;
    }

    std::vector<std::string> SplitModes(const std::string& text)
    {
        std::vector<std::string> modes;
        std::istringstream stream(text);
        for (std::string mode; stream >> mode;)
            modes.emplace_back(mode);
        return modes;
    }

    // The map zone is the .ff named after the folder, or the only .ff that is not a _load or _preview zone.
    std::optional<fs::path> FindMapZone(const fs::path& folder)
    {
        if (const auto named = folder / (folder.filename().string() + ".ff"); fs::is_regular_file(named))
            return named;
        std::vector<fs::path> candidates;
        std::error_code ec;
        if (!fs::is_directory(folder, ec))
            return std::nullopt; // a missing folder is reported like a folder without a map zone
        for (const auto& entry : fs::directory_iterator(folder, ec))
        {
            const auto stem = entry.path().stem().string();
            if (entry.is_regular_file() && entry.path().extension() == ".ff" && !stem.ends_with("_load") && !stem.ends_with("_preview"))
                candidates.emplace_back(entry.path());
        }
        if (candidates.size() == 1u)
            return candidates[0];
        return std::nullopt;
    }

    bool ReadInputs(const fs::path& folder,
                    const std::optional<std::string>& name,
                    const std::optional<std::string>& description,
                    const std::optional<std::string>& modes,
                    Inputs& inputs)
    {
        const auto mapZone = FindMapZone(folder);
        if (!mapZone)
        {
            con::error("{}: no map zone (<folder name>.ff, or a single .ff that is not a _load or _preview zone)", folder.string());
            return false;
        }
        inputs.mapZone = *mapZone;
        inputs.zone = mapZone->stem().string();
        const auto& zone = inputs.zone;
        if (!CheckZoneName(folder, zone))
            return false;

        const auto loadscreen = FindImage(folder, {"loadscreen_" + zone, "loadscreen"});
        if (!loadscreen)
        {
            con::error("{}: no loading screen image (loadscreen_{}.dds/.png or loadscreen.dds/.png)", folder.string(), zone);
            return false;
        }
        inputs.loadscreen = *loadscreen;
        inputs.preview = FindImage(folder, {"preview_" + zone, "preview"}).value_or(inputs.loadscreen);
        inputs.vote = FindImage(folder, {"preview_" + zone + "_vote", "preview_vote"}).value_or(inputs.preview);
        inputs.lobby = FindImage(folder, {"preview_" + zone + "_lobby", "preview_lobby"}).value_or(inputs.preview);

        // map.json may give the name, the description and the modes; options override it.
        inputs.name = zone;
        if (const auto jsonPath = folder / "map.json"; fs::is_regular_file(jsonPath))
        {
            try
            {
                std::ifstream file(jsonPath);
                const auto json = nlohmann::json::parse(file);
                if (json.contains("name"))
                    inputs.name = json.at("name").get<std::string>();
                if (json.contains("description"))
                    inputs.description = json.at("description").get<std::string>();
                if (json.contains("modes"))
                {
                    const auto& jsonModes = json.at("modes");
                    if (jsonModes.is_array())
                        for (const auto& mode : jsonModes)
                            inputs.modes.emplace_back(mode.get<std::string>());
                    else
                        inputs.modes = SplitModes(jsonModes.get<std::string>());
                }
            }
            catch (const std::exception& e)
            {
                con::error("{}: {}", jsonPath.string(), e.what());
                return false;
            }
        }
        if (name)
            inputs.name = *name;
        if (description)
            inputs.description = *description;
        if (modes)
            inputs.modes = SplitModes(*modes);

        for (const auto& text : {inputs.name, inputs.description})
            if (text.find_first_of("\"\r\n") != std::string::npos)
            {
                con::error("The map name and description cannot contain quotes or line breaks");
                return false;
            }
        for (const auto& mode : inputs.modes)
            if (!std::ranges::contains(map_packager::KnownModesIW5(), mode))
            {
                con::error("Unknown game mode \"{}\"", mode);
                return false;
            }
        return true;
    }

    std::optional<std::string> ReadEntityText(const fs::path& mapZone)
    {
        auto zone = ZoneLoading::LoadZone(mapZone.string(), std::nullopt);
        if (!zone)
        {
            con::error("{}: {}", mapZone.string(), zone.error());
            return std::nullopt;
        }
        if ((*zone)->m_game_id != GameId::IW5XENON)
        {
            con::error("{}: not an IW5 Xbox 360 zone", mapZone.string());
            return std::nullopt;
        }
        for (const auto* info : (*zone)->m_pools.PoolAssets<IW5Xenon::AssetClipMap>())
        {
            const auto* mapEnts = info->Asset()->mapEnts;
            if (mapEnts && mapEnts->entityString && mapEnts->numEntityChars > 0)
                return std::string(mapEnts->entityString, strnlen(mapEnts->entityString, static_cast<size_t>(mapEnts->numEntityChars)));
        }
        con::error("{}: the zone has no map entities", mapZone.string());
        return std::nullopt;
    }

    bool WriteText(const fs::path& path, const std::string& text)
    {
        fs::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::out | std::ios::binary);
        if (!file.is_open())
        {
            con::error("Cannot write {}", path.string());
            return false;
        }
        file << text;
        file.close();
        if (!file)
            con::error("Cannot write {}", path.string());
        return static_cast<bool>(file);
    }

    // A DDS image is used as it is; a PNG becomes DXT1 (opaque) or DXT5 with one level, as stock interface images.
    bool WriteImageSource(const fs::path& source, const fs::path& destination)
    {
        fs::create_directories(destination.parent_path());
        auto extension = source.extension().string();
        utils::MakeStringLowerCase(extension);
        if (extension == ".dds")
        {
            std::error_code error;
            fs::copy_file(source, destination, error);
            if (error)
                con::error("Cannot copy {} to {}: {}", source.string(), destination.string(), error.message());
            return !error;
        }

        int width, height, channels;
        auto* pixels = stbi_load(source.string().c_str(), &width, &height, &channels, 4);
        if (!pixels)
        {
            con::error("{}: {}", source.string(), stbi_failure_reason());
            return false;
        }
        std::vector<std::uint8_t> rgba(pixels, pixels + static_cast<size_t>(width) * height * 4u);
        stbi_image_free(pixels);
        const auto texture = image::CompressRgbaToBlocks(std::move(rgba), static_cast<unsigned>(width), static_cast<unsigned>(height), false);
        std::ofstream file(destination, std::ios::out | std::ios::binary);
        if (!file.is_open())
        {
            con::error("Cannot write {}", destination.string());
            return false;
        }
        image::DdsWriter().DumpImage(file, texture.get());
        file.close();
        if (!file)
        {
            con::error("Cannot write {}", destination.string());
            return false;
        }
        return true;
    }

    // The material of an interface image: the 2d technique set drawing one colour map. The game derives none of these
    // values at load time; it reads them from the material. They follow the stock interface materials ($levelbriefing,
    // preview_<map>, loadscreen_<map>), which all carry the same values, because the 2d technique set is drawn with
    // them in the game's own menus:
    //  - stateBitsEntry: the 2d technique set has only the unlit technique (TECHNIQUE_UNLIT = 4 of the game's 37
    //    techniques); it uses state bits entry 0, and every other technique has none (-1);
    //  - stateBits: as read with the IW5 GfxStateBitsLoadBits layout, the first word 0x18128812 is blending off
    //    (source ONE, destination ZERO for colour and alpha), alpha test disabled, back faces culled, colour and alpha
    //    written; the second word 0xe00e0002 is depth test disabled, depth not written and stencil off (both sides keep
    //    "always" as their function);
    //  - stateFlags 1: the material summary of the back face culling in the state bits;
    //  - cameraRegion "none": a material outside the 3D camera passes;
    //  - sortKey 54: the sort position of the stock interface materials; nothing in the game computes it;
    //  - the sampler: the colorMap sampler (name hash R_HashString("colorMap"), first and last letter), linear
    //    filtering, no mip maps, coordinates clamped.
    std::string InterfaceMaterial(const std::string& imageName)
    {
        static constexpr auto SAMPLER_NAME = "colorMap";
        static constexpr auto TECHNIQUE_UNLIT = 4u;
        static constexpr auto TECHNIQUE_COUNT = 37u;
        nlohmann::json texture;
        texture["name"] = SAMPLER_NAME;
        texture["semantic"] = "2D";
        texture["samplerState"] = {
            {"filter", "linear"  },
            {"mipMap", "disabled"},
            {"clampU", true      },
            {"clampV", true      },
            {"clampW", true      },
        };
        texture["image"] = imageName;

        // 0x18128812 0xe00e0002 (see above).
        nlohmann::json stateBits = {
            {"srcBlendRgb",     "one"     },
            {"dstBlendRgb",     "zero"    },
            {"blendOpRgb",      "disabled"},
            {"alphaTest",       "disabled"},
            {"cullFace",        "back"    },
            {"srcBlendAlpha",   "one"     },
            {"dstBlendAlpha",   "zero"    },
            {"blendOpAlpha",    "disabled"},
            {"colorWriteRgb",   true      },
            {"colorWriteAlpha", true      },
            {"gammaWrite",      false     },
            {"polymodeLine",    false     },
            {"depthWrite",      false     },
            {"depthTest",       "disabled"},
            {"polygonOffset",   "offset0" },
        };
        // The second word keeps "always" as the function of both disabled stencil sides.
        stateBits["inactiveStencilFront"] = {
            {"pass",  "keep"  },
            {"fail",  "keep"  },
            {"zfail", "keep"  },
            {"func",  "always"}
        };
        stateBits["inactiveStencilBack"] = stateBits["inactiveStencilFront"];

        std::vector<int> stateBitsEntry(TECHNIQUE_COUNT, -1);
        stateBitsEntry[TECHNIQUE_UNLIT] = 0;

        nlohmann::json json;
        json["$schema"] = "http://openassettools.dev/schema/material.v1.json";
        json["_type"] = "material";
        json["_game"] = "iw5xenon";
        json["_version"] = 1;
        json["gameFlags"] = nlohmann::json::array();
        json["sortKey"] = 54;
        json["textureAtlas"] = {
            {"rows",    1},
            {"columns", 1}
        };
        json["surfaceTypeBits"] = 0;
        json["stateBitsEntry"] = stateBitsEntry;
        json["stateFlags"] = 1;
        json["cameraRegion"] = "none";
        json["materialType"] = 0;
        json["techniqueSet"] = "2d";
        json["textures"] = nlohmann::json::array({texture});
        json["constants"] = nlohmann::json::array();
        json["stateBits"] = nlohmann::json::array({stateBits});
        return json.dump(4);
    }

    struct ZoneSource
    {
        std::string name;
        std::vector<std::string> definition;   // assets as they are written in the zone definition
        std::vector<std::string> loadedAssets; // the same assets when the zone is linked from a loaded zone
    };

    std::string Definition(const std::vector<std::string>& assets)
    {
        std::string text = ">game,IW5Xenon\n>language,english\n";
        for (const auto& asset : assets)
            text += asset + "\n";
        return text;
    }

    bool RunLinker(const std::vector<std::string>& arguments)
    {
        std::vector<const char*> argv{"Linker"};
        for (const auto& argument : arguments)
            argv.emplace_back(argument.c_str());
        LinkerArgs args;
        auto shouldContinue = true;
        if (!args.ParseArgs(static_cast<int>(argv.size()), argv.data(), shouldContinue) || !shouldContinue)
            return false;
        return Linker::Create(std::move(args))->Start();
    }

    // Links a zone from its source folder, then once more from the result into the package folder.
    bool LinkZone(const fs::path& sources, const fs::path& output, const ZoneSource& zone)
    {
        const auto folder = sources / zone.name;
        if (!WriteText(folder / (zone.name + ".zone"), Definition(zone.definition)))
            return false;
        // The intermediate zone and its definition stay out of the source folder, which holds only the sources.
        const auto firstOutput = sources / (zone.name + ".linked");
        if (!RunLinker({"--source-search-path", folder.string(), "--asset-search-path", folder.string(), "--output-folder", firstOutput.string(), zone.name}))
            return false;

        const auto loadedFolder = sources / (zone.name + ".relink");
        if (!WriteText(loadedFolder / (zone.name + ".zone"), Definition(zone.loadedAssets)))
            return false;
        return RunLinker(
            {"--source-search-path", loadedFolder.string(), "-l", (firstOutput / (zone.name + ".ff")).string(), "--output-folder", output.string(), zone.name});
    }

    std::string Join(const std::vector<std::string>& values)
    {
        std::string text;
        for (const auto& value : values)
            text += (text.empty() ? "" : " ") + value;
        return text;
    }

    bool Package(const Inputs& inputs, const fs::path& output)
    {
        const auto& zone = inputs.zone;
        const auto entities = ReadEntityText(inputs.mapZone);
        if (!entities)
            return false;
        const auto supported = map_packager::SupportedModesIW5(*entities);

        // The requested modes the entities support, in the order requested. Without a request, the supported modes in
        // menu order, as many as fit in the 47 characters CoD Xe reads.
        std::vector<std::string> gametypes;
        for (const auto& mode : inputs.modes.empty() ? supported : inputs.modes)
        {
            if (!std::ranges::contains(supported, mode))
                con::warn("Mode \"{}\" is left out of map.arena: the map's entities do not provide it", mode);
            else if (inputs.modes.empty() && Join(gametypes).size() + (gametypes.empty() ? 0u : 1u) + mode.size() > MAX_FIELD)
                con::warn(
                    "Mode \"{}\" is left out of map.arena: the gametype list is limited to {} characters (choose the modes with --modes)", mode, MAX_FIELD);
            else
                gametypes.emplace_back(mode);
        }
        if (gametypes.empty())
        {
            con::error("The map's entities support none of the requested modes (they support: {})", supported.empty() ? "none" : Join(supported));
            return false;
        }

        const auto sources = output / "sources";
        const auto stem = LocalizeStem(zone);
        const auto nameKey = "MPUI_" + stem;
        const auto descriptionKey = "MPUI_DESC_MAP_" + stem;
        const auto loadZone = zone + "_load";
        const auto previewZone = zone + "_preview";
        const auto previewName = "preview_" + zone;
        const auto voteName = previewName + "_vote";
        const auto lobbyName = previewName + "_lobby";
        const auto loadscreenName = "loadscreen_" + zone;
        if (!CheckField("map.arena longname", nameKey) || !CheckField("map.arena description", descriptionKey) || !CheckField("map.arena mapimage", previewName)
            || !CheckField("map.arena gametype", Join(gametypes)))
            return false;

        // Loading screen zone.
        const auto loadFolder = sources / loadZone;
        std::string strings = "VERSION             \"1\"\nCONFIG              \"C:/trees/cod3/cod3/bin/StringEd.cfg\"\nFILENOTES           \"\"\n\n";
        std::vector<std::string> keys;
        if (!inputs.description.empty())
        {
            strings += std::format("REFERENCE           {}\nLANG_ENGLISH        \"{}\"\n\n", descriptionKey, inputs.description);
            keys.emplace_back(descriptionKey);
        }
        strings += std::format("REFERENCE           {}\nLANG_ENGLISH        \"{}\"\n\nENDMARKER\n", nameKey, inputs.name);
        keys.emplace_back(nameKey);
        if (!WriteText(loadFolder / "english" / "localizedstrings" / (loadZone + ".str"), strings)
            || !WriteImageSource(inputs.loadscreen, loadFolder / "images" / (loadscreenName + ".dds"))
            || !WriteText(loadFolder / "materials" / "$levelbriefing.json", InterfaceMaterial(loadscreenName))
            || !WriteText(loadFolder / "materials" / (previewName + ".json"), InterfaceMaterial(loadscreenName)))
            return false;
        ZoneSource load{
            loadZone, {"localize," + loadZone, "techniqueset,,2d", "image," + loadscreenName, "material,$levelbriefing", "material," + previewName},
             {}
        };
        for (const auto& key : keys)
            load.loadedAssets.emplace_back("localize," + key);
        load.loadedAssets.insert(load.loadedAssets.end(), load.definition.begin() + 1, load.definition.end());

        // Preview zone: each material has its own image. It carries the name and the description too, because it is
        // the only zone of the package that is loaded at the menu, where the map list shows them.
        const auto previewFolder = sources / previewZone;
        if (!WriteText(previewFolder / "english" / "localizedstrings" / (previewZone + ".str"), strings)
            || !WriteImageSource(inputs.preview, previewFolder / "images" / (previewName + ".dds"))
            || !WriteImageSource(inputs.vote, previewFolder / "images" / (voteName + ".dds"))
            || !WriteImageSource(inputs.lobby, previewFolder / "images" / (lobbyName + ".dds"))
            || !WriteText(previewFolder / "materials" / (lobbyName + ".json"), InterfaceMaterial(lobbyName))
            || !WriteText(previewFolder / "materials" / (previewName + ".json"), InterfaceMaterial(previewName))
            || !WriteText(previewFolder / "materials" / (voteName + ".json"), InterfaceMaterial(voteName)))
            return false;
        ZoneSource preview{
            previewZone, {"localize," + previewZone, "techniqueset,,2d", "material," + previewName, "material," + lobbyName, "material," + voteName},
             {}
        };
        for (const auto& key : keys)
            preview.loadedAssets.emplace_back("localize," + key);
        preview.loadedAssets.insert(preview.loadedAssets.end(), preview.definition.begin() + 1, preview.definition.end());

        if (!LinkZone(sources, output, load) || !LinkZone(sources, output, preview))
            return false;

        std::error_code error;
        fs::copy_file(inputs.mapZone, output / (zone + ".ff"), error);
        if (error)
        {
            con::error("Cannot copy {}: {}", inputs.mapZone.string(), error.message());
            return false;
        }

        std::string arena = std::format("{{\n\tmap\t\t\"{}\"\n\tlongname\t\"{}\"\n", zone, nameKey);
        if (!inputs.description.empty())
            arena += std::format("\tdescription\t\"{}\"\n", descriptionKey);
        arena += std::format("\tgametype\t\"{}\"\n\tmapimage\t\"{}\"\n}}\n", Join(gametypes), previewName);
        // <zone>.modes confirms the modes of map.arena to CoD Xe; it lists the same modes so that it fits its 47 characters.
        if (!WriteText(output / "map.arena", arena) || !WriteText(output / (zone + ".modes"), Join(gametypes) + "\n"))
            return false;

        con::info("{}: {} ({} and {}), map.arena and {}.modes (gametype {}; the entities support {})",
                  output.string(),
                  zone + ".ff",
                  loadZone + ".ff",
                  previewZone + ".ff",
                  zone,
                  Join(gametypes),
                  Join(supported));
        return true;
    }
} // namespace

namespace
{
    // clang-format off
    const CommandLineOption* const OPTION_HELP =
        CommandLineOption::Builder::Create()
        .WithShortName("?")
        .WithLongName("help")
        .WithDescription("Displays usage information.")
        .Build();

    const CommandLineOption* const OPTION_VERSION =
        CommandLineOption::Builder::Create()
        .WithLongName("version")
        .WithDescription("Prints the application version.")
        .Build();

    const CommandLineOption* const OPTION_VERBOSE =
        CommandLineOption::Builder::Create()
        .WithShortName("v")
        .WithLongName("verbose")
        .WithDescription("Outputs a lot more and more detailed messages.")
        .Build();

    const CommandLineOption* const OPTION_NO_COLOR =
        CommandLineOption::Builder::Create()
        .WithLongName("no-color")
        .WithDescription("Disables colored terminal output.")
        .Build();

    const CommandLineOption* const OPTION_NAME =
        CommandLineOption::Builder::Create()
        .WithLongName("name")
        .WithDescription("The map name shown in the game. Overrides map.json; one map folder only.")
        .WithParameter("text")
        .Build();

    const CommandLineOption* const OPTION_DESCRIPTION =
        CommandLineOption::Builder::Create()
        .WithLongName("description")
        .WithDescription("The map description shown in the game. Overrides map.json; one map folder only.")
        .WithParameter("text")
        .Build();

    const CommandLineOption* const OPTION_MODES =
        CommandLineOption::Builder::Create()
        .WithLongName("modes")
        .WithDescription("The modes to list, separated by spaces (for example \"dm war\"). Overrides map.json; one map folder only.")
        .WithParameter("modes")
        .Build();

    const CommandLineOption* const OPTION_OUTPUT =
        CommandLineOption::Builder::Create()
        .WithLongName("output")
        .WithDescription("The folder to write the package to. Defaults to <folder>/package; one map folder only.")
        .WithParameter("folder")
        .Build();

    const CommandLineOption* const OPTION_MODES_OF =
        CommandLineOption::Builder::Create()
        .WithLongName("modes-of")
        .WithDescription("Prints the modes a map's entity text (.ents, as the Unlinker dumps it) supports, and packages nothing.")
        .WithParameter("entityFile")
        .Build();
    // clang-format on

    const CommandLineOption* const COMMAND_LINE_OPTIONS[]{
        OPTION_HELP,
        OPTION_VERSION,
        OPTION_VERBOSE,
        OPTION_NO_COLOR,
        OPTION_NAME,
        OPTION_DESCRIPTION,
        OPTION_MODES,
        OPTION_OUTPUT,
        OPTION_MODES_OF,
    };

    void PrintUsage()
    {
        UsageInformation usage("MapPackager.exe");
        for (const auto* commandLineOption : COMMAND_LINE_OPTIONS)
            usage.AddCommandLineOption(commandLineOption);
        usage.AddArgument("mapFolder");
        usage.SetVariableArguments(true);
        usage.Print();

        con::info("");
        con::info("Drop a map folder onto MapPackager.exe, or pass it as an argument.");
        con::info("The folder holds the map zone (<folder name>.ff), loadscreen_<zone>.dds/.png (or loadscreen.dds/.png),");
        con::info("optionally preview_<zone>.dds/.png (default: the loading screen), preview_<zone>_lobby.dds/.png and preview_<zone>_vote.dds/.png");
        con::info("(default: the preview image) and");
        con::info("map.json: {\"name\": \"...\", \"description\": \"...\", \"modes\": \"dm war\"}.");
        con::info("Writes <zone>.ff, <zone>_load.ff, <zone>_preview.ff, map.arena and <zone>.modes; the zones' sources go to sources/.");
    }

    std::optional<std::string> OptionValue(const ArgumentParser& parser, const CommandLineOption* option)
    {
        if (!parser.IsOptionSpecified(option))
            return std::nullopt;
        return parser.GetValueForOption(option);
    }
} // namespace

bool RunMapPackager(const int argc, const char** argv)
{
    con::init();

    ArgumentParser parser(COMMAND_LINE_OPTIONS, std::extent_v<decltype(COMMAND_LINE_OPTIONS)>);
    if (!parser.ParseArguments(argc, argv))
    {
        PrintUsage();
        return false;
    }

    if (parser.IsOptionSpecified(OPTION_HELP))
    {
        PrintUsage();
        return true;
    }

    if (parser.IsOptionSpecified(OPTION_VERSION))
    {
        con::info("OpenAssetTools MapPackager {}", GIT_VERSION);
        return true;
    }

    con::set_log_level(parser.IsOptionSpecified(OPTION_VERBOSE) ? con::LogLevel::DEBUG : con::LogLevel::INFO);
    con::set_use_color(!parser.IsOptionSpecified(OPTION_NO_COLOR));

    if (const auto entityFile = OptionValue(parser, OPTION_MODES_OF))
    {
        std::ifstream file(*entityFile, std::ios::in | std::ios::binary);
        if (!file.is_open())
        {
            con::error("Cannot open {}", *entityFile);
            return false;
        }
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        std::cout << Join(map_packager::SupportedModesIW5(text)) << "\n";
        return true;
    }

    const auto name = OptionValue(parser, OPTION_NAME);
    const auto description = OptionValue(parser, OPTION_DESCRIPTION);
    const auto modes = OptionValue(parser, OPTION_MODES);
    std::optional<fs::path> output;
    if (const auto outputValue = OptionValue(parser, OPTION_OUTPUT))
        output = *outputValue;
    std::vector<fs::path> folders;
    for (const auto& argument : parser.GetArguments())
        folders.emplace_back(argument);

    if (folders.size() > 1u && (output || name || description || modes))
    {
        con::error("--output, --name, --description and --modes apply to one map: package one folder at a time with them, or give each folder a map.json");
        return false;
    }

    if (folders.empty())
    {
        PrintUsage();
        return false;
    }

    auto ok = true;
    for (const auto& folder : folders)
    {
        Inputs inputs;
        if (!ReadInputs(folder, name, description, modes, inputs))
        {
            ok = false;
            continue;
        }
        const auto destination = output ? *output : folder / "package";
        if (fs::exists(destination))
        {
            con::error("{} exists; choose a new output folder (--output)", destination.string());
            ok = false;
            continue;
        }
        ok = Package(inputs, destination) && ok;
    }
    return ok;
}
