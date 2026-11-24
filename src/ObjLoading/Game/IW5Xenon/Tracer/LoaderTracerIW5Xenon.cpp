#include "LoaderTracerIW5Xenon.h"

#include "Game/IW5/ObjConstantsIW5.h"
#include "Game/IW5/Tracer/TracerFields.h"
#include "Game/IW5Xenon/InfoString/InfoStringLoaderIW5Xenon.h"
#include "Game/IW5Xenon/InfoString/InfoStringToStructConverterIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/ScalarFieldsIW5Xenon.h"
#include "Tracer/TracerCommon.h"
#include "Utils/Logging/Log.h"

#include <cassert>
#include <cstring>
#include <type_traits>

using namespace IW5Xenon;

namespace
{
    class InfoStringToTracerConverter final : public InfoStringToStructConverter
    {
    public:
        InfoStringToTracerConverter(const InfoString& infoString,
                                    IW5::TracerDef& tracer,
                                    ZoneScriptStrings& zoneScriptStrings,
                                    MemoryManager& memory,
                                    AssetCreationContext& context,
                                    GenericAssetRegistration& registration)
            : InfoStringToStructConverter(
                  infoString, &tracer, zoneScriptStrings, memory, context, registration, IW5::tracer_fields, std::extent_v<decltype(IW5::tracer_fields)>)
        {
        }

    protected:
        bool ConvertExtensionField(const IW5::cspField_t& field, const std::string& value) override
        {
            assert(false);
            return false;
        }
    };

    // The Xbox 360 TracerDef has the IW5 fields; the tracer is read with the IW5 field table.
    InfoStringAssetCreator CreateTracer(MemoryManager& memory, Zone& zone)
    {
        return [&memory, &zone](const std::string& assetName, const InfoString& infoString, AssetCreationContext& context)
        {
            auto* tracer = memory.Alloc<TracerDef>();
            std::memset(tracer->source.data(), 0, tracer->source.size());
            tracer->name = memory.Dup(assetName.c_str());

            AssetRegistration<AssetTracer> registration(assetName, tracer);

            IW5::TracerDef pcTracer{};
            InfoStringToTracerConverter converter(infoString, pcTracer, zone.m_script_strings, memory, context, registration);
            if (!converter.Convert())
            {
                con::error("Failed to parse tracer: \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            tracer->material = ToXenon<Material>(pcTracer.material);
            tracer->drawInterval = static_cast<std::uint32_t>(pcTracer.drawInterval);
            tracer->speed = pcTracer.speed;
            tracer->beamLength = pcTracer.beamLength;
            tracer->beamWidth = pcTracer.beamWidth;
            tracer->screwRadius = pcTracer.screwRadius;
            tracer->screwDist = pcTracer.screwDist;
            static_assert(sizeof(tracer->colors) == sizeof(pcTracer.colors));
            std::memcpy(tracer->colors, pcTracer.colors, sizeof(tracer->colors));
            scalar_fields::WriteScalars(pcTracer, tracer->source.data());

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        };
    }
} // namespace

namespace tracer
{
    std::unique_ptr<AssetCreator<AssetTracer>> CreateRawLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<RawInfoStringLoader<AssetTracer>>(
            searchPath, GetFileNameForAssetName, IW5::INFO_STRING_PREFIX_TRACER, CreateTracer(memory, zone));
    }

    std::unique_ptr<AssetCreator<AssetTracer>> CreateGdtLoaderIW5Xenon(MemoryManager& memory, IGdtQueryable& gdt, Zone& zone)
    {
        return std::make_unique<GdtInfoStringLoader<AssetTracer>>(gdt, IW5::GDF_FILENAME_TRACER, CreateTracer(memory, zone));
    }
} // namespace tracer
