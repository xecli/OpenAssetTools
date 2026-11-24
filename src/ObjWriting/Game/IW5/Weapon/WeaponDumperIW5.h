#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5/IW5.h"

#include <string>
#include <utility>
#include <vector>

namespace weapon
{
    class DumperIW5 final : public AbstractAssetDumper<IW5::AssetWeapon>
    {
    public:
        // Dumps a weapon given as an IW5 structure. Script strings are resolved from the given zone. Extra values are written
        // with the values of the weapon fields.
        static void DumpWeapon(AssetDumpingContext& context,
                               const std::string& assetName,
                               const IW5::WeaponCompleteDef& weapon,
                               const Zone& zone,
                               const std::vector<std::pair<std::string, std::string>>& extraValues = {});

    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5::AssetWeapon::Type>& asset) override;
    };
} // namespace weapon
