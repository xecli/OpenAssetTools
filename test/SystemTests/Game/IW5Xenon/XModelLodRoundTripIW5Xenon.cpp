#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>

namespace
{
    // Each 40-byte XModelLodInfo holds two pointers: modelSurfs (+0x08), which the game follows when
    // it loads the model, and surfs (+0x24), which the game never reads from the fastfile and fills in
    // at runtime. The second slot is zero in every stock zone and must be written as zero even when
    // the source bytes of the model carry a value there.
    TEST_CASE("IW5 Xenon XModel LOD runtime surface pointers are written as zero", "[iw5][xbox][system]")
    {
        const std::string name = "XModelLodRoundTripIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* model = zone.Memory().Alloc<IW5Xenon::XModel>();
            model->name = "lod_test";
            for (size_t lod = 0; lod < 4u; ++lod)
            {
                auto& info = model->lodInfo[lod];
                info.dist = std::bit_cast<float>(0x44000000u); // first byte of the LOD distance: copied as is
                info.surfs = reinterpret_cast<IW5Xenon::XSurface*>(static_cast<std::uintptr_t>(0xAAAAAAAAu));
            }
            zone.m_pools.AddAsset<IW5Xenon::AssetXModel>(std::make_unique<XAssetInfo<IW5Xenon::XModel>>(IW5Xenon::ASSET_TYPE_XMODEL, model->name, model));
            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }
        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<IW5Xenon::AssetXModel>("lod_test");
        REQUIRE(info);
        for (size_t lod = 0; lod < 4u; ++lod)
        {
            const auto& lodInfo = info->Asset()->lodInfo[lod];
            REQUIRE(std::bit_cast<std::uint32_t>(lodInfo.dist) >> 24u == 0x44u);
            // The stored surfaces pointer, as the loader keeps it.
            const auto storedSurfs = reinterpret_cast<std::uintptr_t>(lodInfo.surfs);
            for (size_t byte = 0; byte < 4u; ++byte)
                REQUIRE(((storedSurfs >> (byte * 8u)) & 0xFFu) == 0u);
        }
    }
} // namespace
