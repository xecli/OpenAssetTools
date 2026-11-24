#include "FontDumperIW5Xenon.h"

#include "Font/FontCommon.h"
#include "Game/IW5/Font/JsonFontIW5.h"

#include <iomanip>
#include <nlohmann/json.hpp>

using namespace IW5Xenon;

namespace
{
    const char* AssetName(const char* input)
    {
        if (input && input[0] == ',')
            return &input[1];
        return input;
    }
} // namespace

namespace font
{
    // Written in the IW5 compiled font form: the Xbox 360 Font_s has the same fields as the PC one.
    void JsonDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetFont::Type>& asset)
    {
        const auto& font = *asset.Asset();
        const auto assetFile = context.OpenAssetFile(GetJsonFileNameForAssetName(asset.m_name));
        if (!assetFile)
            return;

        IW5::JsonFont jFont;
        auto& compiled = jFont.font.emplace<IW5::JsonCompiledFont>();
        compiled.pixelHeight = static_cast<unsigned>(font.pixelHeight);
        if (font.material && font.material->name)
            compiled.material = AssetName(font.material->name);
        if (font.glowMaterial && font.glowMaterial->name)
            compiled.glowMaterial = AssetName(font.glowMaterial->name);
        for (auto i = 0; font.glyphs && i < font.glyphCount; i++)
        {
            const auto& glyph = font.glyphs[i];
            IW5::JsonGlyph jGlyph;
            jGlyph.letter = glyph.letter;
            jGlyph.x0 = glyph.x0;
            jGlyph.y0 = glyph.y0;
            jGlyph.dx = glyph.dx;
            jGlyph.pixelWidth = glyph.pixelWidth;
            jGlyph.pixelHeight = glyph.pixelHeight;
            jGlyph.s0 = glyph.s0;
            jGlyph.t0 = glyph.t0;
            jGlyph.s1 = glyph.s1;
            jGlyph.t1 = glyph.t1;
            compiled.glyphs.emplace_back(jGlyph);
        }

        nlohmann::ordered_json jRoot;
        jRoot["$schema"] = "http://openassettools.dev/schema/font.v1.json";
        jRoot["_type"] = "font";
        jRoot["_version"] = 1;
        jRoot["_game"] = "iw5";
        jRoot.merge_patch(jFont);
        *assetFile << std::setw(4) << jRoot << "\n";
    }
} // namespace font
