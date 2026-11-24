#include "LoaderSoundCurveIW5Xenon.h"

#include "Parsing/Graph2D/Graph2DReader.h"
#include "Sound/SoundCurveCommon.h"
#include "Utils/Logging/Log.h"

#include <cstdint>
#include <cstring>

using namespace IW5Xenon;

namespace
{
    class LoaderSoundCurve final : public AssetCreator<AssetSoundCurve>
    {
    public:
        LoaderSoundCurve(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto fileName = sound_curve::GetFileNameForAssetName(assetName);
            const auto file = m_search_path.Open(fileName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            const auto sndCurveData = graph2d::Read("sound curve", "SNDCURVE", *file.m_stream, fileName, assetName);
            if (!sndCurveData)
                return AssetCreationResult::Failure();

            if (sndCurveData->knots.size() > SOUND_CURVE_MAX_KNOTS)
            {
                con::error("Failed to load SndCurve \"{}\": Too many knots ({})", assetName, sndCurveData->knots.size());
                return AssetCreationResult::Failure();
            }

            auto* sndCurve = m_memory.Alloc<SoundCurve>();
            sndCurve->name = m_memory.Dup(assetName.c_str());
            std::memset(sndCurve->pad06, 0, sizeof(sndCurve->pad06));
            std::memset(sndCurve->knots, 0, sizeof(sndCurve->knots));
            sndCurve->knotCount = static_cast<std::uint16_t>(sndCurveData->knots.size());
            for (auto i = 0u; i < sndCurveData->knots.size(); i++)
            {
                const auto& [x, y] = sndCurveData->knots[i];
                sndCurve->knots[i][0] = static_cast<float>(x);
                sndCurve->knots[i][1] = static_cast<float>(y);
            }

            return AssetCreationResult::Success(context.AddAsset<AssetSoundCurve>(assetName, sndCurve));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace sound_curve
{
    std::unique_ptr<AssetCreator<AssetSoundCurve>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<LoaderSoundCurve>(memory, searchPath);
    }
} // namespace sound_curve
