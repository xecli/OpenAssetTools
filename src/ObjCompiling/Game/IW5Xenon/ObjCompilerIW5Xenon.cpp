#include "ObjCompilerIW5Xenon.h"

#include "Game/IW5Xenon/Font/FontCompilerIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Techset/TechniqueCompilerIW5Xenon.h"
#include "Game/IW5Xenon/Techset/TechsetCompilerIW5Xenon.h"

using namespace IW5Xenon;

namespace
{
    // The Xbox 360 build has no vertex shader or vertex declaration assets: both are part of the technique, so the
    // technique compiler reads them. Shaders are precompiled Xenon microcode and are not compiled from HLSL. Images are
    // stored in the fastfiles or the imagefile paks; there are no IWD archives to post-process.
    void ConfigureCompilers(AssetCreatorCollection& collection, Zone& zone, ISearchPath& searchPath)
    {
        auto& memory = zone.Memory();

        collection.AddAssetCreator(font::CreateCompilerIW5Xenon(memory, searchPath));
        collection.AddAssetCreator(techset::CreateTechsetCompilerIW5Xenon(memory, searchPath));

        collection.AddSubAssetCreator(techset::CreateTechniqueCompilerIW5Xenon(memory, searchPath));
    }
} // namespace

void ObjCompiler::ConfigureCreatorCollection(AssetCreatorCollection& collection,
                                             Zone& zone,
                                             const ZoneDefinitionContext& zoneDefinition,
                                             ISearchPath& searchPath,
                                             IGdtQueryable& gdt,
                                             ZoneAssetCreationStateContainer& zoneStates,
                                             IOutputPath& outDir,
                                             IOutputPath& cacheDir) const
{
    ConfigureCompilers(collection, zone, searchPath);
}
