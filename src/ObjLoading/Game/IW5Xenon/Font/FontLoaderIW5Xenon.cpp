#include "FontLoaderIW5Xenon.h"

#include "Font/FontCommon.h"
#include "Game/IW5/Font/JsonFontIW5.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <format>
#include <limits>
#include <nlohmann/json.hpp>

using namespace nlohmann;
using namespace IW5Xenon;

// Reads the IW5 compiled font JSON that the Xbox 360 font dumper writes: the Xbox 360 Font_s has the same fields as the
// PC one. The checks and the glyph order are those of the IW5 font loader.
namespace
{
    void PrintError(const Font& font, const std::string& message)
    {
        con::error("Cannot load font \"{}\": {}", font.fontName, message);
    }

    template<typename FieldType, typename ValueType> bool AssignIntegerField(FieldType& field, const ValueType value, const Font& font, const char* fieldName)
    {
        const auto minValue = static_cast<ValueType>(std::numeric_limits<FieldType>::min());
        const auto maxValue = static_cast<ValueType>(std::numeric_limits<FieldType>::max());

        if (value < minValue || value > maxValue)
        {
            PrintError(font, std::format("{} value {} is outside allowed range {}..{}", fieldName, value, minValue, maxValue));
            return false;
        }

        field = static_cast<FieldType>(value);
        return true;
    }

    bool CreateMaterialDependency(const std::string& materialName,
                                  Material*& material,
                                  AssetRegistration<AssetFont>& registration,
                                  AssetCreationContext& context,
                                  const Font& font,
                                  const char* fieldName)
    {
        auto* materialDependency = context.LoadDependency<AssetMaterial>(materialName);
        if (!materialDependency)
        {
            PrintError(font, std::format("Could not find {} material \"{}\"", fieldName, materialName));
            return false;
        }

        registration.AddDependency(materialDependency);
        material = materialDependency->Asset();
        return true;
    }

    bool CreateGlyphFromJson(const IW5::JsonGlyph& jGlyph, Glyph& glyph, const Font& font)
    {
        if (!AssignIntegerField(glyph.letter, jGlyph.letter, font, "glyph.letter"))
            return false;
        if (!AssignIntegerField(glyph.x0, jGlyph.x0, font, "glyph.x0"))
            return false;
        if (!AssignIntegerField(glyph.y0, jGlyph.y0, font, "glyph.y0"))
            return false;
        if (!AssignIntegerField(glyph.dx, jGlyph.dx, font, "glyph.dx"))
            return false;
        if (!AssignIntegerField(glyph.pixelWidth, jGlyph.pixelWidth, font, "glyph.pixelWidth"))
            return false;
        if (!AssignIntegerField(glyph.pixelHeight, jGlyph.pixelHeight, font, "glyph.pixelHeight"))
            return false;

        glyph.s0 = jGlyph.s0;
        glyph.t0 = jGlyph.t0;
        glyph.s1 = jGlyph.s1;
        glyph.t1 = jGlyph.t1;
        return true;
    }

    constexpr auto REQUIRED_GLYPH_START = 0x20;
    constexpr auto REQUIRED_GLYPH_END_INCLUSIVE = 0x7F;
    constexpr unsigned REQUIRED_GLYPH_COUNT = REQUIRED_GLYPH_END_INCLUSIVE + 1 - REQUIRED_GLYPH_START;

    constexpr bool IsRequiredGlyph(const unsigned letter)
    {
        return letter >= REQUIRED_GLYPH_START && letter <= REQUIRED_GLYPH_END_INCLUSIVE;
    }

    void SortGlyphs(const Font& font)
    {
        std::sort(&font.glyphs[0],
                  &font.glyphs[font.glyphCount],
                  [](const Glyph& a, const Glyph& b)
                  {
                      const auto aRequired = IsRequiredGlyph(a.letter);
                      const auto bRequired = IsRequiredGlyph(b.letter);
                      if (aRequired != bRequired)
                          return aRequired;

                      return a.letter < b.letter;
                  });
    }

