#include "MaterialJsonDumperIW5Xenon.h"

#include "Base64.h"
#include "Game/IW5/CommonIW5.h"
#include "Game/IW5Xenon/Material/MaterialCommonIW5Xenon.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Material/MaterialCommon.h"
#include "MaterialConstantZoneStateIW5Xenon.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <string>
#include <type_traits>
#include <vector>

using namespace nlohmann;
using namespace IW5Xenon;

// The material is written in the IW5 material JSON. The Xbox 360 record adds a material type and sub-material names,
// which are written as "materialType" and "subMaterials". A few values that the IW5 JSON cannot hold are written in
// extra fields, only when a material has them: "loadBits" for state bits that are not the decoded fields alone,
// "samplerStateBits" and "semanticValue" for sampler and semantic values without a name, "literalBits" for constants
// that are not finite numbers, "nameBytes" for constant names with bytes after their end, and "texturesOf",
// "constantsOf" and "stateBitsOf" naming the material whose table a material shares, "waterOf" naming the material
// whose water record a water texture shares, and "waterImageRecord" for the image of a water texture whose record is not
// the one the game's linker writes for water (its 112-byte record as hex; such an image has no file of its own).
namespace
{
    std::uint32_t Be32(const std::uint8_t* p)
    {
        return static_cast<std::uint32_t>(p[0]) << 24u | static_cast<std::uint32_t>(p[1]) << 16u | static_cast<std::uint32_t>(p[2]) << 8u | p[3];
    }

    const char* AssetName(const char* input)
    {
        if (input && input[0] == ',')
            return &input[1];
        return input;
    }

    // Water arrays are stored as big-endian floats; the JSON holds them as in the IW5 JSON: little-endian, H0 as
    // pairs of the real and imaginary part.
    std::string EncodeH0(const Water& water, const size_t count)
    {
        std::vector<float> values(count * 2u);
        for (auto i = 0uz; i < count; i++)
        {
            values[i * 2u] = std::bit_cast<float>(Be32(water.H0X + i * 4u));
            values[i * 2u + 1u] = std::bit_cast<float>(Be32(water.H0Y + i * 4u));
        }
        return base64::EncodeBase64(values.data(), values.size() * sizeof(float));
    }

    std::string EncodeFloats(const std::uint8_t* bigEndian, const size_t count)
    {
        std::vector<float> values(count);
        for (auto i = 0uz; i < count; i++)
            values[i] = std::bit_cast<float>(Be32(bigEndian + i * 4u));
        return base64::EncodeBase64(values.data(), values.size() * sizeof(float));
    }

    // The material of the zone written before this one whose table this material shares, if any (stock zones keep the
    // tables of a few materials once, $defeatbackdrop with those of $victorybackdrop).
    template<typename T> const char* SharedTableOwner(const Zone& zone, const Material& material, T* Material::* table)
    {
        if (!(material.*table))
            return nullptr;

        for (const auto* other : zone.m_pools.PoolAssets<AssetMaterial>())
        {
            if (other->Asset() == &material)
                return nullptr;
            if (other->Asset()->*table == material.*table)
                return other->Asset()->name;
        }
        return nullptr;
    }

    // The material of the zone written before this one whose water texture holds the same water record, if any (a stock
    // zone can keep one record for the water textures of two materials).
    const char* SharedWaterOwner(const Zone& zone, const Material& material, const Water* water)
    {
        for (const auto* other : zone.m_pools.PoolAssets<AssetMaterial>())
        {
            const auto* otherMaterial = other->Asset();
            if (otherMaterial == &material)
                return nullptr;
            for (auto i = 0u; otherMaterial->textures && i < otherMaterial->textureCount; i++)
            {
                const auto& texture = otherMaterial->textures[i];
                if (texture.semantic == material::IW5XENON_TEXTURE_SEMANTIC_WATER && texture.u.water == water)
                    return otherMaterial->name;
            }
        }
        return nullptr;
    }

    class JsonDumperImpl
    {
    public:
        JsonDumperImpl(std::ostream& stream, const MaterialConstantZoneState& constants)
            : m_stream(stream),
              m_constants(constants)
        {
        }

