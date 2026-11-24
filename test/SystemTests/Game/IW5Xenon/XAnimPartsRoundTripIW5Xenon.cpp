#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>

namespace fs = std::filesystem;

namespace
{
    template<typename T> T* AllocVariable(Zone& zone, const size_t bytes)
    {
        auto* value = static_cast<T*>(zone.Memory().AllocRaw(bytes));
        std::memset(value, 0, bytes);
        return value;
    }

    // An animation with 300 frames uses two-byte frame indices. Every array the loader converts to
    // host order and every delta form (dynamic translation, constant and dynamic rotation) must come
    // back unchanged after writing and reloading.
    IW5Xenon::XAnimParts* CreateAnimation(Zone& zone)
    {
        auto* anim = zone.Memory().Alloc<IW5Xenon::XAnimParts>();
        anim->name = "rt_anim";
        anim->numframes = 300u;
        anim->framerate = 30.0f;
        anim->frequency = 0.1f;

        anim->dataShortCount = 2u;
        anim->dataShort = zone.Memory().Alloc<short>(2u);
        anim->dataShort[0] = 0x1234;
        anim->dataShort[1] = -2;
        anim->dataIntCount = 1u;
        anim->dataInt = zone.Memory().Alloc<int>(1u);
        anim->dataInt[0] = 0x01020304;
        anim->randomDataShortCount = 1u;
        anim->randomDataShort = zone.Memory().Alloc<short>(1u);
        anim->randomDataShort[0] = 7;
        anim->randomDataIntCount = 1u;
        anim->randomDataInt = zone.Memory().Alloc<int>(1u);
        anim->randomDataInt[0] = 0x0A0B0C0D;
        anim->indexCount = 2u;
        anim->indices._2 = zone.Memory().Alloc<uint16_t>(2u);
        anim->indices._2[0] = 0x0102u;
        anim->indices._2[1] = 0x0201u;

        auto* delta = zone.Memory().Alloc<IW5::XAnimDeltaPart>();

        auto* trans = AllocVariable<IW5::XAnimPartTrans>(zone, sizeof(IW5::XAnimPartTrans) + sizeof(uint16_t));
        trans->size = 1u;
        trans->u.frames.mins.v[0] = 1.0f;
        trans->u.frames.size.v[2] = 2.0f;
        trans->u.frames.indices._2[0] = 5u;
        trans->u.frames.indices._2[1] = 0x0300u;
        auto* transFrames = static_cast<IW5::UShortVec*>(zone.Memory().AllocRaw(2u * sizeof(IW5::UShortVec)));
        const uint16_t transValues[6]{1u, 2u, 3u, 0x1000u, 0x2000u, 0x3000u};
        std::memcpy(transFrames, transValues, sizeof(transValues));
        trans->u.frames.frames._2 = transFrames;
        delta->trans = trans;

        auto* quat2 = AllocVariable<IW5::XAnimDeltaPartQuat2>(zone, sizeof(IW5::XAnimDeltaPartQuat2));
        quat2->u.frame0.value[0] = 3;
        quat2->u.frame0.value[1] = -4;
        delta->quat2 = quat2;

        auto* quat = AllocVariable<IW5::XAnimDeltaPartQuat>(zone, sizeof(IW5::XAnimDeltaPartQuat) + sizeof(uint16_t));
        quat->size = 1u;
        quat->u.frames.indices._2[0] = 9u;
        quat->u.frames.indices._2[1] = 0x0400u;
        auto* quatFrames = zone.Memory().Alloc<IW5::XQuat>(2u);
        for (int16_t i = 0; i < 8; ++i)
            quatFrames[i / 4].value[i % 4] = static_cast<int16_t>(i * 1000 - 3000);
        quat->u.frames.frames = quatFrames;
        delta->quat = quat;

        anim->deltaPart = delta;
        return anim;
    }

    TEST_CASE("IW5 Xenon XAnimParts data arrays and delta part survive writing and reloading", "[iw5][xbox][system][xanim]")
    {
        const auto outputPath = oat::paths::GetTempDirectory("XAnimPartsRoundTripIW5Xenon");
        const auto zonePath = (outputPath / "XAnimPartsRoundTripIW5Xenon.ff").string();
        {
            Zone zone("XAnimPartsRoundTripIW5Xenon", 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* anim = CreateAnimation(zone);
            zone.m_pools.AddAsset<IW5Xenon::AssetXAnim>(std::make_unique<XAssetInfo<IW5Xenon::XAnimParts>>(IW5Xenon::ASSET_TYPE_XANIMPARTS, anim->name, anim));
            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        auto maybeZone = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(maybeZone);
        const auto* info = (*maybeZone)->m_pools.GetAsset<IW5Xenon::AssetXAnim>("rt_anim");
        REQUIRE(info);
        const auto* anim = info->Asset();

        REQUIRE(anim->numframes == 300u);
        REQUIRE(anim->dataShort[0] == 0x1234);
        REQUIRE(anim->dataShort[1] == -2);
        REQUIRE(anim->dataInt[0] == 0x01020304);
        REQUIRE(anim->randomDataShort[0] == 7);
        REQUIRE(anim->randomDataInt[0] == 0x0A0B0C0D);
        REQUIRE(anim->indices._2[0] == 0x0102u);
        REQUIRE(anim->indices._2[1] == 0x0201u);

        REQUIRE(anim->deltaPart != nullptr);
        const auto* trans = anim->deltaPart->trans;
        REQUIRE(trans != nullptr);
        REQUIRE(trans->size == 1u);
        REQUIRE(trans->u.frames.mins.v[0] == 1.0f);
        REQUIRE(trans->u.frames.size.v[2] == 2.0f);
        REQUIRE(trans->u.frames.indices._2[1] == 0x0300u);
        REQUIRE(trans->u.frames.frames._2[1][2] == 0x3000u);

        const auto* quat2 = anim->deltaPart->quat2;
        REQUIRE(quat2 != nullptr);
        REQUIRE(quat2->size == 0u);
        REQUIRE(quat2->u.frame0.value[1] == -4);

        const auto* quat = anim->deltaPart->quat;
        REQUIRE(quat != nullptr);
        REQUIRE(quat->size == 1u);
        REQUIRE(quat->u.frames.indices._2[1] == 0x0400u);
        REQUIRE(quat->u.frames.frames[1].value[3] == 4000);
    }
} // namespace
