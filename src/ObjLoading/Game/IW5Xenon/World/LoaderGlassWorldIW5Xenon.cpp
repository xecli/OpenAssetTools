#include "LoaderGlassWorldIW5Xenon.h"

#include "WorldLoadIW5Xenon.h"

using namespace IW5Xenon;

namespace
{
    class GlassWorldLoader final : public AssetCreator<AssetGlassWorld>
    {
    public:
        GlassWorldLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    GLASSWORLD_FOLDER,
                                    "glassworld",
                                    "GlassWorld",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        auto* world = m_memory.Alloc<GlassWorld>();
                                        world->name = m_memory.Dup(assetName.c_str());
                                        const auto& jData = WorldMember(file.Json(), "glassData");
                                        if (!jData.is_null())
                                            world->g_glassData = CreateData(jData);
                                        return AssetCreationResult::Success(context.AddAsset<AssetGlassWorld>(assetName, world));
                                    });
        }

    private:
        GlassData* CreateData(const nlohmann::json& jData) const
        {
            if (!jData.is_object())
                throw WorldFileError("\"glassData\" is not an object");
            auto* data = m_memory.Alloc<GlassData>();
            auto& record = data->source;
            data->damageToWeaken = WorldNumber<std::uint16_t>(jData, "damageToWeaken");
            data->damageToDestroy = WorldNumber<std::uint16_t>(jData, "damageToDestroy");
            record.damageToWeaken.Set(data->damageToWeaken);
            record.damageToDestroy.Set(data->damageToDestroy);
            if (!WorldMember(jData, "pad").is_null())
                WorldRecord(jData, "pad", record.pad14, sizeof(record.pad14));

            const auto& jPieces = WorldArray(jData, "pieces");
            if (!jPieces.is_null())
            {
                data->pieceCount = static_cast<std::uint32_t>(jPieces.size());
                data->glassPieces = m_memory.Alloc<GlassPiece>(jPieces.empty() ? 1u : jPieces.size());
                for (size_t i = 0u; i < jPieces.size(); i++)
                {
                    const auto& jPiece = jPieces[i];
                    auto& piece = data->glassPieces[i];
                    piece.damageTaken = WorldNumber<std::uint16_t>(jPiece, "damageTaken");
                    piece.collapseTime = WorldNumber<std::uint16_t>(jPiece, "collapseTime");
                    piece.lastStateChangeTime = WorldNumber<std::int32_t>(jPiece, "lastStateChangeTime");
                    piece.impactDir = WorldNumber<std::uint8_t>(jPiece, "impactDir");
                    const auto& jPos = WorldMember(jPiece, "impactPos");
                    if (!jPos.is_null())
                    {
                        if (!jPos.is_array() || jPos.size() != 2u || !jPos[0].is_number_unsigned() || !jPos[1].is_number_unsigned())
                            throw WorldFileError("\"impactPos\" is not two bytes");
                        piece.impactPos[0] = static_cast<std::uint8_t>(jPos[0].get<unsigned>());
                        piece.impactPos[1] = static_cast<std::uint8_t>(jPos[1].get<unsigned>());
                    }
                    auto& pieceRecord = piece.source;
                    pieceRecord.damageTaken.Set(piece.damageTaken);
                    pieceRecord.collapseTime.Set(piece.collapseTime);
                    pieceRecord.lastStateChangeTime.Set(piece.lastStateChangeTime);
                    pieceRecord.impactDir = piece.impactDir;
                    pieceRecord.impactPos[0] = piece.impactPos[0];
                    pieceRecord.impactPos[1] = piece.impactPos[1];
                    pieceRecord.pad0B = WorldNumber<std::uint8_t>(jPiece, "pad");
                }
            }
            else
                data->pieceCount = WorldNumber<std::uint32_t>(jData, "pieceCount");
            record.pieceCount.Set(data->pieceCount);

            const auto& jNames = WorldArray(jData, "names");
            if (!jNames.is_null())
            {
                data->glassNameCount = static_cast<std::uint32_t>(jNames.size());
                data->glassNames = m_memory.Alloc<GlassName>(jNames.empty() ? 1u : jNames.size());
                for (size_t i = 0u; i < jNames.size(); i++)
                {
                    const auto& jName = jNames[i];
                    auto& name = data->glassNames[i];
                    name.nameStr = WorldString(m_memory, jName, "name");
                    name.name = WorldNumber<std::uint16_t>(jName, "scriptName");
                    const auto& jIndices = WorldArray(jName, "pieceIndices");
                    if (!jIndices.is_null())
                    {
                        if (jIndices.size() > 0xFFFFu)
                            throw WorldFileError("a glass name has more than 65535 pieces");
                        name.pieceCount = static_cast<std::uint16_t>(jIndices.size());
                        name.pieceIndices = m_memory.Alloc<std::uint16_t>(jIndices.empty() ? 1u : jIndices.size());
                        for (size_t k = 0u; k < jIndices.size(); k++)
                        {
                            if (!jIndices[k].is_number_unsigned() || jIndices[k].get<std::uint64_t>() > 0xFFFFu)
                                throw WorldFileError("a glass piece index is not a 16-bit number");
                            name.pieceIndices[k] = jIndices[k].get<std::uint16_t>();
                        }
                    }
                    else
                        name.pieceCount = WorldNumber<std::uint16_t>(jName, "pieceCount");
                    name.source.name.Set(name.name);
                    name.source.pieceCount.Set(name.pieceCount);
                }
            }
            else
                data->glassNameCount = WorldNumber<std::uint32_t>(jData, "nameCount");
            record.glassNameCount.Set(data->glassNameCount);
            return data;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace glass_world
{
    std::unique_ptr<AssetCreator<AssetGlassWorld>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<GlassWorldLoader>(memory, searchPath);
    }
} // namespace glass_world
