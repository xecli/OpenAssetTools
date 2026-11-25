#pragma once

#include "Image/Texture.h"
#include "Utils/Alignment.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <stb_truetype.h>
#include <vector>

// The glyph baking of the font compilers: lays the glyphs of a TrueType font out in rows of an alpha texture and fills
// in their metrics and texture coordinates. Shared by the games' font compilers, whose glyph types have the same fields.
namespace font
{
    constexpr unsigned BAKED_TEXTURE_WIDTH = 256;

    // Whether a value fits the integer type of a glyph field.
    template<typename TField, typename TValue> bool FitsIn(const TValue value)
    {
        return static_cast<long long>(value) >= static_cast<long long>(std::numeric_limits<TField>::min())
               && static_cast<long long>(value) <= static_cast<long long>(std::numeric_limits<TField>::max());
    }

    template<typename TGlyph>
    unsigned GetBakedTextureHeight(const stbtt_fontinfo& f, const float scale, const std::vector<TGlyph>& glyphs, const unsigned textureWidth)
    {
        auto x = 1u;
        auto y = 1u;
        auto bottomY = 1u;

        for (const auto& glyph : glyphs)
        {
            const auto fontGlyphIndex = stbtt_FindGlyphIndex(&f, glyph.letter);

            int advance, lsb;
            stbtt_GetGlyphHMetrics(&f, fontGlyphIndex, &advance, &lsb);

            int x0, y0, x1, y1;
            stbtt_GetGlyphBitmapBox(&f, fontGlyphIndex, scale, scale, &x0, &y0, &x1, &y1);

            const auto glyphWidth = static_cast<unsigned>(x1 - x0);
            const auto glyphHeight = static_cast<unsigned>(y1 - y0);
            // A glyph wider than a row (with its texel border) does not fit the texture at all.
            if (fontGlyphIndex > 0 && glyphWidth + 2u > textureWidth)
                return 0u;

            if (x + glyphWidth + 1u >= textureWidth)
            {
                // advance to next row
                x = 1u;
                y = bottomY;
            }

            assert(x + glyphWidth < textureWidth);

            if (fontGlyphIndex > 0)
            {
                x = x + glyphWidth + 1u;
                bottomY = std::max(y + glyphHeight + 1u, bottomY);
            }
        }

        return utils::Align<unsigned>(bottomY + 1u, 16u);
    }

    // Bakes the glyphs with the font scaled to renderHeight pixels (which may be fractional and differ from the pixel height
    // the font asset declares).
    template<typename TGlyph>
    std::unique_ptr<image::Texture>
        BakeAlphaTextureAtHeight(const unsigned char* fontData, const float renderHeight, const int yOffset, std::vector<TGlyph>& glyphs)
    {
        stbtt_fontinfo f;
        if (!stbtt_InitFont(&f, fontData, 0))
            return nullptr;

        const auto scale = stbtt_ScaleForPixelHeight(&f, renderHeight);

        constexpr auto textureWidth = BAKED_TEXTURE_WIDTH;
        const auto textureHeight = GetBakedTextureHeight(f, scale, glyphs, textureWidth);
        if (textureHeight == 0u)
            return nullptr;

        auto texture = image::Texture::CreateForType(image::TextureType::T_2D, &image::format::A8, textureWidth, textureHeight, 1, false);
        texture->Allocate();
        auto* buf = texture->GetBufferForMipLevel(0);

        f.userdata = nullptr;
        memset(buf, 0, textureWidth * textureHeight);

        auto x = 1u;
        auto y = 1u;
        auto bottomY = 1u;
        for (auto& glyph : glyphs)
        {
            const auto fontGlyphIndex = stbtt_FindGlyphIndex(&f, glyph.letter);

            int advance, lsb;
            stbtt_GetGlyphHMetrics(&f, fontGlyphIndex, &advance, &lsb);

            int x0, y0, x1, y1;
            stbtt_GetGlyphBitmapBox(&f, fontGlyphIndex, scale, scale, &x0, &y0, &x1, &y1);

            const auto glyphWidth = static_cast<unsigned>(x1 - x0);
            const auto glyphHeight = static_cast<unsigned>(y1 - y0);
            if (x + glyphWidth + 1 >= textureWidth)
            {
                // advance to next row
                x = 1;
                y = bottomY;
            }

            // The glyph fields are narrow (int8 offsets, uint8 sizes and advance); a value outside them would wrap.
            const auto dx = std::lround(scale * static_cast<float>(advance));
            if (!FitsIn<decltype(TGlyph::x0)>(x0) || !FitsIn<decltype(TGlyph::y0)>(y0 + yOffset) || !FitsIn<decltype(TGlyph::dx)>(dx)
                || !FitsIn<decltype(TGlyph::pixelWidth)>(glyphWidth) || !FitsIn<decltype(TGlyph::pixelHeight)>(glyphHeight))
                return nullptr;

            glyph.x0 = static_cast<decltype(TGlyph::x0)>(x0);
            glyph.y0 = static_cast<decltype(TGlyph::y0)>(y0 + yOffset);
            glyph.dx = static_cast<decltype(TGlyph::dx)>(dx);

            // Glyph index 0 means no glyph found in font
            if (fontGlyphIndex > 0)
            {
                // check if it fits vertically AFTER potentially moving to next row
                assert(y + glyphHeight + 1u < textureHeight);
                if (y + glyphHeight + 1u >= textureHeight)
                    return nullptr;

                assert(x + glyphWidth < textureWidth);
                assert(y + glyphHeight < textureHeight);

                stbtt_MakeGlyphBitmap(
                    &f, buf + x + y * textureWidth, static_cast<int>(glyphWidth), static_cast<int>(glyphHeight), textureWidth, scale, scale, fontGlyphIndex);

                glyph.pixelWidth = static_cast<decltype(TGlyph::pixelWidth)>(glyphWidth);
                glyph.pixelHeight = static_cast<decltype(TGlyph::pixelHeight)>(glyphHeight);
                glyph.s0 = static_cast<float>(x) / static_cast<float>(textureWidth);
                glyph.t0 = static_cast<float>(y) / static_cast<float>(textureHeight);
                glyph.s1 = static_cast<float>(x + glyphWidth) / static_cast<float>(textureWidth);
                glyph.t1 = static_cast<float>(y + glyphHeight) / static_cast<float>(textureHeight);

                x = x + glyphWidth + 1u;
                bottomY = std::max(y + glyphHeight + 1u, bottomY);
            }
            else
            {
                // If the font does not have the glyph we set it to empty space
                glyph.pixelWidth = 0;
                glyph.pixelHeight = 0;
                glyph.s0 = 1.0f / static_cast<float>(textureWidth);
                glyph.t0 = 1.0f / static_cast<float>(textureHeight);
                glyph.s1 = glyph.s0;
                glyph.t1 = glyph.t0;
            }
        }

        return texture;
    }