        void Dump(const Zone& zone, const Material& material) const
        {
            IW5::JsonMaterial jMaterial{};
            for (auto i = 0u; i < 8u; i++)
            {
                const auto flag = 1u << i;
                if (material.gameFlags & flag)
                    jMaterial.gameFlags.emplace_back(static_cast<IW5::MaterialGameFlags>(flag));
            }
            jMaterial.sortKey = material.sortKey;
            jMaterial.textureAtlas = IW5::JsonTextureAtlas{
                .rows = material.textureAtlasRowCount,
                .columns = material.textureAtlasColumnCount,
            };
            jMaterial.surfaceTypeBits = material.surfaceTypeBits;
            static_assert(std::extent_v<decltype(Material::stateBitsEntry)> == material::IW5XENON_TECHNIQUE_COUNT);
            for (auto i = 0u; i < material::IW5XENON_TECHNIQUE_COUNT; i++)
                jMaterial.stateBitsEntry.emplace_back(static_cast<std::int8_t>(material.stateBitsEntry[i]));
            jMaterial.stateFlags = material.stateFlags;
            if (material.techniqueSet && material.techniqueSet->name)
                jMaterial.techniqueSet = AssetName(material.techniqueSet->name);

            json jTextures = json::array();
            for (auto i = 0u; material.textures && i < material.textureCount; i++)
                jTextures.emplace_back(CreateJsonTexture(zone, material, material.textures[i]));

            json jConstants = json::array();
            for (auto i = 0u; material.constants && i < material.constantCount; i++)
                jConstants.emplace_back(CreateJsonConstant(material.constants[i]));

            json jStateBits = json::array();
            for (auto i = 0u; material.states && i < material.stateBitsCount; i++)
                jStateBits.emplace_back(CreateJsonStateBits(material.states[i]));

            json jRoot = jMaterial;
            jRoot["textures"] = std::move(jTextures);
            jRoot["constants"] = std::move(jConstants);
            jRoot["stateBits"] = std::move(jStateBits);

            const auto cameraRegion = material.cameraRegion;
            if (const auto* cameraRegionName = material::GetCameraRegionNameIW5Xenon(cameraRegion))
                jRoot["cameraRegion"] = cameraRegionName;
            else
                jRoot["cameraRegion"] = cameraRegion;

            jRoot["materialType"] = material.materialType;
            if (material.subMaterialNames && material.subMaterialCount > 0u)
            {
                json jSubMaterials = json::array();
                for (auto i = 0u; i < material.subMaterialCount; i++)
                    jSubMaterials.emplace_back(material.subMaterialNames[i] ? material.subMaterialNames[i] : "");
                jRoot["subMaterials"] = std::move(jSubMaterials);
            }

            // The draw surface and the four bytes after the surface type bits are zero in every stock material.
            if (material.drawSurf)
                jRoot["drawSurf"] = material.drawSurf;
            if (material.infoPadding)
                jRoot["infoPadding"] = material.infoPadding;

            if (const auto* owner = SharedTableOwner(zone, material, &Material::textures))
                jRoot["texturesOf"] = AssetName(owner);
            if (const auto* owner = SharedTableOwner(zone, material, &Material::constants))
                jRoot["constantsOf"] = AssetName(owner);
            if (const auto* owner = SharedTableOwner(zone, material, &Material::states))
                jRoot["stateBitsOf"] = AssetName(owner);

            jRoot["$schema"] = "http://openassettools.dev/schema/material.v1.json";
            jRoot["_type"] = "material";
            jRoot["_version"] = 1;
            jRoot["_game"] = "iw5xenon";

            m_stream << std::setw(4) << jRoot << "\n";
        }

