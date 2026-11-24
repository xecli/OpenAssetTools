#include "SndCurveDumperIW5Xenon.h"

#include "Sound/SndCurveDumper.h"
#include "Sound/SoundCurveCommon.h"

#include <algorithm>

using namespace IW5Xenon;

namespace
{
    // Decimals of each knot value: enough for the curve file to give back every float of the stored curve (the loader
    // reads them as doubles), so a curve links again exactly.
    constexpr size_t KNOT_PRECISION = 12u;
} // namespace

namespace sound_curve
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetSoundCurve::Type>& asset)
    {
        const auto* sndCurve = asset.Asset();

        const auto assetFile = context.OpenAssetFile(GetFileNameForAssetName(asset.m_name));

        if (!assetFile)
            return;

        SndCurveDumper dumper(*assetFile, KNOT_PRECISION);

        const auto knotCount = std::min<size_t>(sndCurve->knotCount, SOUND_CURVE_MAX_KNOTS);
        dumper.Init(knotCount);

        for (auto i = 0u; i < knotCount; i++)
            dumper.WriteKnot(sndCurve->knots[i][0], sndCurve->knots[i][1]);
    }
} // namespace sound_curve