    template<typename TGlyph>
    std::unique_ptr<image::Texture> BakeAlphaTexture(const unsigned char* fontData, const unsigned fontSize, const int yOffset, std::vector<TGlyph>& glyphs)
    {
        return BakeAlphaTextureAtHeight(fontData, static_cast<float>(fontSize), yOffset, glyphs);
    }

    // The vertical and horizontal metrics a replacement font is compared on (y grows downwards, 0 is the line origin).
    // "Flat capitals" are capitals without overshoot; cap values are medians over those the font has with ink.
    struct FontMetrics
    {
        bool hasCaps = false;
        int capTop = 0;     // median y0 of the flat capitals
        int capBottom = 0;  // median y0 + pixelHeight of the flat capitals (the baseline)
        int lineTop = 0;    // minimum y0 over 0x21-0x7E
        int lineBottom = 0; // maximum y0 + pixelHeight over 0x21-0x7E
        int digitAdvance[10]{};
        bool hasDigit[10]{};
        int upperAdvanceSum = 0; // dx over A-Z
        int lowerAdvanceSum = 0; // dx over a-z
        int spaceAdvance = 0;    // dx of 0x20
    };

    constexpr char FLAT_CAPITALS[] = "HEFTIZXLKNM";

    template<typename TGlyph> const TGlyph* FindGlyph(const std::vector<TGlyph>& glyphs, const unsigned letter)
    {
        const auto it = std::ranges::find_if(glyphs,
                                             [letter](const TGlyph& g)
                                             {
                                                 return g.letter == letter;
                                             });
        return it == glyphs.end() ? nullptr : &*it;
    }

    template<typename TGlyph> bool HasInk(const TGlyph* glyph)
    {
        return glyph && glyph->pixelWidth > 0 && glyph->pixelHeight > 0;
    }

    template<typename TGlyph> FontMetrics MeasureFontMetrics(const std::vector<TGlyph>& glyphs)
    {
        FontMetrics m;
        std::vector<int> tops, bottoms;
        for (const auto* c = FLAT_CAPITALS; *c; c++)
        {
            const auto* g = FindGlyph(glyphs, static_cast<unsigned char>(*c));
            if (!HasInk(g))
                continue;
            tops.push_back(g->y0);
            bottoms.push_back(g->y0 + g->pixelHeight);
        }
        if (!tops.empty())
        {
            std::ranges::sort(tops);
            std::ranges::sort(bottoms);
            m.hasCaps = true;
            m.capTop = tops[tops.size() / 2];
            m.capBottom = bottoms[bottoms.size() / 2];
        }

        auto first = true;
        for (const auto& g : glyphs)
        {
            if (g.letter < 0x21 || g.letter > 0x7E || !HasInk(&g))
                continue;
            m.lineTop = first ? g.y0 : std::min<int>(m.lineTop, g.y0);
            m.lineBottom = first ? g.y0 + g.pixelHeight : std::max<int>(m.lineBottom, g.y0 + g.pixelHeight);
            first = false;
        }

        for (auto d = 0; d < 10; d++)
        {
            const auto* g = FindGlyph(glyphs, static_cast<unsigned>('0' + d));
            m.hasDigit[d] = HasInk(g);
            m.digitAdvance[d] = g ? g->dx : 0;
        }
        for (auto c = 'A'; c <= 'Z'; c++)
            if (const auto* g = FindGlyph(glyphs, static_cast<unsigned>(c)))
                m.upperAdvanceSum += g->dx;
        for (auto c = 'a'; c <= 'z'; c++)
            if (const auto* g = FindGlyph(glyphs, static_cast<unsigned>(c)))
                m.lowerAdvanceSum += g->dx;
        if (const auto* g = FindGlyph(glyphs, 0x20u))
            m.spaceAdvance = g->dx;
        return m;
    }
} // namespace font
