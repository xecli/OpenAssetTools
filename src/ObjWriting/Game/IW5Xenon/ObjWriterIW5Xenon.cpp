#include "ObjWriterIW5Xenon.h"

#include "Font/FontDumperIW5Xenon.h"
#include "Fx/FxJsonDumperIW5Xenon.h"
#include "Fx/ImpactFxJsonDumperIW5Xenon.h"
#include "Fx/SurfaceFxJsonDumperIW5Xenon.h"
#include "Image/ImageDumperIW5Xenon.h"
#include "Leaderboard/LeaderboardJsonDumperIW5Xenon.h"
#include "LightDef/LightDefDumperIW5Xenon.h"
#include "Localize/LocalizeDumperIW5Xenon.h"
#include "Maps/AddonMapEntsDumperIW5Xenon.h"
#include "Maps/MapEntsDumperIW5Xenon.h"
#include "Material/MaterialJsonDumperIW5Xenon.h"
#include "Menu/MenuDumperIW5Xenon.h"
#include "Menu/MenuListDumperIW5Xenon.h"
#include "PhysPreset/PhysPresetInfoStringDumperIW5Xenon.h"
#include "RawFile/RawFileDumperIW5Xenon.h"
#include "Script/ScriptDumperIW5Xenon.h"
#include "Sound/SndCurveDumperIW5Xenon.h"
#include "Sound/SndDriverGlobalsDumperIW5Xenon.h"
#include "Sound/SoundDumperIW5Xenon.h"
#include "StringTable/StringTableDumperIW5Xenon.h"
#include "StructuredDataDef/StructuredDataDefDumperIW5Xenon.h"
#include "Techset/TechsetDumperIW5Xenon.h"
#include "Tracer/TracerDumperIW5Xenon.h"
#include "Vehicle/VehicleDumperIW5Xenon.h"
#include "Weapon/AttachmentJsonDumperIW5Xenon.h"
#include "Weapon/WeaponDumperIW5Xenon.h"
#include "World/ClipMapDumperIW5Xenon.h"
#include "World/ComWorldDumperIW5Xenon.h"
#include "World/FxWorldDumperIW5Xenon.h"
#include "World/GfxWorldDumperIW5Xenon.h"
#include "World/GlassWorldDumperIW5Xenon.h"
#include "World/PathDataDumperIW5Xenon.h"
#include "World/PhysCollmapDumperIW5Xenon.h"
#include "World/VehicleTrackDumperIW5Xenon.h"
#include "XAnim/XAnimDumperIW5Xenon.h"
#include "XModel/XModelDumperIW5Xenon.h"
#include "XModel/XModelSurfsDumperIW5Xenon.h"
#include "Zone/ScriptStringTableDumperIW5Xenon.h"

using namespace IW5Xenon;

void ObjWriter::RegisterAssetDumpers(AssetDumpingContext& context)
{
    RegisterAssetDumper(std::make_unique<xanim::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<xmodel_surfs::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<xmodel::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<material::JsonDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<techset::PixelShaderDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<techset::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<image::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<raw_file::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<script::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<string_table::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<localize::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<attachment::JsonDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<weapon::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<fx::JsonDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<impact_fx::JsonDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<leaderboard::JsonDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<phys_preset::InfoStringDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<menu::MenuListDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<menu::MenuDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<phys_collmap::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<clip_map::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<com_world::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<glass_world::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<fx_world::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<gfx_world::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<path_data::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<surface_fx::JsonDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<vehicle_track::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<map_ents::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<addon_map_ents::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<sound_curve::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<sound::LoadedSoundDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<sound::AliasDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<snd_driver_globals::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<light_def::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<font::JsonDumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<structured_data_def::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<tracer::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<vehicle::DumperIW5Xenon>());
    RegisterAssetDumper(std::make_unique<script_string_table::DumperIW5Xenon>());
}
