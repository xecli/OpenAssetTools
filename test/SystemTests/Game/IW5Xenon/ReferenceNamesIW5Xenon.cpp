#include "Game/IW5Xenon/IW5Xenon.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <sstream>
#include <string>

namespace
{
    // Stock zones store one string for reference assets that share a name. A zone whose two
    // reference assets carry separate copies of the name must be written like one whose assets
    // point at the same string.
    std::string WriteReferencePair(const char* imageName, const char* presetName)
    {
        Zone zone("ReferenceNamesIW5Xenon", 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
        auto* image = zone.Memory().Alloc<IW5Xenon::Image>();
        image->name = imageName;
        zone.m_pools.AddAsset<IW5Xenon::AssetImage>(std::make_unique<XAssetInfo<IW5Xenon::Image>>(IW5Xenon::ASSET_TYPE_IMAGE, image->name, image));
        auto* preset = zone.Memory().Alloc<IW5::PhysPreset>();
        preset->name = presetName;
        zone.m_pools.AddAsset<IW5Xenon::AssetPhysPreset>(std::make_unique<XAssetInfo<IW5::PhysPreset>>(IW5Xenon::ASSET_TYPE_PHYSPRESET, preset->name, preset));
        std::ostringstream stream(std::ios::binary);
        REQUIRE(ZoneWriting::WriteZone(stream, zone));
        return stream.str();
    }

    TEST_CASE("IW5 Xenon reference assets that share a name share one string", "[iw5][xbox][system]")
    {
        const std::string first = ",default";
        const std::string second = ",default";
        REQUIRE(first.c_str() != second.c_str());

        const auto shared = WriteReferencePair(first.c_str(), first.c_str());
        const auto separate = WriteReferencePair(first.c_str(), second.c_str());
        REQUIRE(separate == shared);

        // Names that differ are still written each.
        const std::string other = ",other";
        REQUIRE(WriteReferencePair(first.c_str(), other.c_str()).size() != shared.size());
    }
} // namespace
