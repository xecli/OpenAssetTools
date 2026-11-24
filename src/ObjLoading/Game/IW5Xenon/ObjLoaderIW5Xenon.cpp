#include "ObjLoaderIW5Xenon.h"

#include "Asset/IDefaultAssetCreator.h"
#include "Font/FontLoaderIW5Xenon.h"
#include "Fx/LoaderFxIW5Xenon.h"
#include "Fx/LoaderImpactFxIW5Xenon.h"
#include "Fx/LoaderSurfaceFxIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "GlobalAssetPoolsLoaderIW5Xenon.h"
#include "Image/LoaderImageIW5Xenon.h"
#include "Leaderboard/LoaderLeaderboardIW5Xenon.h"
#include "LightDef/LightDefLoaderIW5Xenon.h"
#include "Localize/LoaderLocalizeIW5Xenon.h"
#include "Maps/AddonMapEntsLoaderIW5Xenon.h"
#include "Material/LoaderMaterialIW5Xenon.h"
#include "Menu/LoaderMenuListIW5Xenon.h"
#include "PhysPreset/LoaderPhysPresetIW5Xenon.h"
#include "RawFile/LoaderRawFileIW5Xenon.h"
#include "Script/LoaderScriptFileIW5Xenon.h"
#include "Sound/LoaderLoadedSoundIW5Xenon.h"
#include "Sound/LoaderSndDriverGlobalsIW5Xenon.h"
#include "Sound/LoaderSoundCurveIW5Xenon.h"
#include "Sound/LoaderSoundIW5Xenon.h"
#include "StringTable/LoaderStringTableIW5Xenon.h"
#include "StructuredDataDef/LoaderStructuredDataDefIW5Xenon.h"
#include "Techset/LoaderPixelShaderIW5Xenon.h"
#include "Tracer/LoaderTracerIW5Xenon.h"
#include "Vehicle/LoaderVehicleIW5Xenon.h"
#include "Weapon/LoaderAttachmentIW5Xenon.h"
#include "Weapon/LoaderWeaponIW5Xenon.h"
#include "World/LoaderClipMapIW5Xenon.h"
#include "World/LoaderComWorldIW5Xenon.h"
#include "World/LoaderFxWorldIW5Xenon.h"
#include "World/LoaderGfxWorldIW5Xenon.h"
#include "World/LoaderGlassWorldIW5Xenon.h"
#include "World/LoaderPathDataIW5Xenon.h"
#include "World/LoaderPhysCollmapIW5Xenon.h"
#include "World/LoaderVehicleTrackIW5Xenon.h"
#include "XAnim/LoaderXAnimIW5Xenon.h"
#include "XModel/LoaderXModelGltfIW5Xenon.h"
#include "XModel/LoaderXModelIW5Xenon.h"
#include "XModel/LoaderXModelSurfsIW5Xenon.h"
#include "Zone/ScriptStringTableLoaderIW5Xenon.h"
#include "Zone/SharedAssetCheckIW5Xenon.h"

using namespace IW5Xenon;

