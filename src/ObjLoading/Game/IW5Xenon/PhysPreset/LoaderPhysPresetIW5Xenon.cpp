#include "LoaderPhysPresetIW5Xenon.h"

#include "Game/IW5/ObjConstantsIW5.h"
#include "Game/IW5/PhysPreset/InfoStringLoaderPhysPresetIW5.h"
#include "Game/IW5Xenon/InfoString/InfoStringLoaderIW5Xenon.h"
#include "PhysPreset/PhysPresetCommon.h"
#include "Utils/Logging/Log.h"

using namespace IW5Xenon;

namespace
{
    // The Xbox 360 build stores IW5::PhysPreset, so its info strings are read like the PC ones.
    InfoStringAssetCreator CreatePhysPreset(MemoryManager& memory, Zone& zone)
    {
        return [&memory, &zone](const std::string& assetName, const InfoString& infoString, AssetCreationContext& context)
        {
            auto* physPreset = memory.Alloc<IW5::PhysPreset>();
            physPreset->name = memory.Dup(assetName.c_str());

            AssetRegistration<AssetPhysPreset> registration(assetName, physPreset);
            if (!phys_preset::ConvertInfoStringIW5(infoString, *physPreset, zone.m_script_strings, memory, context, registration))
            {
                con::error("Failed to parse phys preset: \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        };
    }
} // namespace

namespace phys_preset
{
    std::unique_ptr<AssetCreator<AssetPhysPreset>> CreateRawLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<RawInfoStringLoader<AssetPhysPreset>>(
            searchPath, GetFileNameForAssetName, IW5::INFO_STRING_PREFIX_PHYS_PRESET, CreatePhysPreset(memory, zone));
    }

    std::unique_ptr<AssetCreator<AssetPhysPreset>> CreateGdtLoaderIW5Xenon(MemoryManager& memory, IGdtQueryable& gdt, Zone& zone)
    {
        return std::make_unique<GdtInfoStringLoader<AssetPhysPreset>>(gdt, IW5::GDF_FILENAME_PHYS_PRESET, CreatePhysPreset(memory, zone));
    }
} // namespace phys_preset
