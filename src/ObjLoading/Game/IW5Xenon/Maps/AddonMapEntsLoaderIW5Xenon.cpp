#include "AddonMapEntsLoaderIW5Xenon.h"

#include "Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h"
#include "Game/IW5Xenon/World/ClipCollisionLoaderIW5Xenon.h"
#include "Game/IW5Xenon/World/WorldLoadIW5Xenon.h"
#include "Utils/Logging/Log.h"

using namespace IW5Xenon;

namespace
{
    // Offset of leafbrushNodesCount in the ClipInfo record

    // The collision of addon entities without brushes: an empty ClipInfo with its one leaf brush node, which every
    // stock addon map entities asset without brushes holds (no planes, brushes, triggers or submodels).
    ClipInfo* CreateEmptyCollision(MemoryManager& memory)
    {
        auto* info = memory.Alloc<ClipInfo>();
        info->leafbrushNodesCount = 1u;
        info->source.leafbrushNodesCount.Set(1u);
        info->leafbrushNodes = memory.Alloc<ClipMapLeafBrushNode>();
        return info;
    }

    // An addon map entities asset is created from its entity string, the file the dumper writes under the asset's name
    // (maps/<map>.mapents), as the map entities loaders of the other games do, with the collision of entities without
    // brushes.
    class AddonMapEntsLoader final : public AssetCreator<AssetAddonMapEnts>
    {
    public:
        AddonMapEntsLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(assetName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* addonMapEnts = m_memory.Alloc<AddonMapEnts>();
            addonMapEnts->name = m_memory.Dup(assetName.c_str());
            addonMapEnts->numEntityChars = static_cast<std::int32_t>(file.m_length + 1);

            auto* entityString = m_memory.Alloc<char>(static_cast<size_t>(file.m_length + 1));
            file.m_stream->read(entityString, file.m_length);
            if (file.m_stream->gcount() != file.m_length)
            {
                con::error("Failed to read the entity string of addon map entities \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }
            entityString[static_cast<size_t>(file.m_length)] = '\0';
            addonMapEnts->entityString = entityString;

            // The brush collision, when the entities have brushes, is in addonmapents/<name>.json; without that file the
            // entities get the collision of entities without brushes.
            try
            {
                auto collision = WorldFile::Open(m_search_path, ADDON_COLLISION_FOLDER, assetName, "addonmapents");
                if (collision)
                    LoadCollision(*collision, *addonMapEnts, context);
                else
                    addonMapEnts->info = CreateEmptyCollision(m_memory);
            }
            catch (const WorldFileError& e)
            {
                con::error("Addon map entities \"{}\": {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset<AssetAddonMapEnts>(assetName, addonMapEnts));
        }

    private:
        void LoadCollision(WorldFile& file, AddonMapEnts& addonMapEnts, AssetCreationContext& context) const
        {
            const auto& j = file.Json();
            LoadMapTriggers(WorldMember(j, "trigger"), addonMapEnts.trigger, file, m_memory);
            ClipCollisionLoader collision(m_memory, file, context);
            collision.Load(j, nullptr);
            addonMapEnts.info = collision.Info(WorldNumber<std::int64_t>(j, "info", -1));
            addonMapEnts.numSubModels = WorldNumber<std::uint32_t>(j, "numSubModels");
            if (const auto& jModels = WorldMember(j, "cmodels"); !jModels.is_null())
            {
                const auto records = file.Get(WorldMember(jModels, "records"), "the submodels", CLIPMAP_MODEL_WIRE_SIZE);
                const auto infos = file.Get(WorldMember(jModels, "infos"), "the submodel ClipInfos", 4u);
                const auto count = addonMapEnts.numSubModels;
                if (records.second / CLIPMAP_MODEL_WIRE_SIZE != count || infos.second / 4u != count)
                    throw WorldFileError("the submodels do not have numSubModels records and ClipInfos");
                addonMapEnts.cmodels = m_memory.Alloc<ClipMapModel>(count ? count : 1u);
                for (size_t i = 0u; i < count; i++)
                {
                    auto& model = addonMapEnts.cmodels[i];
                    std::memcpy(StoredBytes(model.source), records.first + i * CLIPMAP_MODEL_WIRE_SIZE, CLIPMAP_MODEL_WIRE_SIZE);
                    WorldZeroWords(StoredBytes(model.source), CLIP_MODEL_POINTER_WORDS);
                    model.info = collision.Info(WorldIndexAt(infos.first, i));
                }
            }
            if (const auto& jBrushModels = WorldMember(j, "models"); !jBrushModels.is_null())
            {
                size_t size;
                addonMapEnts.models = file.Copy(m_memory, jBrushModels, size, "the brush models", GFX_BRUSH_MODEL_WIRE_SIZE);
                if (size != static_cast<size_t>(addonMapEnts.numSubModels) * GFX_BRUSH_MODEL_WIRE_SIZE)
                    throw WorldFileError("the brush models do not have numSubModels records");
                if (!addonMapEnts.models)
                    addonMapEnts.models = m_memory.Alloc<std::uint8_t>(1u);
            }
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace addon_map_ents
{
    std::unique_ptr<AssetCreator<AssetAddonMapEnts>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<AddonMapEntsLoader>(memory, searchPath);
    }
} // namespace addon_map_ents
