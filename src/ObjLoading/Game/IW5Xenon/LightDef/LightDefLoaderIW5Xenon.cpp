#include "LightDefLoaderIW5Xenon.h"

#include "Asset/IZoneAssetCreationState.h"
#include "LightDef/LightDefCommon.h"
#include "Utils/Logging/Log.h"

#include <cstdint>
#include <cstring>
#include <optional>

using namespace IW5Xenon;

namespace
{
    constexpr auto MAX_LMAP_USAGE = 512;

    // The image width is the big-endian 16-bit word at +0x40 of the GfxImage record.
    int GetImageWidth(const Image& image)
    {
        return (image.opaque40To47[0] << 8) | image.opaque40To47[1];
    }

    // Each attenuation image takes its width plus two border pixels of the falloff lightmap, like on PC.
    // The last word of the GfxLightDef record is where the light's row starts. A light's own width is only needed for
    // the start of the next light. For an attenuation image that the zone only references, the light's file holds the
    // width the dumped zone gave it; without that, the image is loaded when a light follows.
    class LightDefAssetCreationState final : public IZoneAssetCreationState
    {
    public:
        void SetLightDefLookupStart(LightDef& lightDef, const std::optional<std::uint32_t> referencedAttenuationWidth, AssetCreationContext& context)
        {
            if (!lightDef.attenuation)
                return;

            if (m_previous_attenuation)
            {
                const auto* previous = m_previous_attenuation;
                const auto previousWidth = m_previous_referenced_width;
                m_previous_attenuation = nullptr;

                int width;
                if (previous->name && previous->name[0] == ',' && previousWidth)
                    width = static_cast<int>(*previousWidth);
                else
                {
                    // The width needs the actual image, so force load it if it is a reference
                    if (previous->name && previous->name[0] == ',')
                    {
                        const auto* forceLoadedImage = context.ForceLoadDependency<AssetImage>(&previous->name[1]);
                        if (!forceLoadedImage)
                        {
                            con::error("Cannot set the lightmap lookup start of GfxLightDef \"{}\": the previous attenuation image is not available",
                                       lightDef.name);
                            m_failed = true;
                            return;
                        }

                        previous = forceLoadedImage->Asset();
                    }
                    width = GetImageWidth(*previous);
                }

                m_lmap_pixels_used_for_falloff += width + 2;
                if (m_lmap_pixels_used_for_falloff > MAX_LMAP_USAGE)
                {
                    con::error("Total pixel width of all attenuation textures plus 2 border pixels is {} > {}", m_lmap_pixels_used_for_falloff, MAX_LMAP_USAGE);
                }
            }

            if (m_failed)
                return;

            lightDef.word14 = static_cast<std::uint32_t>(m_lmap_pixels_used_for_falloff + 1);
            m_previous_attenuation = lightDef.attenuation;
            m_previous_referenced_width = referencedAttenuationWidth;
        }

    private:
        int m_lmap_pixels_used_for_falloff = 0;
        const Image* m_previous_attenuation = nullptr;
        std::optional<std::uint32_t> m_previous_referenced_width;
        bool m_failed = false;
    };

    class LoaderLightDef final : public AssetCreator<AssetLightDef>
    {
    public:
        LoaderLightDef(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto filename = light_def::GetFileNameForAsset(assetName);
            const auto file = m_search_path.Open(filename);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* lightDef = m_memory.Alloc<LightDef>();
            std::memset(lightDef, 0, sizeof(LightDef));
            lightDef->name = m_memory.Dup(assetName.c_str());

            AssetRegistration<AssetLightDef> registration(assetName, lightDef);

            // Each image name is preceded by its sampler state, the first byte of the four-byte slot after the image pointer.
            char attenuationSamplerState = 0;
            file.m_stream->read(&attenuationSamplerState, 1);
            lightDef->opaque08[0] = static_cast<std::uint8_t>(attenuationSamplerState);

            std::string attenuationName;
            std::getline(*file.m_stream, attenuationName, '\0');
            auto* attenuationImage = context.LoadDependency<AssetImage>(attenuationName);
            if (!attenuationImage)
            {
                con::error("Could not load GfxLightDef \"{}\" due to missing attenuation image \"{}\"", assetName, attenuationName);
                return AssetCreationResult::Failure();
            }
            registration.AddDependency(attenuationImage);
            lightDef->attenuation = attenuationImage->Asset();

            char cucolorisSamplerState = 0;
            file.m_stream->read(&cucolorisSamplerState, 1);
            lightDef->opaque10[0] = static_cast<std::uint8_t>(cucolorisSamplerState);

            std::string cucolorisName;
            std::getline(*file.m_stream, cucolorisName, '\0');
            if (!cucolorisName.empty())
            {
                auto* cucolorisImage = context.LoadDependency<AssetImage>(cucolorisName);
                if (!cucolorisImage)
                {
                    con::error("Could not load GfxLightDef \"{}\" due to missing cucoloris image \"{}\"", assetName, cucolorisName);
                    return AssetCreationResult::Failure();
                }
                registration.AddDependency(cucolorisImage);
                lightDef->cucoloris = cucolorisImage->Asset();
            }

            // The width of a referenced attenuation image may follow as a 32-bit little-endian value.
            std::optional<std::uint32_t> referencedAttenuationWidth;
            std::uint8_t widthBytes[4];
            if (file.m_stream->read(reinterpret_cast<char*>(widthBytes), sizeof(widthBytes)) && file.m_stream->gcount() == sizeof(widthBytes))
                referencedAttenuationWidth =
                    widthBytes[0] | (widthBytes[1] << 8u) | (widthBytes[2] << 16u) | (static_cast<std::uint32_t>(widthBytes[3]) << 24u);

            context.GetZoneAssetCreationState<LightDefAssetCreationState>().SetLightDefLookupStart(*lightDef, referencedAttenuationWidth, context);

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace light_def
{
    std::unique_ptr<AssetCreator<AssetLightDef>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<LoaderLightDef>(memory, searchPath);
    }
} // namespace light_def