    private:
        json CreateJsonTexture(const Zone& zone, const Material& material, const MaterialTextureDef& texture) const
        {
            IW5::JsonTexture jTexture{};
            const auto nameStart = static_cast<char>(texture.nameStart);
            const auto nameEnd = static_cast<char>(texture.nameEnd);
            std::string name;
            if (m_constants.GetTextureDefName(texture.nameHash, name) && !name.empty() && name.front() == nameStart && name.back() == nameEnd)
                jTexture.name = name;
            else
            {
                jTexture.nameHash = texture.nameHash;
                jTexture.nameStart = std::string(1u, nameStart);
                jTexture.nameEnd = std::string(1u, nameEnd);
            }

            const auto samplerState = texture.samplerState;
            jTexture.semantic = static_cast<IW5::TextureSemantic>(texture.semantic);
            jTexture.samplerState = material::DecodeSamplerStateIW5Xenon(samplerState);

            const Water* water = nullptr;
            if (texture.semantic == material::IW5XENON_TEXTURE_SEMANTIC_WATER)
            {
                water = texture.u.water;
                if (water && water->image && water->image->name)
                    jTexture.image = AssetName(water->image->name);
            }
            else if (texture.u.image && texture.u.image->name)
                jTexture.image = AssetName(texture.u.image->name);

            json jResult = jTexture;
            if (water)
            {
                jResult["water"] = CreateJsonWater(*water);
                if (const auto* owner = SharedWaterOwner(zone, material, water))
                    jResult["waterOf"] = AssetName(owner);
                if (water->image)
                {
                    const auto record = WaterImageRecord(*water->image);
                    if (record != image::iw5xenon::CreateWaterImageRecord())
                    {
                        std::string hex;
                        for (const auto byte : record)
                            hex += std::format("{:02x}", byte);
                        jResult["waterImageRecord"] = hex;
                    }
                }
            }
            if (material::EncodeSamplerStateIW5Xenon(jTexture.samplerState) != samplerState
                || (samplerState & IW5::SAMPLER_FILTER_MASK) > IW5::TEXTURE_FILTER_ANISO4X
                || ((samplerState & IW5::SAMPLER_MIPMAP_MASK) >> IW5::SAMPLER_MIPMAP_SHIFT) >= IW5::SAMPLER_MIPMAP_ENUM_COUNT)
                jResult["samplerStateBits"] = samplerState;
            if (!material::IsNamedTextureSemanticIW5Xenon(texture.semantic))
                jResult["semanticValue"] = texture.semantic;
            return jResult;
        }

        // The record of a water texture's image as the material loader creates it (CreateWaterImage).
        static std::array<std::uint8_t, image::iw5xenon::GFX_IMAGE_RECORD_SIZE> WaterImageRecord(const Image& image)
        {
            std::array<std::uint8_t, image::iw5xenon::GFX_IMAGE_RECORD_SIZE> record{};
            std::memcpy(record.data(), image.opaque00To38, sizeof(image.opaque00To38));
            record[0x39u] = image.selectorBytePlus39;
            std::memcpy(&record[0x3Au], image.opaque3ATo3B, sizeof(image.opaque3ATo3B));
            record[0x3Cu] = static_cast<std::uint8_t>(image.byteCountPlus3C >> 24u);
            record[0x3Du] = static_cast<std::uint8_t>(image.byteCountPlus3C >> 16u);
            record[0x3Eu] = static_cast<std::uint8_t>(image.byteCountPlus3C >> 8u);
            record[0x3Fu] = static_cast<std::uint8_t>(image.byteCountPlus3C);
            std::memcpy(&record[0x40u], image.opaque40To47, sizeof(image.opaque40To47));
            std::memcpy(&record[0x4Cu], image.opaque4CTo6B, sizeof(image.opaque4CTo6B));
            return record;
        }

        static json CreateJsonWater(const Water& water)
        {
            const auto count = static_cast<size_t>(water.M) * water.N;
            json jWater;
            jWater["floatTime"] = water.floatTime;
            jWater["m"] = static_cast<int>(water.M);
            jWater["n"] = static_cast<int>(water.N);
            jWater["h0"] = water.H0X && water.H0Y ? EncodeH0(water, count) : "";
            jWater["wTerm"] = water.wTerm ? EncodeFloats(water.wTerm, count) : "";
            jWater["lx"] = water.Lx;
            jWater["lz"] = water.Lz;
            jWater["gravity"] = water.gravity;
            jWater["windvel"] = water.windvel;
            jWater["winddir"] = {water.winddir[0], water.winddir[1]};
            jWater["amplitude"] = water.amplitude;
            jWater["codeConstant"] = {water.codeConstant[0], water.codeConstant[1], water.codeConstant[2], water.codeConstant[3]};
            return jWater;
        }