namespace
{
    void ConfigureDefaultCreators(AssetCreatorCollection& collection, Zone& zone)
    {
        auto& memory = zone.Memory();

        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetPhysPreset>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetPhysCollMap>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetXAnim>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetXModelSurfs>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetXModel>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetMaterial>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetPixelShader>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetTechniqueSet>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetImage>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetSound>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetSoundCurve>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetLoadedSound>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetClipMap>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetComWorld>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetGlassWorld>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetPathData>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetMapEnts>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetFxWorld>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetGfxWorld>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetLightDef>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetFont>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetMenuList>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetMenu>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetLocalize>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetAttachment>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetWeapon>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetSndDriverGlobals>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetFx>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetImpactFx>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetSurfaceFx>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetVehicleTrack>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetAddonMapEnts>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetRawFile>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetScript>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetStringTable>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetLeaderboard>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetStructuredDataDefSet>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetTracer>>(memory));
        collection.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetVehicle>>(memory));
    }

    void ConfigureGlobalAssetPoolsLoaders(AssetCreatorCollection& collection, Zone& zone)
    {
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetPhysPreset>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetPhysCollMap>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetXAnim>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetXModelSurfs>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetXModel>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetMaterial>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetPixelShader>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetTechniqueSet>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetImage>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetSound>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetSoundCurve>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetLoadedSound>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetClipMap>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetComWorld>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetGlassWorld>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetPathData>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetMapEnts>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetFxWorld>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetGfxWorld>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetLightDef>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetFont>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetMenuList>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetMenu>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetLocalize>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetAttachment>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetWeapon>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetSndDriverGlobals>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetFx>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetImpactFx>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetSurfaceFx>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetVehicleTrack>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetAddonMapEnts>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetRawFile>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetScript>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetStringTable>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetLeaderboard>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetStructuredDataDefSet>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetTracer>>(zone));
        collection.AddAssetCreator(std::make_unique<GlobalAssetPoolsLoaderIW5Xenon<AssetVehicle>>(zone));
    }

    // Asset types loaded from files, in the forms the IW5 Xbox 360 dumpers write: the IW5 file formats for every type
    // the PC build loads from files, materials from the IW5 Xbox 360 material JSON, pixel shaders from their dumped
    // Xenon program files, images from DDS or .xbox360.img files, menu lists from menu source and animations, models
    // and their surfaces from the console files the dumpers write (animations also from IW5 compiled animations).
    void ConfigureLoaders(AssetCreatorCollection& collection, Zone& zone, ISearchPath& searchPath, IGdtQueryable& gdt)
    {
        auto& memory = zone.Memory();

        collection.AddAssetCreator(phys_preset::CreateRawLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(phys_preset::CreateGdtLoaderIW5Xenon(memory, gdt, zone));
        collection.AddAssetCreator(phys_collmap::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(xanim::CreateLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(xmodel_surfs::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(xmodel::CreateLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(xmodel::CreateGltfLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(xmodel_surfs::CreateJsonLoaderIW5Xenon(searchPath, zone));
        collection.AddAssetCreator(image::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(sound_curve::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(sound::CreateAliasLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(sound::CreateLoadedSoundLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(snd_driver_globals::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(light_def::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(font::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(localize::CreateLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(attachment::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(fx::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(impact_fx::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(surface_fx::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(weapon::CreateRawLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(weapon::CreateGdtLoaderIW5Xenon(memory, searchPath, gdt, zone));
        collection.AddAssetCreator(material::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(techset::CreatePixelShaderLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(menu::CreateMenuListLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(clip_map::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(com_world::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(glass_world::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(fx_world::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(gfx_world::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(path_data::CreateLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(vehicle_track::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(addon_map_ents::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(raw_file::CreateLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(script::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(string_table::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(leaderboard::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(structured_data_def::CreateLoaderIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(tracer::CreateRawLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(tracer::CreateGdtLoaderIW5Xenon(memory, gdt, zone));
        collection.AddAssetCreator(vehicle::CreateRawLoaderIW5Xenon(memory, searchPath, zone));
        collection.AddAssetCreator(vehicle::CreateGdtLoaderIW5Xenon(memory, gdt, zone));
    }
} // namespace

void ObjLoader::LoadReferencedContainersForZone(ISearchPath& searchPath, Zone& zone) const
{
    (void)searchPath;
    (void)zone;
}

void ObjLoader::UnloadContainersOfZone(Zone& zone) const
{
    (void)zone;
}

void ObjLoader::ConfigureCreatorCollection(AssetCreatorCollection& collection, Zone& zone, ISearchPath& searchPath, IGdtQueryable& gdt) const
{
    // As for IW5: an asset read from files replaces the asset of the same name in a loaded zone, which the global asset
    // pools then only provide when no file is found.
    // The zone keeps the script string indices of its dumped table; every asset created then adds to that table.
    script_string_table::LoadIW5Xenon(zone, searchPath);

    ConfigureDefaultCreators(collection, zone);
    ConfigureLoaders(collection, zone, searchPath, gdt);
    ConfigureGlobalAssetPoolsLoaders(collection, zone);
    collection.AddAssetCreator(raw_file::CreateZoneRawFileCreatorIW5Xenon(zone.Memory(), searchPath, zone));
    collection.AddAssetPostProcessor(zone_check::CreateSharedAssetCheckIW5Xenon(zone));
}
