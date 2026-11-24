#include "LightDefDumperIW5Xenon.h"

#include "LightDef/LightDefCommon.h"
#include "Utils/Logging/Log.h"

#include <cstdint>
#include <optional>

using namespace IW5Xenon;

namespace
{
    const char* ImageNameWithoutReferencePrefix(const Image* image)
    {
        if (!image || !image->name)
            return "";
        return image->name[0] == ',' ? &image->name[1] : image->name;
    }

    // Each attenuation image takes its width plus two border pixels of the falloff lightmap, and the last word of a
    // GfxLightDef is where its row starts, so the start of the next light holds the width of this light's image. An
    // image that the zone only references has no width of its own (another zone holds it); this width is what the
    // loader needs to place the light after it without that zone.
    std::optional<std::uint32_t> ReferencedAttenuationWidth(const Zone& zone, const LightDef& lightDef)
    {
        if (!lightDef.attenuation->name || lightDef.attenuation->name[0] != ',')
            return std::nullopt;

        auto found = false;
        for (const auto* asset : zone.m_pools)
        {
            if (asset->m_type != ASSET_TYPE_LIGHT_DEF)
                continue;

            const auto* light = static_cast<const LightDef*>(asset->m_ptr);
            if (!found)
            {
                found = light == &lightDef;
                continue;
            }

            // Lights without an attenuation image have no row.
            if (!light->attenuation)
                continue;

            constexpr auto BORDER_PIXELS = 2u;
            if (light->word14 < lightDef.word14 + BORDER_PIXELS)
                return std::nullopt;

            return light->word14 - lightDef.word14 - BORDER_PIXELS;
        }

        return std::nullopt;
    }
} // namespace

namespace light_def
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetLightDef::Type>& asset)
    {
        const auto* lightDef = asset.Asset();
        if (lightDef->attenuation == nullptr || lightDef->attenuation->name == nullptr)
        {
            con::error("GfxLightDef attenuation data was invalid!");
            return;
        }

        const auto assetFile = context.OpenAssetFile(GetFileNameForAsset(asset.m_name));
        if (!assetFile)
        {
            con::error("Could not open GfxLightDef file for dumping!");
            return;
        }

        auto& stream = *assetFile;

        // The sampler state is the first byte of the four-byte slot that follows each image pointer.
        stream << static_cast<char>(lightDef->opaque08[0]) << ImageNameWithoutReferencePrefix(lightDef->attenuation) << '\0'
               << static_cast<char>(lightDef->opaque10[0]) << ImageNameWithoutReferencePrefix(lightDef->cucoloris) << '\0';

        // The width of a referenced attenuation image follows as a 32-bit little-endian value when a light comes after.
        if (const auto width = ReferencedAttenuationWidth(context.m_zone, *lightDef))
        {
            for (auto shift = 0u; shift < 32u; shift += 8u)
                stream << static_cast<char>((*width >> shift) & 0xFFu);
        }
    }
} // namespace light_def