        json CreateJsonConstant(const MaterialConstantDef& constant) const
        {
            constexpr auto NAME_SIZE = 12u;
            const auto nameHash = constant.nameHash;
            const auto* nameBytes = constant.name;
            const auto fragmentLength = strnlen(nameBytes, NAME_SIZE);
            const std::string fragment(nameBytes, fragmentLength);

            json jConstant;
            std::string knownName;
            // A name is written when the stored hash is its hash; a name longer than the 12 stored characters comes
            // from the constant tables of the zone's shaders.
            if (IW5::Common::R_HashString(fragment.c_str()) == nameHash)
                jConstant["name"] = fragment;
            else if (fragmentLength == NAME_SIZE && m_constants.GetConstantName(nameHash, knownName) && knownName.starts_with(fragment))
                jConstant["name"] = knownName;
            else
            {
                jConstant["nameFragment"] = fragment;
                jConstant["nameHash"] = nameHash;
            }

            // Bytes after the end of the name are zero in stock materials; keep them when they are not.
            bool trailing = false;
            for (auto i = fragmentLength; i < NAME_SIZE; i++)
                trailing = trailing || nameBytes[i] != '\0';
            if (trailing)
            {
                json jNameBytes = json::array();
                for (auto i = 0u; i < NAME_SIZE; i++)
                    jNameBytes.emplace_back(static_cast<std::uint8_t>(nameBytes[i]));
                jConstant["nameBytes"] = std::move(jNameBytes);
            }

            json jLiteral = json::array();
            json jLiteralBits = json::array();
            bool finite = true;
            for (auto i = 0u; i < 4u; i++)
            {
                const auto word = std::bit_cast<std::uint32_t>(constant.literal[i]);
                const auto value = std::bit_cast<float>(word);
                finite = finite && std::isfinite(value);
                jLiteral.emplace_back(std::isfinite(value) ? value : 0.0f);
                jLiteralBits.emplace_back(word);
            }
            jConstant["literal"] = std::move(jLiteral);
            if (!finite)
                jConstant["literalBits"] = std::move(jLiteralBits);

            return jConstant;
        }

        static json CreateJsonStateBits(const MaterialStateBits& stateBits)
        {
            const auto word0 = stateBits.loadBits[0];
            const auto word1 = stateBits.loadBits[1];
            const auto entry = material::DecodeStateBitsIW5Xenon(word0, word1);
            json jEntry = entry;
            material::AddInactiveStateBitsIW5Xenon(jEntry, word0, word1);

            std::uint32_t encoded0, encoded1;
            std::string error;
            if (!material::EncodeStateBitsIW5Xenon(entry, encoded0, encoded1, error)
                || !material::ApplyInactiveStateBitsIW5Xenon(jEntry, encoded0, encoded1, error) || encoded0 != word0 || encoded1 != word1
                || !IsNamedBlend(entry.srcBlendRgb) || !IsNamedBlend(entry.dstBlendRgb) || !IsNamedBlend(entry.srcBlendAlpha)
                || !IsNamedBlend(entry.dstBlendAlpha) || !IsNamedBlendOp(entry.blendOpRgb) || !IsNamedBlendOp(entry.blendOpAlpha))
                jEntry["loadBits"] = {word0, word1};

            return jEntry;
        }

        static bool IsNamedBlend(const IW5::GfxBlend blend)
        {
            return blend <= IW5::GFXS_BLEND_INVDESTCOLOR;
        }

        static bool IsNamedBlendOp(const IW5::GfxBlendOp blendOp)
        {
            return blendOp <= IW5::GFXS_BLENDOP_MAX;
        }

        std::ostream& m_stream;
        const MaterialConstantZoneState& m_constants;
    };
} // namespace

namespace material
{
    void JsonDumperIW5Xenon::Dump(AssetDumpingContext& context)
    {
        context.GetZoneAssetDumperState<MaterialConstantZoneState>()->EnsureInitialized();
        AbstractAssetDumper::Dump(context);
    }

    void JsonDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetMaterial::Type>& asset)
    {
        const auto assetFile = context.OpenAssetFile(GetFileNameForAssetName(asset.m_name));
        if (!assetFile)
            return;

        const JsonDumperImpl dumper(*assetFile, *context.GetZoneAssetDumperState<MaterialConstantZoneState>());
        dumper.Dump(*asset.m_zone, *asset.Asset());
    }
} // namespace material
