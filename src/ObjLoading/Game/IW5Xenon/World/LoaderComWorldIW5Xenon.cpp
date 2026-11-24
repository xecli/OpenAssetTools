#include "LoaderComWorldIW5Xenon.h"

#include "WorldLoadIW5Xenon.h"

using namespace IW5Xenon;

namespace
{
    constexpr size_t PRIMARY_LIGHT_SIZE = 80u;

    void Vec3(const nlohmann::json& jLight, const char* name, std::uint8_t* p)
    {
        const auto& j = WorldMember(jLight, name);
        if (j.is_null())
            return;
        if (!j.is_array() || j.size() != 3u)
            throw WorldFileError(std::format("\"{}\" is not an array of three numbers", name));
        for (size_t i = 0u; i < 3u; i++)
        {
            float value;
            if (!WorldFloatFromJson(j[i], value))
                throw WorldFileError(std::format("\"{}\" is not an array of three numbers", name));
            WorldWriteBe32(p + i * 4u, std::bit_cast<std::uint32_t>(value));
        }
    }

    void Float(const nlohmann::json& jLight, const char* name, std::uint8_t* p)
    {
        WorldWriteBe32(p, std::bit_cast<std::uint32_t>(WorldFloat(jLight, name)));
    }

    class ComWorldLoader final : public AssetCreator<AssetComWorld>
    {
    public:
        ComWorldLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    COMWORLD_FOLDER,
                                    "comworld",
                                    "ComWorld",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        auto* world = Create(file.Json(), assetName);
                                        return AssetCreationResult::Success(context.AddAsset<AssetComWorld>(assetName, world));
                                    });
        }

    private:
        ComWorld* Create(const nlohmann::json& j, const std::string& assetName) const
        {
            auto* world = m_memory.Alloc<ComWorld>();
            world->name = m_memory.Dup(assetName.c_str());
            world->inUse = WorldNumber<std::uint32_t>(j, "isInUse");
            WorldWriteBe32(world->source + 4u, world->inUse);

            const auto& jLights = WorldArray(j, "primaryLights");
            if (jLights.is_null())
                return world;

            world->primaryLightCount = static_cast<std::uint32_t>(jLights.size());
            WorldWriteBe32(world->source + 8u, world->primaryLightCount);
            world->primaryLights = m_memory.Alloc<PrimaryLight>(jLights.empty() ? 1u : jLights.size());
            for (size_t i = 0u; i < jLights.size(); i++)
            {
                const auto& jLight = jLights[i];
                if (!jLight.is_object())
                    throw WorldFileError("a primary light is not an object");
                auto& light = world->primaryLights[i];
                auto* s = light.source;
                s[0] = WorldNumber<std::uint8_t>(jLight, "type");
                s[1] = WorldNumber<std::uint8_t>(jLight, "canUseShadowMap");
                s[2] = WorldNumber<std::uint8_t>(jLight, "exponent");
                s[3] = WorldNumber<std::uint8_t>(jLight, "unused");
                Vec3(jLight, "color", s + 4u);
                Vec3(jLight, "dir", s + 16u);
                Vec3(jLight, "up", s + 28u);
                Vec3(jLight, "origin", s + 40u);
                Float(jLight, "radius", s + 52u);
                Float(jLight, "cosHalfFovOuter", s + 56u);
                Float(jLight, "cosHalfFovInner", s + 60u);
                Float(jLight, "cosHalfFovExpanded", s + 64u);
                Float(jLight, "rotationLimit", s + 68u);
                Float(jLight, "translationLimit", s + 72u);
                light.definitionName = WorldString(m_memory, jLight, "defName");
            }
            static_assert(sizeof(PrimaryLight::source) == PRIMARY_LIGHT_SIZE);
            return world;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace com_world
{
    std::unique_ptr<AssetCreator<AssetComWorld>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<ComWorldLoader>(memory, searchPath);
    }
} // namespace com_world
