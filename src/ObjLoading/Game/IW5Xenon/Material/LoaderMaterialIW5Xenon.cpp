#include "LoaderMaterialIW5Xenon.h"

#include "Base64.h"
#include "Game/IW5/CommonIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Material/MaterialCommonIW5Xenon.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Material/MaterialCommon.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstring>
#include <format>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

using namespace nlohmann;
using namespace IW5Xenon;

// Reads the IW5 material JSON as the Xbox 360 material dumper writes it (see MaterialJsonDumperIW5Xenon.cpp for the
// fields the Xbox 360 adds).
namespace
{
    void PutBigEndian32(std::uint8_t* out, const std::uint32_t value)
    {
        for (auto i = 0u; i < 4u; i++)
            out[i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
    }

    class JsonLoader
    {
    public:
        JsonLoader(MemoryManager& memory, AssetCreationContext& context, AssetRegistration<AssetMaterial>& registration, const std::string& assetName)
            : m_memory(memory),
              m_context(context),
              m_registration(registration),
              m_asset_name(assetName)
        {
        }

        bool Load(const json& jRoot, Material& material) const
        {
            std::string type, game;
            unsigned version;
            jRoot.at("_type").get_to(type);
            jRoot.at("_version").get_to(version);
            if (type != "material" || version != 1u)
                return Error("did not find expected type material of version 1");
            jRoot.at("_game").get_to(game);
            if (game != "iw5xenon")
                return Error("\"_game\" did not have expected value iw5xenon");

            const auto jMaterial = jRoot.get<IW5::JsonMaterial>();

            std::uint8_t gameFlags = 0u;
            for (const auto gameFlag : jMaterial.gameFlags)
                gameFlags |= static_cast<std::uint8_t>(gameFlag);
            material.gameFlags = gameFlags;
            material.sortKey = static_cast<std::uint8_t>(jMaterial.sortKey);
            if (jMaterial.textureAtlas)
            {
                material.textureAtlasRowCount = jMaterial.textureAtlas->rows;
                material.textureAtlasColumnCount = jMaterial.textureAtlas->columns;
            }

            material.drawSurf = jRoot.value("drawSurf", static_cast<std::uint64_t>(0u));
            material.surfaceTypeBits = jMaterial.surfaceTypeBits;
            material.infoPadding = jRoot.value("infoPadding", 0u);

            if (jMaterial.stateBitsEntry.size() != material::IW5XENON_TECHNIQUE_COUNT)
                return Error(std::format("StateBitsEntry size is not {}", material::IW5XENON_TECHNIQUE_COUNT));
            for (auto i = 0u; i < material::IW5XENON_TECHNIQUE_COUNT; i++)
                material.stateBitsEntry[i] = static_cast<std::uint8_t>(jMaterial.stateBitsEntry[i]);

            material.stateFlags = static_cast<std::uint8_t>(jMaterial.stateFlags);
            const auto& jCameraRegion = jRoot.at("cameraRegion");
            if (jCameraRegion.is_number())
                material.cameraRegion = jCameraRegion.get<std::uint8_t>();
            else
            {
                const auto cameraRegion = material::GetCameraRegionByNameIW5Xenon(jCameraRegion.get<std::string>());
                if (!cameraRegion)
                    return Error(std::format("Unknown camera region \"{}\"", jCameraRegion.get<std::string>()));
                material.cameraRegion = *cameraRegion;
            }
            material.materialType = jRoot.value("materialType", static_cast<std::uint8_t>(0u));

            if (!jMaterial.techniqueSet.empty())
            {
                auto* techniqueSet = m_context.LoadDependency<AssetTechniqueSet>(jMaterial.techniqueSet);
                if (!techniqueSet)
                    return Error("Could not find technique set");
                m_registration.AddDependency(techniqueSet);
                material.techniqueSet = techniqueSet->Asset();
            }

            const auto& jTextures = jRoot.at("textures");
            if (!jMaterial.textures.empty())
            {
                material.textureCount = static_cast<std::uint8_t>(jMaterial.textures.size());
                material.textures = m_memory.Alloc<MaterialTextureDef>(jMaterial.textures.size());
                for (auto i = 0uz; i < jMaterial.textures.size(); i++)
                {
                    if (!CreateTexture(jMaterial.textures[i], jTextures[i], material.textures[i]))
                        return false;
                }
            }

            const auto& jConstants = jRoot.at("constants");
            if (!jConstants.empty())
            {
                material.constantCount = static_cast<std::uint8_t>(jConstants.size());
                material.constants = m_memory.Alloc<MaterialConstantDef>(jConstants.size());
                for (auto i = 0uz; i < jConstants.size(); i++)
                {
                    if (!CreateConstant(jConstants[i], material.constants[i]))
                        return false;
                }
            }

            const auto& jStateBits = jRoot.at("stateBits");
            if (!jMaterial.stateBits.empty())
            {
                material.stateBitsCount = static_cast<std::uint8_t>(jMaterial.stateBits.size());
                material.states = m_memory.Alloc<MaterialStateBits>(jMaterial.stateBits.size());
                for (auto i = 0uz; i < jMaterial.stateBits.size(); i++)
                {
                    auto& states = material.states[i];
                    if (jStateBits[i].contains("loadBits"))
                    {
                        states.loadBits[0] = jStateBits[i]["loadBits"].at(0).get<std::uint32_t>();
                        states.loadBits[1] = jStateBits[i]["loadBits"].at(1).get<std::uint32_t>();
                    }
                    else
                    {
                        std::string error;
                        if (!material::EncodeStateBitsIW5Xenon(jMaterial.stateBits[i], states.loadBits[0], states.loadBits[1], error)
                            || !material::ApplyInactiveStateBitsIW5Xenon(jStateBits[i], states.loadBits[0], states.loadBits[1], error))
                            return Error(error);
                    }
                }
            }

            if (jRoot.contains("subMaterials") && !jRoot["subMaterials"].empty())
            {
                const auto& jSubMaterials = jRoot["subMaterials"];
                material.subMaterialCount = static_cast<std::uint8_t>(jSubMaterials.size());
                material.subMaterialNames = m_memory.Alloc<const char*>(jSubMaterials.size());
                for (auto i = 0uz; i < jSubMaterials.size(); i++)
                    material.subMaterialNames[i] = m_memory.Dup(jSubMaterials[i].get<std::string>().c_str());
            }

            return TakeSharedTables(jRoot, material);
        }

    private:
        // A stock zone can keep one texture, constant or state bits table for two materials (each map's load zone holds
        // $defeatbackdrop with the tables of $victorybackdrop, while identical materials of map zones keep their own): the
        // dump names the material whose table a material shares, and the material takes that material's table.
        bool TakeSharedTables(const json& jRoot, Material& material) const
        {
            const auto take =
                [&]<typename T>(const char* key, T*& table, const std::uint8_t count, T* Material::* otherTable, std::uint8_t Material::* otherCount)
            {
                if (!jRoot.contains(key))
                    return true;
                const auto ownerName = jRoot.at(key).get<std::string>();
                auto* owner = m_context.LoadDependency<AssetMaterial>(ownerName);
                if (!owner || owner->Asset()->*otherCount != count)
                    return Error(std::format("the {} of material \"{}\" cannot be shared", key, ownerName));
                m_registration.AddDependency(owner);
                table = owner->Asset()->*otherTable;
                return true;
            };
            return take("texturesOf", material.textures, material.textureCount, &Material::textures, &Material::textureCount)
                   && take("constantsOf", material.constants, material.constantCount, &Material::constants, &Material::constantCount)
                   && take("stateBitsOf", material.states, material.stateBitsCount, &Material::states, &Material::stateBitsCount);
        }

        bool Error(const std::string& message) const
        {
            con::error("Cannot load material \"{}\": {}", m_asset_name, message);
            return false;
        }

        bool CreateTexture(const IW5::JsonTexture& jTexture, const json& jRaw, MaterialTextureDef& texture) const
        {
            if (jTexture.name)
            {
                if (jTexture.name->empty())
                    return Error("textureDef name cannot be empty");
                texture.nameHash = IW5::Common::R_HashString(jTexture.name->c_str());
                texture.nameStart = static_cast<std::uint8_t>(jTexture.name->front());
                texture.nameEnd = static_cast<std::uint8_t>(jTexture.name->back());
            }
            else
            {
                if (!jTexture.nameStart || !jTexture.nameEnd || !jTexture.nameHash)
                    return Error("textureDefs without name must have nameStart, nameEnd and nameHash");
                if (jTexture.nameStart->size() != 1u || jTexture.nameEnd->size() != 1u)
                    return Error("nameStart and nameEnd must be a string of exactly one character");
                texture.nameHash = *jTexture.nameHash;
                texture.nameStart = static_cast<std::uint8_t>(jTexture.nameStart->front());
                texture.nameEnd = static_cast<std::uint8_t>(jTexture.nameEnd->front());
            }

            texture.samplerState =
                jRaw.contains("samplerStateBits") ? jRaw["samplerStateBits"].get<std::uint8_t>() : material::EncodeSamplerStateIW5Xenon(jTexture.samplerState);
            texture.semantic = jRaw.contains("semanticValue") ? jRaw["semanticValue"].get<std::uint8_t>() : static_cast<std::uint8_t>(jTexture.semantic);

            const auto isWater = texture.semantic == material::IW5XENON_TEXTURE_SEMANTIC_WATER;
            Image* image = nullptr;
            if (!jTexture.image.empty())
            {
                // The game fills the image of a water texture at run time; without a file of its own it is created as the
                // game's linker writes it.
                auto* imageAsset = static_cast<XAssetInfo<Image>*>(m_context.LoadDependencyGeneric(ASSET_TYPE_IMAGE, jTexture.image, !isWater));
                if (!imageAsset && isWater)
                {
                    auto record = image::iw5xenon::CreateWaterImageRecord();
                    if (jRaw.contains("waterImageRecord") && !UnhexRecord(jRaw["waterImageRecord"], record))
                        return Error("waterImageRecord is not 112 bytes of hex digits");
                    imageAsset = CreateWaterImage(jTexture.image, record);
                }
                if (!imageAsset)
                    return Error(std::format("Could not find textureDef image: {}", jTexture.image));
                m_registration.AddDependency(imageAsset);
                image = imageAsset->Asset();
            }

            if (jRaw.contains("water") != isWater)
                return Error(isWater ? "TextureDefs with semantic waterMap must define water params"
                                     : "Only textureDefs with semantic waterMap can define water params");

            if (isWater && jRaw.contains("waterOf"))
                return TakeSharedWater(jRaw["waterOf"].get<std::string>(), texture);

            if (isWater)
            {
                auto* water = m_memory.Alloc<Water>();
                water->image = image;
                if (!CreateWater(jRaw["water"], *water))
                    return false;
                texture.u.water = water;
            }
            else
                texture.u.image = image;

            return true;
        }

        static bool UnhexRecord(const json& jHex, std::array<std::uint8_t, image::iw5xenon::GFX_IMAGE_RECORD_SIZE>& record)
        {
            if (!jHex.is_string() || jHex.get_ref<const std::string&>().size() != record.size() * 2u)
                return false;
            const auto& hex = jHex.get_ref<const std::string&>();
            for (size_t i = 0u; i < record.size(); i++)
            {
                unsigned value = 0u;
                const auto* begin = hex.data() + i * 2u;
                if (std::from_chars(begin, begin + 2, value, 16).ptr != begin + 2)
                    return false;
                record[i] = static_cast<std::uint8_t>(value);
            }
            return true;
        }

        // The image of a water texture without a file of its own, from the record the game's linker writes for water or
        // the one the material names.
        XAssetInfo<Image>* CreateWaterImage(const std::string& name, const std::array<std::uint8_t, image::iw5xenon::GFX_IMAGE_RECORD_SIZE>& record) const
        {
            auto* image = m_memory.Alloc<Image>();
            std::memset(image, 0, sizeof(*image));
            image->name = m_memory.Dup(name.c_str());
            std::memcpy(image->opaque00To38, record.data(), sizeof(image->opaque00To38));
            image->selectorBytePlus39 = record[0x39u];
            std::memcpy(image->opaque3ATo3B, &record[0x3Au], sizeof(image->opaque3ATo3B));
            image->byteCountPlus3C = static_cast<std::uint32_t>(record[0x3Cu]) << 24u | static_cast<std::uint32_t>(record[0x3Du]) << 16u
                                     | static_cast<std::uint32_t>(record[0x3Eu]) << 8u | record[0x3Fu];
            std::memcpy(image->opaque40To47, &record[0x40u], sizeof(image->opaque40To47));
            std::memcpy(image->opaque4CTo6B, &record[0x4Cu], sizeof(image->opaque4CTo6B));
            // The zone reserves the pixels in its runtime block; they are not stored.
            image->pixels = m_memory.Alloc<std::uint8_t>(image->byteCountPlus3C);
            return m_context.AddAsset<AssetImage>(name, image);
        }

        // A stock zone can keep one water record for the water textures of two materials: the dump names the material
        // whose water texture holds it, and the texture takes that record.
        bool TakeSharedWater(const std::string& ownerName, MaterialTextureDef& texture) const
        {
            auto* owner = m_context.LoadDependency<AssetMaterial>(ownerName);
            if (owner)
            {
                const auto* ownerMaterial = owner->Asset();
                for (auto i = 0u; ownerMaterial->textures && i < ownerMaterial->textureCount; i++)
                {
                    const auto& ownerTexture = ownerMaterial->textures[i];
                    if (ownerTexture.semantic == material::IW5XENON_TEXTURE_SEMANTIC_WATER && ownerTexture.u.water)
                    {
                        m_registration.AddDependency(owner);
                        texture.u.water = ownerTexture.u.water;
                        return true;
                    }
                }
            }
            return Error(std::format("the water of material \"{}\" cannot be shared", ownerName));
        }

        bool DecodeFloats(const std::string& base64Text, const size_t count, std::vector<float>& values) const
        {
            values.resize(count);
            if (count == 0u)
                return true;
            const auto size = base64::DecodeBase64(base64Text.data(), base64Text.size(), values.data(), count * sizeof(float));
            if (size != count * sizeof(float))
                return Error(std::format("Water data size {} does not match expected {}", size, count * sizeof(float)));
            return true;
        }

        std::uint8_t* BigEndianArray(const float* values, const size_t count, const size_t stride) const
        {
            auto* bytes = m_memory.Alloc<std::uint8_t>(count * 4u);
            for (auto i = 0uz; i < count; i++)
                PutBigEndian32(bytes + i * 4u, std::bit_cast<std::uint32_t>(values[i * stride]));
            return bytes;
        }

        bool CreateWater(const json& jWater, Water& water) const
        {
            water.floatTime = jWater.at("floatTime").get<float>();
            const auto m = jWater.at("m").get<int>();
            const auto n = jWater.at("n").get<int>();
            if (m < 0 || n < 0)
                return Error("Water m and n cannot be negative");
            water.M = static_cast<std::uint32_t>(m);
            water.N = static_cast<std::uint32_t>(n);
            const auto count = static_cast<size_t>(m) * static_cast<size_t>(n);

            // An empty h0 or wTerm stands for an absent array.
            const auto h0 = jWater.at("h0").get<std::string>();
            if (!h0.empty())
            {
                std::vector<float> values;
                if (!DecodeFloats(h0, count * 2u, values))
                    return false;
                water.H0X = BigEndianArray(values.data(), count, 2u);
                water.H0Y = BigEndianArray(values.data() + 1, count, 2u);
            }
            const auto wTerm = jWater.at("wTerm").get<std::string>();
            if (!wTerm.empty())
            {
                std::vector<float> values;
                if (!DecodeFloats(wTerm, count, values))
                    return false;
                water.wTerm = BigEndianArray(values.data(), count, 1u);
            }

            water.Lx = jWater.at("lx").get<float>();
            water.Lz = jWater.at("lz").get<float>();
            water.gravity = jWater.at("gravity").get<float>();
            water.windvel = jWater.at("windvel").get<float>();
            water.winddir[0] = jWater.at("winddir").at(0).get<float>();
            water.winddir[1] = jWater.at("winddir").at(1).get<float>();
            water.amplitude = jWater.at("amplitude").get<float>();
            for (auto i = 0u; i < 4u; i++)
                water.codeConstant[i] = jWater.at("codeConstant").at(i).get<float>();

            return true;
        }

        bool CreateConstant(const json& jConstant, MaterialConstantDef& constant) const
        {
            constexpr auto NAME_SIZE = 12u;
            std::memset(&constant, 0, sizeof(constant));

            std::string name;
            if (jConstant.contains("name"))
            {
                name = jConstant["name"].get<std::string>();
                constant.nameHash = IW5::Common::R_HashString(name.c_str());
            }
            else
            {
                if (!jConstant.contains("nameFragment") || !jConstant.contains("nameHash"))
                    return Error("constantDefs without name must have nameFragment and nameHash");
                name = jConstant["nameFragment"].get<std::string>();
                constant.nameHash = jConstant["nameHash"].get<std::uint32_t>();
            }
            static_assert(sizeof(constant.name) == NAME_SIZE);
            std::memcpy(constant.name, name.data(), std::min<size_t>(name.size(), NAME_SIZE));
            if (jConstant.contains("nameBytes"))
            {
                const auto& jNameBytes = jConstant["nameBytes"];
                if (jNameBytes.size() != NAME_SIZE)
                    return Error("constantDef nameBytes must hold 12 values");
                for (auto i = 0u; i < NAME_SIZE; i++)
                    constant.name[i] = static_cast<char>(jNameBytes[i].get<std::uint8_t>());
            }

            const auto& jLiteral = jConstant.contains("literalBits") ? jConstant["literalBits"] : jConstant.at("literal");
            if (jLiteral.size() != 4u)
                return Error("constantDef literal must be array of size 4");
            for (auto i = 0u; i < 4u; i++)
            {
                const auto word = jConstant.contains("literalBits") ? jLiteral[i].get<std::uint32_t>() : std::bit_cast<std::uint32_t>(jLiteral[i].get<float>());
                // Copy the bits, so a literal that is not a number is kept exactly.
                std::memcpy(&constant.literal[i], &word, sizeof(word));
            }

            return true;
        }

        MemoryManager& m_memory;
        AssetCreationContext& m_context;
        AssetRegistration<AssetMaterial>& m_registration;
        const std::string& m_asset_name;
    };

    class MaterialLoader final : public AssetCreator<AssetMaterial>
    {
    public:
        MaterialLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(material::GetFileNameForAssetName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* material = m_memory.Alloc<Material>();
            std::memset(material, 0, sizeof(*material));
            material->name = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetMaterial> registration(assetName, material);

            try
            {
                const auto jRoot = json::parse(*file.m_stream);
                const JsonLoader loader(m_memory, context, registration, assetName);
                if (!loader.Load(jRoot, *material))
                {
                    con::error("Failed to load material \"{}\"", assetName);
                    return AssetCreationResult::Failure();
                }
            }
            catch (const json::exception& e)
            {
                con::error("Failed to parse json of material \"{}\": {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace material
{
    std::unique_ptr<AssetCreator<AssetMaterial>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<MaterialLoader>(memory, searchPath);
    }
} // namespace material