    bool EnsureFontContainsAllRequiredGlyphs(const Font& font)
    {
        if (static_cast<unsigned>(font.glyphCount) < REQUIRED_GLYPH_COUNT)
        {
            con::error("Font {} must contain all {} required letters", font.fontName, REQUIRED_GLYPH_COUNT);
            return false;
        }

        for (unsigned i = 0; i < REQUIRED_GLYPH_COUNT; i++)
        {
            const unsigned requiredGlyphLetter = REQUIRED_GLYPH_START + i;
            if (font.glyphs[i].letter != requiredGlyphLetter)
            {
                con::error("Font {} is missing required letter {} ('{}')", font.fontName, requiredGlyphLetter, static_cast<char>(requiredGlyphLetter));
                return false;
            }
        }

        return true;
    }

    class FontLoader final : public AssetCreator<AssetFont>
    {
    public:
        FontLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(font::GetJsonFileNameForAssetName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* font = m_memory.Alloc<Font>();
            font->fontName = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetFont> registration(assetName, font);

            try
            {
                const auto jRoot = json::parse(*file.m_stream);
                std::string type;
                unsigned version;

                jRoot.at("_type").get_to(type);
                jRoot.at("_version").get_to(version);

                if (type != "font" || version != 1u)
                {
                    con::error(R"(Tried to load font "{}" but did not find expected type font of version 1)", assetName);
                    return AssetCreationResult::Failure();
                }

                std::string game;
                jRoot.at("_game").get_to(game);
                if (game != "iw5")
                {
                    con::error(R"(Tried to load font "{}" but "_game" did not have expected value iw5)", assetName);
                    return AssetCreationResult::Failure();
                }

                const auto jFont = jRoot.get<IW5::JsonFont>();
                if (!std::holds_alternative<IW5::JsonCompiledFont>(jFont.font))
                    return AssetCreationResult::NoAction();

                if (CreateFontFromJson(std::get<IW5::JsonCompiledFont>(jFont.font), *font, registration, context))
                    return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
            }
            catch (const json::exception& e)
            {
                con::error("Failed to parse json of font: {}", e.what());
            }

            return AssetCreationResult::Failure();
        }

    private:
        bool CreateFontFromJson(const IW5::JsonCompiledFont& jFont, Font& font, AssetRegistration<AssetFont>& registration, AssetCreationContext& context) const
        {
            font.pixelHeight = static_cast<decltype(Font::pixelHeight)>(jFont.pixelHeight);

            if (!CreateMaterialDependency(jFont.material, font.material, registration, context, font, "font"))
                return false;

            if (jFont.glowMaterial)
            {
                if (!CreateMaterialDependency(*jFont.glowMaterial, font.glowMaterial, registration, context, font, "glow"))
                    return false;
            }

            constexpr auto MAX_GLYPH_COUNT = std::numeric_limits<decltype(Font::glyphCount)>::max();
            if (jFont.glyphs.size() > static_cast<size_t>(MAX_GLYPH_COUNT))
            {
                PrintError(font, std::format("glyph count {} exceeds maximum {}", jFont.glyphs.size(), MAX_GLYPH_COUNT));
                return false;
            }

            font.glyphCount = static_cast<decltype(Font::glyphCount)>(jFont.glyphs.size());
            if (font.glyphCount > 0)
            {
                font.glyphs = m_memory.Alloc<Glyph>(font.glyphCount);
                for (auto i = 0; i < font.glyphCount; i++)
                {
                    if (!CreateGlyphFromJson(jFont.glyphs[i], font.glyphs[i], font))
                        return false;
                }

                SortGlyphs(font);
            }
            else
            {
                font.glyphs = nullptr;
            }

            return EnsureFontContainsAllRequiredGlyphs(font);
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace font
{
    std::unique_ptr<AssetCreator<AssetFont>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<FontLoader>(memory, searchPath);
    }
} // namespace font
