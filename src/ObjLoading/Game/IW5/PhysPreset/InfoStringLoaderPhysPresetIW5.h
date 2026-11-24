#pragma once

#include "Asset/AssetCreationContext.h"
#include "Asset/AssetCreationResult.h"
#include "Game/IW5/IW5.h"
#include "InfoString/InfoString.h"

namespace phys_preset
{
    // Fills physPreset, whose name must already be set, from a phys preset info string.
    bool ConvertInfoStringIW5(const InfoString& infoString,
                              IW5::PhysPreset& physPreset,
                              ZoneScriptStrings& zoneScriptStrings,
                              MemoryManager& memory,
                              AssetCreationContext& context,
                              GenericAssetRegistration& registration);

    class InfoStringLoaderIW5
    {
    public:
        InfoStringLoaderIW5(MemoryManager& memory, Zone& zone);

        AssetCreationResult CreateAsset(const std::string& assetName, const InfoString& infoString, AssetCreationContext& context);

    private:
        MemoryManager& m_memory;
        Zone& m_zone;
    };
} // namespace phys_preset
