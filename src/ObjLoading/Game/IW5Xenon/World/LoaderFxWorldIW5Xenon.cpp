#include "LoaderFxWorldIW5Xenon.h"

#include "Game/IW5Xenon/World/FxWorldFileIW5Xenon.h"
#include "WorldLoadIW5Xenon.h"

#include <algorithm>

using namespace IW5Xenon;

namespace
{
    class FxWorldLoader final : public AssetCreator<AssetFxWorld>
    {
    public:
        FxWorldLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    FXWORLD_FOLDER,
                                    "fxworld",
                                    "FxWorld",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        auto* world = m_memory.Alloc<FxWorld>();
                                        world->name = m_memory.Dup(assetName.c_str());
                                        AssetRegistration<AssetFxWorld> registration(assetName, world);
                                        Create(file, *world, registration, context);
                                        return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
                                    });
        }

    private:
        void Create(WorldFile& file, FxWorld& world, GenericAssetRegistration& registration, AssetCreationContext& context) const
        {
            const auto& j = file.Json();
            auto& glassSys = world.source.glassSys;
            VisitFxWorldU32Members(glassSys,
                                   [&j](const char* name, auto& field)
                                   {
                                       field.Set(static_cast<decltype(field.Get())>(WorldNumber<std::uint32_t>(j, name)));
                                   });
            glassSys.needToCompactData = WorldNumber<std::uint8_t>(j, "needToCompactData");
            glassSys.initCount = WorldNumber<std::uint8_t>(j, "initCount");
            if (!WorldMember(j, "pad").is_null())
                WorldRecord(j, "pad", glassSys.pad66, 2u);
            glassSys.effectChanceAccum.Set(WorldFloat(j, "effectChanceAccum"));
            glassSys.lastPieceDeletionTime.Set(WorldNumber<std::int32_t>(j, "lastPieceDeletionTime"));

            const auto& jDefs = WorldArray(j, "definitions");
            if (!jDefs.is_null())
            {
                world.definitionCount = static_cast<std::uint32_t>(jDefs.size());
                world.definitions = m_memory.Alloc<GlassDefinition>(jDefs.empty() ? 1u : jDefs.size());
                for (size_t i = 0u; i < jDefs.size(); i++)
                {
                    auto& def = world.definitions[i];
                    WorldRecord(jDefs[i], "record", StoredBytes(def.source), FXWORLD_GLASS_DEF_SIZE);
                    def.source.material.Set(0u);
                    def.source.materialShattered.Set(0u);
                    def.source.physPreset.Set(0u);
                    // In the order the game loads them.
                    def.physics = WorldDependency<AssetPhysPreset>(context, registration, WorldMember(jDefs[i], "physPreset"), "physics preset");
                    def.material = WorldDependency<AssetMaterial>(context, registration, WorldMember(jDefs[i], "material"), "material");
                    def.shatteredMaterial = WorldDependency<AssetMaterial>(context, registration, WorldMember(jDefs[i], "shatteredMaterial"), "material");
                }
            }
            else
                world.definitionCount = WorldNumber<std::uint32_t>(j, "defCount");
            glassSys.defCount.Set(world.definitionCount);

            // Runtime buffers hold no data: only their presence and size are written.
            const auto runtimeSizes = GetFxWorldRuntimeSizes(glassSys);
            const auto& jAbsent = WorldArray(j, "absentRuntime");
            for (size_t i = 0u; i < FXWORLD_RUNTIME_COUNT; i++)
            {
                const auto absent = jAbsent.is_array() && std::ranges::find(jAbsent, nlohmann::json(FXWORLD_RUNTIME_NAMES[i])) != jAbsent.end();
                if (absent || !runtimeSizes[i])
                    continue;
                if (runtimeSizes[i] > 0x7FFFFFFFu)
                    throw WorldFileError(std::format("runtime buffer {} is too large", FXWORLD_RUNTIME_NAMES[i]));
                world.runtime[i].size = static_cast<size_t>(runtimeSizes[i]);
                world.runtime[i].data = m_memory.Alloc<std::uint8_t>(world.runtime[i].size);
            }

            const auto initialSizes = GetFxWorldInitialSizes(glassSys);
            for (size_t i = 0u; i < FXWORLD_INITIAL_COUNT; i++)
            {
                const auto& jRef = WorldMember(j, FXWORLD_INITIAL_NAMES[i]);
                if (jRef.is_null())
                    continue;
                world.initial[i].data = file.Copy(m_memory, jRef, world.initial[i].size, FXWORLD_INITIAL_NAMES[i]);
                if (world.initial[i].size != initialSizes[i])
                    throw WorldFileError(std::format("{} has {} bytes, the counts give {}", FXWORLD_INITIAL_NAMES[i], world.initial[i].size, initialSizes[i]));
                if (!world.initial[i].data)
                    world.initial[i].data = m_memory.Alloc<std::uint8_t>(1u);
            }
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace fx_world
{
    std::unique_ptr<AssetCreator<AssetFxWorld>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<FxWorldLoader>(memory, searchPath);
    }
} // namespace fx_world
