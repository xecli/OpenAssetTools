#include "TracerDumperIW5Xenon.h"

#include "Game/IW5/Tracer/TracerDumperIW5.h"
#include "Game/IW5Xenon/Weapon/PcStructuresIW5Xenon.h"

using namespace IW5Xenon;

namespace tracer
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetTracer::Type>& asset)
    {
        PcStructureConverter converter;
        tracer::DumperIW5::DumpTracer(context, asset.m_name, *converter.Convert(*asset.Asset()));
    }
} // namespace tracer
