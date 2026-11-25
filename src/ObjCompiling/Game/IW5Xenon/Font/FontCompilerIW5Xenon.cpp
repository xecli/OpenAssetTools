#include "FontCompilerIW5Xenon.h"

#include "Font/FontCommon.h"
#include "Font/FontGlyphBaking.h"
#include "Game/IW5/CommonIW5.h"
#include "Game/IW5/Font/JsonFontIW5.h"
#include "Game/IW5Xenon/Material/MaterialCommonIW5Xenon.h"
#include "Image/Compression/ImageDecompressor.h"
#include "Image/DdsLoader.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/ImageCommon.h"
#include "Image/TextureConverter.h"
#include "Image/XenosTexture.h"
#include "Material/MaterialCommon.h"
#include "Pool/GlobalAssetPool.h"
#include "Utils/Alignment.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string_view>
#include <optional>
#include <stb_image.h>
#include <utility>
#include <vector>

using namespace nlohmann;
using namespace IW5Xenon;
namespace fs = std::filesystem;

// Compiles a font from a TrueType file as the IW5 font compiler does (the same font JSON, glyphs and texture), creating
// the Xbox 360 image and materials. The materials carry the values of the stock Xbox 360 font materials (fonts/*_xenon
// and their _glow materials): the 2d technique set with state bits for its unlit technique only, sort key 54, camera
// region none, the colorMap sampler with linear filtering, no mip maps and clamped coordinates, alpha blending for the
// font and additive colour (alpha blending disabled) for the glow.
//
// The optional "keepGlyphsFrom" field names a stock font whose glyphs below 0x20 (the controller button icons) the
// compiled font keeps: their metrics, and their texels copied from the stock font's atlas into rows below the baked
// glyphs. The stock font is taken from a loaded zone, or else from a dump on the search path (its compiled font JSON,
// the material JSON that names and that material's colorMap image as DDS).
//
// The optional "fitWidthTo" field names a stock font whose widths the compiled font follows: the font keeps its pixel
// height (fontSize, on which menu layout depends) but the TrueType glyphs are rendered at the height where their average
// advance over A-Z, a-z and 0-9 (the characters both fonts have) equals the stock font's average advance (its glyph dx).
//
// The optional "glyphScale" field multiplies the height the TrueType glyphs are rendered at (after fitWidthTo when both
// are given); the pixel height stays fontSize.
//
// The optional "glyphImages" field maps glyph codepoints (as strings) to PNG files on the search path that replace the
// texels of those glyphs (typically the button icons kept with keepGlyphsFrom). Each glyph keeps its metrics; the image
// is fitted into the glyph's box with its aspect ratio kept, centred, and downscaled by area averaging.
//
// Glyphs rendered below the pixel height (fitWidthTo, glyphScale) keep the baseline, so the text sits low in the line.
// The optional "centerScaled" field (true) moves the TrueType glyphs up by half the height lost to the scaling, centring
// them in the line; it adds to yOffset and leaves the glyphs kept from a stock font (below 0x20) where they are.
// The optional "keptGlyphsOffsetY" field moves those kept glyphs instead, in pixels (positive is down), so the button
// icons can be lined up with the scaled text.
//
// Stock fonts do not centre their text: each puts its baseline a fixed distance above the line origin (4 to 8 px), so
// "centerScaled" cannot match them. The optional "alignTo" field names the stock font to match instead: after baking,
// the TrueType glyphs move so the median bottom of the flat capitals equals the stock font's. It replaces centerScaled.
//
// The optional "matchAdvanceOf" field lists characters (typically "0123456789:") that take the advance of the stock font
// ("alignTo", else "keepGlyphsFrom") with their ink centred in it, so numbers laid out by width keep the stock layout.
//
// The optional "fallbackFile" field names a second TrueType file for the letters the main file lacks (a display face
// without digits), baked at the same render height and offset.
//
// Every compiled font is compared with the stock font it replaces ("alignTo", "keepGlyphsFrom", or the font of the same
// name in a loaded zone): one metrics line, and a warning with a stable code ([font.capBottom], [font.advance],
// ...) for each rule broken. "metricsCheck" is "warn" (the default), "error" (refuse the font) or "off". A letter of
// 0x21-0x7E that has ink in the stock font and none in the compiled one is always an error ([font.emptyGlyph]).
namespace
{
    constexpr auto REQUIRED_GLYPH_START = 0x20;
    constexpr auto OPTIONAL_GLYPH_END_INCLUSIVE = 0xFF;
    constexpr auto LAST_DIRECT_GLYPH = 0x7F;

    constexpr size_t FETCH_CONSTANT_OFFSET = 0x1Cu;
    constexpr auto BYTES_PER_TEXEL = 4u;

    constexpr unsigned DEFAULT_FONT_SIZE = 20;
    constexpr int DEFAULT_Y_OFFSET = 0;

    constexpr auto TECHNIQUE_UNLIT = 4u;
    constexpr std::uint8_t FONT_SORT_KEY = 54u;
    constexpr std::uint8_t CAMERA_REGION_NONE = 5u;
    constexpr std::uint8_t STATE_FLAGS_CULL_BACK = 1u;
    // The function ("always") the stock font state bits keep for both disabled stencil sides.
    constexpr std::uint32_t INACTIVE_STENCIL_FUNCTIONS = 7u << 17u | 7u << 29u;

    void PrintError(const Font& font, const std::string& message)
    {
        con::error("Cannot compile font \"{}\": {}", font.fontName, message);
    }

    // The glyphs taken from a stock font: all of them for their metrics, or those below 0x20 with the atlas they sample,
    // decoded to B8G8R8A8, to keep them.
    enum class StockUse : std::uint8_t
    {
        METRICS,
        KEEP_GLYPHS,
    };

    struct StockGlyphs
    {
        int pixelHeight = 0;
        std::vector<Glyph> glyphs;
        std::unique_ptr<image::Texture> atlas;
    };

    std::uint32_t ReadLittleEndian32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[0]) | static_cast<std::uint32_t>(bytes[1]) << 8u | static_cast<std::uint32_t>(bytes[2]) << 16u
               | static_cast<std::uint32_t>(bytes[3]) << 24u;
    }

    std::unique_ptr<image::Texture> ToBgra(std::unique_ptr<image::Texture> texture)
    {
        if (!texture || texture->GetFormat()->GetId() == image::ImageFormatId::B8_G8_R8_A8)
            return texture;

        if (texture->GetFormat()->GetType() == image::ImageFormatType::BLOCK_COMPRESSED)
        {
            auto* decompressor = image::ImageDecompressor::GetDecompressorForFormat(texture->GetFormat()->GetId());
            return decompressor ? decompressor->Decompress(*texture, &image::format::B8_G8_R8_A8) : nullptr;
        }

        image::TextureConverter converter(texture.get(), &image::format::B8_G8_R8_A8);
        return converter.Convert();
    }

    // The base level of an Xbox 360 image as a loaded zone holds it: its texture memory and fetch constant.
    std::unique_ptr<image::Texture> DecodeImage(const Image& image, std::string& error)
    {
        std::uint32_t dwords[6];
        for (auto i = 0u; i < 6u; i++)
            dwords[i] = ReadLittleEndian32(image.opaque00To38 + FETCH_CONSTANT_OFFSET + i * 4u);
        // A texture fetch constant has type 2 in its low bits; streamed images store an empty header.
        if ((dwords[0] & 3u) != 2u || !image.pixels)
        {
            error = std::format("its atlas \"{}\" holds no texture memory", image.name);
            return nullptr;
        }

        const auto fetch = image::xenos::DecodeFetchConstant(dwords);
        const size_t size = image.byteCountPlus3C;
        if (fetch.baseAddress > size || fetch.mipAddress > size)
        {
            error = std::format("its atlas \"{}\" has texture addresses outside its memory", image.name);
            return nullptr;
        }

        const auto mipOffset = fetch.mipAddress ? fetch.mipAddress : fetch.baseAddress;
        std::string convertError;
        auto texture = image::xenos::ConvertTexture(
            fetch, image.pixels + fetch.baseAddress, size - fetch.baseAddress, image.pixels + mipOffset, size - mipOffset, convertError);
        if (!texture)
            error = std::format("cannot decode its atlas \"{}\": {}", image.name, convertError);
        return texture;
    }

    const Image* FindColorMap(const Material& material)
    {
        const auto colorMapHash = IW5::Common::R_HashString("colorMap");
        for (auto i = 0u; i < material.textureCount; i++)
        {
            if (material.textures[i].nameHash == colorMapHash && material.textures[i].semantic != IW5::TS_WATER_MAP)
                return material.textures[i].u.image;
        }

        return nullptr;
    }

    // The stock font from a loaded zone. nullopt when no loaded zone has it.
    std::optional<StockGlyphs> LoadStockGlyphsFromZone(const std::string& stockFontName, const StockUse use, std::string& error)
    {
        const auto* info = GameGlobalAssetPools::GetGlobalPoolsForGame(GameId::IW5XENON)->GetAsset<AssetFont>(stockFontName);
        if (!info || !info->Asset())
            return std::nullopt;

        const auto& stockFont = *info->Asset();
        StockGlyphs stock;
        stock.pixelHeight = stockFont.pixelHeight;
        for (auto i = 0; i < stockFont.glyphCount; i++)
        {
            if (use == StockUse::METRICS || stockFont.glyphs[i].letter < REQUIRED_GLYPH_START)
                stock.glyphs.emplace_back(stockFont.glyphs[i]);
        }
        if (use == StockUse::METRICS)
            return stock;

        const auto* image = stockFont.material ? FindColorMap(*stockFont.material) : nullptr;
        if (!image)
        {
            error = "its material has no colorMap image";
            return stock;
        }

        stock.atlas = ToBgra(DecodeImage(*image, error));
        if (!stock.atlas && error.empty())
            error = std::format("cannot decode its atlas \"{}\"", image->name);
        return stock;
    }

    // The stock font from a dump on the search path. nullopt when the search path has no compiled font of that name.
    std::optional<StockGlyphs> LoadStockGlyphsFromDump(const std::string& stockFontName, const StockUse use, ISearchPath& searchPath, std::string& error)
    {
        const auto fontFile = searchPath.Open(font::GetJsonFileNameForAssetName(stockFontName));
        if (!fontFile.IsOpen())
            return std::nullopt;

        const auto jStockFont = json::parse(*fontFile.m_stream).get<IW5::JsonFont>();
        // A font compiled from a TrueType file (such as the font being compiled) has no glyphs to keep.
        if (!std::holds_alternative<IW5::JsonCompiledFont>(jStockFont.font))
            return std::nullopt;
        const auto& compiled = std::get<IW5::JsonCompiledFont>(jStockFont.font);

        StockGlyphs stock;
        stock.pixelHeight = static_cast<int>(compiled.pixelHeight);
        for (const auto& jGlyph : compiled.glyphs)
        {
            if (use == StockUse::KEEP_GLYPHS && jGlyph.letter >= REQUIRED_GLYPH_START)
                continue;

            stock.glyphs.emplace_back(Glyph{
                .letter = static_cast<std::uint16_t>(jGlyph.letter),
                .x0 = static_cast<std::int8_t>(jGlyph.x0),
                .y0 = static_cast<std::int8_t>(jGlyph.y0),
                .dx = static_cast<std::uint8_t>(jGlyph.dx),
                .pixelWidth = static_cast<std::uint8_t>(jGlyph.pixelWidth),
                .pixelHeight = static_cast<std::uint8_t>(jGlyph.pixelHeight),
                .s0 = jGlyph.s0,
                .t0 = jGlyph.t0,
                .s1 = jGlyph.s1,
                .t1 = jGlyph.t1,
            });
        }
        if (use == StockUse::METRICS)
            return stock;

        const auto materialFile = searchPath.Open(material::GetFileNameForAssetName(compiled.material));
        if (!materialFile.IsOpen())
        {
            error = std::format("cannot open its material \"{}\"", compiled.material);
            return stock;
        }

        std::string imageName;
        for (const auto& jTexture : json::parse(*materialFile.m_stream).value("textures", json::array()))
        {
            if (jTexture.value("name", "") == "colorMap")
                imageName = jTexture.value("image", "");
        }
        if (imageName.empty())
        {
            error = std::format("its material \"{}\" has no colorMap image", compiled.material);
            return stock;
        }

        const auto imageFileName = image::GetFileNameForAsset(imageName, ".dds");
        const auto imageFile = searchPath.Open(imageFileName);
        if (!imageFile.IsOpen())
        {
            error = std::format("cannot open its atlas \"{}\"", imageFileName);
            return stock;
        }

        stock.atlas = ToBgra(image::LoadDds(*imageFile.m_stream));
        if (!stock.atlas)
            error = std::format("cannot decode its atlas \"{}\"", imageFileName);
        return stock;
    }

    // A texel of the stock atlas sampled bilinearly (colour premultiplied by alpha), with clamped coordinates.
    void SampleBilinear(const image::Texture& texture, const double u, const double v, double (&out)[4])
    {
        const auto width = static_cast<int>(texture.GetWidth());
        const auto height = static_cast<int>(texture.GetHeight());
        const auto* buf = texture.GetBufferForMipLevel(0);
        const auto fx = std::floor(u);
        const auto fy = std::floor(v);
        const auto ax = u - fx;
        const auto ay = v - fy;

        std::ranges::fill(out, 0.0);
        for (auto j = 0; j < 2; j++)
        {
            for (auto i = 0; i < 2; i++)
            {
                const auto x = std::clamp(static_cast<int>(fx) + i, 0, width - 1);
                const auto y = std::clamp(static_cast<int>(fy) + j, 0, height - 1);
                const auto weight = (i ? ax : 1.0 - ax) * (j ? ay : 1.0 - ay);
                const auto* texel = buf + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * BYTES_PER_TEXEL;
                const auto alpha = texel[3] / 255.0;
                for (auto c = 0u; c < 3u; c++)
                    out[c] += weight * texel[c] * alpha;
                out[3] += weight * alpha;
            }
        }
    }

    // Lays the stock glyphs out in rows below the baked glyphs and copies their texels from the stock atlas. A stock font
    // of the compiled font's pixel height gives its glyphs texel for texel, with the texel border their coordinates reach
    // into, and the coordinates keep their offset in those texels. For another pixel height the metrics and texels are
    // scaled by the ratio of the pixel heights. The baked glyphs keep their texels; their t coordinates follow the taller
    // texture. Returns the texture with both, or nullptr and an error.
    std::unique_ptr<image::Texture>
        AddStockGlyphs(const image::Texture& baked, std::vector<Glyph>& glyphs, const StockGlyphs& stock, const int pixelHeight, std::string& error)
    {
        struct Placement
        {
            Glyph glyph;
            double srcX0, srcY0, srcX1, srcY1; // the region of the stock atlas, in texels
            double offsetX, offsetY;           // of the glyph's coordinates in the copied texels
            unsigned width, height;            // the texels in the compiled atlas
            unsigned x, y;
        };

        const auto textureWidth = baked.GetWidth();
        const auto bakedHeight = baked.GetHeight();
        const auto stockWidth = static_cast<double>(stock.atlas->GetWidth());
        const auto stockHeight = static_cast<double>(stock.atlas->GetHeight());
        const auto sameSize = stock.pixelHeight == pixelHeight || stock.pixelHeight <= 0;
        const auto scale = sameSize ? 1.0 : static_cast<double>(pixelHeight) / stock.pixelHeight;
        const auto scaled = [scale](const int value, const int low, const int high)
        {
            return std::clamp(static_cast<int>(std::lround(value * scale)), low, high);
        };

        std::vector<Placement> placements;
        auto x = 1u;
        auto y = bakedHeight;
        auto bottomY = bakedHeight;
        for (const auto& stockGlyph : stock.glyphs)
        {
            Placement placement{};
            placement.glyph = stockGlyph;
            const auto s0 = stockGlyph.s0 * stockWidth;
            const auto t0 = stockGlyph.t0 * stockHeight;
            const auto s1 = stockGlyph.s1 * stockWidth;
            const auto t1 = stockGlyph.t1 * stockHeight;
            if (sameSize)
            {
                placement.srcX0 = std::clamp(std::floor(s0), 0.0, stockWidth);
                placement.srcY0 = std::clamp(std::floor(t0), 0.0, stockHeight);
                placement.srcX1 = std::clamp(std::ceil(s1), placement.srcX0, stockWidth);
                placement.srcY1 = std::clamp(std::ceil(t1), placement.srcY0, stockHeight);
                placement.offsetX = s0 - placement.srcX0;
                placement.offsetY = t0 - placement.srcY0;
                placement.width = static_cast<unsigned>(placement.srcX1 - placement.srcX0);
                placement.height = static_cast<unsigned>(placement.srcY1 - placement.srcY0);
            }
            else
            {
                auto& glyph = placement.glyph;
                glyph.x0 = static_cast<std::int8_t>(scaled(glyph.x0, -128, 127));
                glyph.y0 = static_cast<std::int8_t>(scaled(glyph.y0, -128, 127));
                glyph.dx = static_cast<std::uint8_t>(scaled(glyph.dx, 0, 255));
                glyph.pixelWidth = static_cast<std::uint8_t>(scaled(glyph.pixelWidth, 0, 255));
                glyph.pixelHeight = static_cast<std::uint8_t>(scaled(glyph.pixelHeight, 0, 255));
                placement.srcX0 = s0;
                placement.srcY0 = t0;
                placement.srcX1 = s1;
                placement.srcY1 = t1;
                placement.width = s1 > s0 ? glyph.pixelWidth : 0u;
                placement.height = t1 > t0 ? glyph.pixelHeight : 0u;
            }

            if (placement.width == 0u || placement.height == 0u || stockGlyph.pixelWidth == 0u || stockGlyph.pixelHeight == 0u)
            {
                placement.width = 0u;
                placements.emplace_back(placement);
                continue;
            }

            if (placement.width + 2u > textureWidth)
            {
                error = std::format("its glyph {} is wider than the atlas", stockGlyph.letter);
                return nullptr;
            }

            if (x + placement.width + 1u >= textureWidth)
            {
                // advance to next row
                x = 1u;
                y = bottomY;
            }
            placement.x = x;
            placement.y = y;
            x += placement.width + 1u;
            bottomY = std::max(y + placement.height + 1u, bottomY);
            placements.emplace_back(placement);
        }

        const auto textureHeight = utils::Align<unsigned>(bottomY + 1u, 16u);
        auto texture = image::Texture::CreateForType(image::TextureType::T_2D, &image::format::B8_G8_R8_A8, textureWidth, textureHeight, 1, false);
        texture->Allocate();
        auto* out = texture->GetBufferForMipLevel(0);
        const auto pitch = static_cast<size_t>(textureWidth) * BYTES_PER_TEXEL;
        std::memset(out, 0, pitch * textureHeight);
        std::memcpy(out, baked.GetBufferForMipLevel(0), pitch * bakedHeight);

        for (auto& glyph : glyphs)
        {
            glyph.t0 = static_cast<float>(std::round(static_cast<double>(glyph.t0) * bakedHeight) / textureHeight);
            glyph.t1 = static_cast<float>(std::round(static_cast<double>(glyph.t1) * bakedHeight) / textureHeight);
        }

        const auto* src = stock.atlas->GetBufferForMipLevel(0);
        const auto srcPitch = static_cast<size_t>(stock.atlas->GetWidth()) * BYTES_PER_TEXEL;
        for (const auto& placement : placements)
        {
            auto glyph = placement.glyph;
            if (placement.width == 0u)
            {
                glyph.pixelWidth = 0u;
                glyph.pixelHeight = 0u;
                glyph.s0 = glyph.s1 = 1.0f / static_cast<float>(textureWidth);
                glyph.t0 = glyph.t1 = 1.0f / static_cast<float>(textureHeight);
                glyphs.emplace_back(glyph);
                continue;
            }

            for (auto row = 0u; row < placement.height; row++)
            {
                auto* dst = out + (placement.y + row) * pitch + placement.x * BYTES_PER_TEXEL;
                if (sameSize)
                {
                    const auto srcRow = static_cast<size_t>(placement.srcY0) + row;
                    std::memcpy(dst, src + srcRow * srcPitch + static_cast<size_t>(placement.srcX0) * BYTES_PER_TEXEL, placement.width * BYTES_PER_TEXEL);
                    continue;
                }

                for (auto column = 0u; column < placement.width; column++)
                {
                    const auto u = placement.srcX0 + (column + 0.5) * (placement.srcX1 - placement.srcX0) / placement.width - 0.5;
                    const auto v = placement.srcY0 + (row + 0.5) * (placement.srcY1 - placement.srcY0) / placement.height - 0.5;
                    double texel[4];
                    SampleBilinear(*stock.atlas, u, v, texel);
                    auto* d = dst + column * BYTES_PER_TEXEL;
                    for (auto c = 0u; c < 3u; c++)
                        d[c] = static_cast<std::uint8_t>(texel[3] > 0.0 ? std::clamp(std::lround(texel[c] / texel[3]), 0l, 255l) : 0l);
                    d[3] = static_cast<std::uint8_t>(std::clamp(std::lround(texel[3] * 255.0), 0l, 255l));
                }
            }

            if (sameSize)
            {
                const auto spanS = (static_cast<double>(glyph.s1) - glyph.s0) * stockWidth;
                const auto spanT = (static_cast<double>(glyph.t1) - glyph.t0) * stockHeight;
                glyph.s0 = static_cast<float>((placement.x + placement.offsetX) / textureWidth);
                glyph.t0 = static_cast<float>((placement.y + placement.offsetY) / textureHeight);
                glyph.s1 = static_cast<float>((placement.x + placement.offsetX + spanS) / textureWidth);
                glyph.t1 = static_cast<float>((placement.y + placement.offsetY + spanT) / textureHeight);
            }
            else
            {
                glyph.s0 = static_cast<float>(placement.x) / static_cast<float>(textureWidth);
                glyph.t0 = static_cast<float>(placement.y) / static_cast<float>(textureHeight);
                glyph.s1 = static_cast<float>(placement.x + placement.width) / static_cast<float>(textureWidth);
                glyph.t1 = static_cast<float>(placement.y + placement.height) / static_cast<float>(textureHeight);
            }
            glyphs.emplace_back(glyph);
        }

        return texture;
    }

    // The colour (premultiplied by alpha) and alpha of the source texels a destination texel covers, averaged over the
    // area it covers: x0..x1 and y0..y1 in source texels.
    void AreaAverage(
        const std::uint8_t* rgba, const int width, const int height, const double x0, const double y0, const double x1, const double y1, double (&out)[4])
    {
        std::ranges::fill(out, 0.0);
        auto total = 0.0;
        for (auto y = std::max(0, static_cast<int>(std::floor(y0))); y < std::min(height, static_cast<int>(std::ceil(y1))); y++)
        {
            const auto coverY = std::min<double>(y + 1, y1) - std::max<double>(y, y0);
            for (auto x = std::max(0, static_cast<int>(std::floor(x0))); x < std::min(width, static_cast<int>(std::ceil(x1))); x++)
            {
                const auto weight = coverY * (std::min<double>(x + 1, x1) - std::max<double>(x, x0));
                if (weight <= 0.0)
                    continue;
                const auto* texel = rgba + (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
                const auto alpha = texel[3] / 255.0;
                for (auto c = 0u; c < 3u; c++)
                    out[c] += weight * texel[c] * alpha;
                out[3] += weight * alpha;
                total += weight;
            }
        }

        if (total > 0.0)
        {
            for (auto& value : out)
                value /= total;
        }
    }

    // Replaces the texels of a glyph with an RGBA image fitted into its box (pixelWidth x pixelHeight): aspect ratio kept,
    // centred, area-averaged. The glyph's coordinates become the box at the start of the texels it reserved.
    bool ReplaceGlyphTexels(image::Texture& texture, Glyph& glyph, const std::uint8_t* rgba, const int imageWidth, const int imageHeight, std::string& error)
    {
        const auto textureWidth = static_cast<int>(texture.GetWidth());
        const auto textureHeight = static_cast<int>(texture.GetHeight());
        constexpr auto EPSILON = 1e-3;
        const auto x0 = static_cast<int>(std::floor(glyph.s0 * textureWidth + EPSILON));
        const auto y0 = static_cast<int>(std::floor(glyph.t0 * textureHeight + EPSILON));
        const auto x1 = std::min(textureWidth, static_cast<int>(std::ceil(glyph.s1 * textureWidth - EPSILON)));
        const auto y1 = std::min(textureHeight, static_cast<int>(std::ceil(glyph.t1 * textureHeight - EPSILON)));
        const int boxWidth = glyph.pixelWidth;
        const int boxHeight = glyph.pixelHeight;
        if (boxWidth == 0 || boxHeight == 0 || x0 < 0 || y0 < 0 || x1 - x0 < boxWidth || y1 - y0 < boxHeight)
        {
            error = std::format("glyph {} has no texels to replace", glyph.letter);
            return false;
        }

        auto* buf = texture.GetBufferForMipLevel(0);
        const auto pitch = static_cast<size_t>(textureWidth) * BYTES_PER_TEXEL;
        for (auto y = y0; y < y1; y++)
            std::memset(buf + static_cast<size_t>(y) * pitch + static_cast<size_t>(x0) * BYTES_PER_TEXEL, 0, static_cast<size_t>(x1 - x0) * BYTES_PER_TEXEL);

        const auto scale = std::min(static_cast<double>(boxWidth) / imageWidth, static_cast<double>(boxHeight) / imageHeight);
        const auto width = std::clamp(static_cast<int>(std::lround(imageWidth * scale)), 1, boxWidth);
        const auto height = std::clamp(static_cast<int>(std::lround(imageHeight * scale)), 1, boxHeight);
        const auto left = x0 + (boxWidth - width) / 2;
        const auto top = y0 + (boxHeight - height) / 2;
        const auto stepX = static_cast<double>(imageWidth) / width;
        const auto stepY = static_cast<double>(imageHeight) / height;
        for (auto y = 0; y < height; y++)
        {
            for (auto x = 0; x < width; x++)
            {
                double texel[4];
                AreaAverage(rgba, imageWidth, imageHeight, x * stepX, y * stepY, (x + 1) * stepX, (y + 1) * stepY, texel);
                // The image is RGBA; the atlas is B8G8R8A8.
                auto* d = buf + static_cast<size_t>(top + y) * pitch + static_cast<size_t>(left + x) * BYTES_PER_TEXEL;
                for (auto c = 0u; c < 3u; c++)
                    d[2u - c] = static_cast<std::uint8_t>(texel[3] > 0.0 ? std::clamp(std::lround(texel[c] / texel[3]), 0l, 255l) : 0l);
                d[3] = static_cast<std::uint8_t>(std::clamp(std::lround(texel[3] * 255.0), 0l, 255l));
            }
        }

        glyph.s0 = static_cast<float>(x0) / static_cast<float>(textureWidth);
        glyph.t0 = static_cast<float>(y0) / static_cast<float>(textureHeight);
        glyph.s1 = static_cast<float>(x0 + boxWidth) / static_cast<float>(textureWidth);
        glyph.t1 = static_cast<float>(y0 + boxHeight) / static_cast<float>(textureHeight);
        return true;
    }

    // How a replacement font that differs from its stock font is reported (see CheckAgainstStock).
    enum class MetricsCheck : std::uint8_t
    {
        OFF,
        WARN,
        FAIL, // "error" in the JSON
    };

    // The options of the Xbox 360 font JSON beyond the IW5 ones.
    struct FontOptions
    {
        std::optional<std::string> keepGlyphsFrom;
        std::optional<std::string> fitWidthTo;
        float glyphScale = 1.0f;
        bool centerScaled = false;
        int keptGlyphsOffsetY = 0;
        std::vector<std::pair<unsigned, std::string>> glyphImages;
        std::optional<std::string> alignTo;
        std::string matchAdvanceOf;
        std::optional<std::string> fallbackFile;
        MetricsCheck metricsCheck = MetricsCheck::WARN;
    };

    // The glyph order of the stock fonts: 0x20 to 0x7F first, at their index (the game looks them up directly), then the
    // others in ascending order (looked up by binary search).
    void SortGlyphs(std::vector<Glyph>& glyphs)
    {
        const auto key = [](const Glyph& glyph)
        {
            const auto direct = glyph.letter >= REQUIRED_GLYPH_START && glyph.letter <= LAST_DIRECT_GLYPH;
            return std::make_pair(!direct, glyph.letter);
        };
        std::ranges::stable_sort(glyphs,
                                 [&key](const Glyph& a, const Glyph& b)
                                 {
                                     return key(a) < key(b);
                                 });
    }

    std::optional<StockGlyphs> LoadStockGlyphs(const std::string& stockFontName, const StockUse use, ISearchPath& searchPath, std::string& error)
    {
        auto stock = LoadStockGlyphsFromZone(stockFontName, use, error);
        if (!stock)
            stock = LoadStockGlyphsFromDump(stockFontName, use, searchPath, error);
        if (!stock)
            error = std::format(R"(cannot find stock font "{}" in a loaded zone or as a dump on the search path)", stockFontName);
        return stock;
    }

    bool IsWidthFitLetter(const unsigned letter)
    {
        return (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9');
    }

    // The height to render the TrueType glyphs at for their average advance over A-Z, a-z and 0-9 (those both fonts have)
    // to equal the stock font's. Nullopt and an error when the fonts have none of these characters in common.
    std::optional<float> FitRenderHeight(const unsigned char* fontData, const unsigned pixelHeight, const StockGlyphs& stock, std::string& error)
    {
        stbtt_fontinfo f;
        if (!stbtt_InitFont(&f, fontData, 0))
        {
            error = "cannot read the TrueType file";
            return std::nullopt;
        }

        const auto scale = stbtt_ScaleForPixelHeight(&f, static_cast<float>(pixelHeight));
        auto stockSum = 0.0;
        auto fontSum = 0.0;
        for (const auto& glyph : stock.glyphs)
        {
            if (!IsWidthFitLetter(glyph.letter))
                continue;
            const auto index = stbtt_FindGlyphIndex(&f, glyph.letter);
            if (index <= 0)
                continue;
            int advance, lsb;
            stbtt_GetGlyphHMetrics(&f, index, &advance, &lsb);
            stockSum += glyph.dx;
            fontSum += scale * static_cast<double>(advance);
        }

        if (stockSum <= 0.0 || fontSum <= 0.0)
        {
            error = "the fonts have none of A-Z, a-z and 0-9 in common";
            return std::nullopt;
        }

        return static_cast<float>(pixelHeight * stockSum / fontSum);
    }

    XAssetInfo<Image>* CreateFontImage(const std::string& name, const image::Texture& texture, MemoryManager& memory, AssetCreationContext& context)
    {
        const auto fetch = image::xenos::CreateFetchConstant(texture);
        if (!fetch)
            return nullptr;

        std::vector<std::uint8_t> pixels, mips;
        std::string error;
        if (!image::xenos::CreateTextureMemory(*fetch, texture, pixels, mips, error))
        {
            con::error("Cannot create the image of font material \"{}\": {}", name, error);
            return nullptr;
        }
        pixels.insert(pixels.end(), mips.begin(), mips.end());
        const auto record = image::iw5xenon::CreateGfxImageRecord(*fetch, static_cast<std::uint32_t>(pixels.size()), {});

        auto* image = memory.Alloc<Image>();
        std::memset(image, 0, sizeof(*image));
        image->name = memory.Dup(name.c_str());
        std::memcpy(image->opaque00To38, record.data(), sizeof(image->opaque00To38));
        image->selectorBytePlus39 = record[0x39u];
        std::memcpy(image->opaque3ATo3B, &record[0x3Au], sizeof(image->opaque3ATo3B));
        image->byteCountPlus3C = static_cast<std::uint32_t>(pixels.size());
        std::memcpy(image->opaque40To47, &record[0x40u], sizeof(image->opaque40To47));
        image->pixels = memory.Alloc<std::uint8_t>(pixels.size());
        std::memcpy(image->pixels, pixels.data(), pixels.size());

        return context.AddAsset<AssetImage>(name, image);
    }

    IW5::JsonStateBitsTableEntry FontStateBits(const bool glow)
    {
        IW5::JsonStateBitsTableEntry entry{};
        entry.srcBlendRgb = IW5::GFXS_BLEND_SRCALPHA;
        entry.dstBlendRgb = glow ? IW5::GFXS_BLEND_ONE : IW5::GFXS_BLEND_INVSRCALPHA;
        entry.blendOpRgb = IW5::GFXS_BLENDOP_ADD;
        entry.alphaTest = IW5::JsonAlphaTest::GT0;
        entry.cullFace = IW5::JsonCullFace::BACK;
        entry.srcBlendAlpha = IW5::GFXS_BLEND_ONE;
        entry.dstBlendAlpha = glow ? IW5::GFXS_BLEND_ONE : IW5::GFXS_BLEND_ZERO;
        // Both stock font materials keep alpha blending disabled; the glow only writes its alpha factors.
        entry.blendOpAlpha = IW5::GFXS_BLENDOP_DISABLED;
        entry.colorWriteRgb = true;
        entry.colorWriteAlpha = true;
        entry.gammaWrite = false;
        entry.polymodeLine = false;
        entry.depthWrite = false;
        entry.depthTest = IW5::JsonDepthTest::DISABLED;
        entry.polygonOffset = IW5::GFXS_POLYGON_OFFSET_0;
        return entry;
    }

    XAssetInfo<Material>*
        CreateFontMaterial(const std::string& name, const bool glow, XAssetInfo<Image>* image, MemoryManager& memory, AssetCreationContext& context)
    {
        auto* material = memory.Alloc<Material>();
        std::memset(material, 0, sizeof(*material));
        material->name = memory.Dup(name.c_str());
        AssetRegistration<AssetMaterial> registration(name, material);

        material->sortKey = FONT_SORT_KEY;
        material->textureAtlasRowCount = 1u;
        material->textureAtlasColumnCount = 1u;
        for (auto i = 0u; i < material::IW5XENON_TECHNIQUE_COUNT; i++)
            material->stateBitsEntry[i] = i == TECHNIQUE_UNLIT ? 0u : 0xFFu;
        material->stateFlags = STATE_FLAGS_CULL_BACK;
        material->cameraRegion = CAMERA_REGION_NONE;

        auto* techniqueSet = context.LoadDependency<AssetTechniqueSet>("2d");
        if (!techniqueSet)
        {
            con::error("Cannot create font material \"{}\": could not find technique set \"2d\"", name);
            return nullptr;
        }
        material->techniqueSet = techniqueSet->Asset();
        registration.AddDependency(techniqueSet);

        material->stateBitsCount = 1u;
        material->states = memory.Alloc<MaterialStateBits>(1u);
        auto& states = material->states[0];
        std::string error;
        material::EncodeStateBitsIW5Xenon(FontStateBits(glow), states.loadBits[0], states.loadBits[1], error);
        states.loadBits[1] |= INACTIVE_STENCIL_FUNCTIONS;

        material->textureCount = 1u;
        material->textures = memory.Alloc<MaterialTextureDef>(1u);
        auto& texture = material->textures[0];
        texture.nameHash = IW5::Common::R_HashString("colorMap");
        texture.nameStart = 'c';
        texture.nameEnd = 'p';
        texture.samplerState = material::EncodeSamplerStateIW5Xenon(IW5::JsonSamplerState{
            .filter = IW5::TEXTURE_FILTER_LINEAR,
            .mipMap = IW5::SAMPLER_MIPMAP_ENUM_DISABLED,
            .clampU = true,
            .clampV = true,
            .clampW = true,
        });
        texture.semantic = IW5::TS_2D;
        texture.u.image = image->Asset();
        registration.AddDependency(image);

        return context.AddAsset(std::move(registration));
    }

    // The letters of 0x21-0xFF the TrueType file has no glyph for.
    std::vector<unsigned> MissingLetters(const unsigned char* fontData)
    {
        std::vector<unsigned> missing;
        stbtt_fontinfo f;
        if (!stbtt_InitFont(&f, fontData, 0))
            return missing;
        for (auto letter = REQUIRED_GLYPH_START + 1; letter <= OPTIONAL_GLYPH_END_INCLUSIVE; letter++)
        {
            if (stbtt_FindGlyphIndex(&f, letter) <= 0)
                missing.emplace_back(static_cast<unsigned>(letter));
        }
        return missing;
    }

    std::string LetterList(const std::vector<unsigned>& letters, const size_t limit = 24u)
    {
        std::string text;
        for (auto i = 0u; i < letters.size() && i < limit; i++)
        {
            if (!text.empty())
                text += ' ';
            const auto letter = letters[i];
            text += letter > 0x20 && letter < 0x7F ? std::string(1, static_cast<char>(letter)) : std::format("0x{:02X}", letter);
        }
        if (letters.size() > limit)
            text += std::format(" (+{} more)", letters.size() - limit);
        return text;
    }

    // Bakes the letters the main file lacks from the fallback file at the same render height and offset, and stacks
    // its texels below the main atlas. The main glyphs keep their texels; t coordinates follow the taller texture.
    // Letters the fallback lacks too go to stillMissing. nullptr when no letter was added or the baking failed.
    std::unique_ptr<image::Texture> AddFallbackGlyphs(const image::Texture& baked,
                                                      std::vector<Glyph>& glyphs,
                                                      const unsigned char* fallbackData,
                                                      const std::vector<unsigned>& letters,
                                                      const float renderHeight,
                                                      const int yOffset,
                                                      std::vector<unsigned>& stillMissing)
    {
        std::vector<Glyph> extra;
        const auto fallbackMissing = MissingLetters(fallbackData);
        for (const auto letter : letters)
        {
            if (std::ranges::find(fallbackMissing, letter) != fallbackMissing.end())
            {
                stillMissing.emplace_back(letter);
                continue;
            }
            Glyph glyph{};
            glyph.letter = static_cast<decltype(Glyph::letter)>(letter);
            extra.emplace_back(glyph);
        }
        // Nothing to add (the fallback lacks them all): the caller keeps the main atlas.
        if (extra.empty())
            return nullptr;

        const auto fallback = font::BakeAlphaTextureAtHeight(fallbackData, renderHeight, yOffset, extra);
        if (!fallback || fallback->GetWidth() != baked.GetWidth())
            return nullptr;

        const auto width = baked.GetWidth();
        const auto topHeight = baked.GetHeight();
        const auto height = topHeight + fallback->GetHeight();
        auto texture = image::Texture::CreateForType(image::TextureType::T_2D, &image::format::A8, width, height, 1, false);
        texture->Allocate();
        std::memcpy(texture->GetBufferForMipLevel(0), baked.GetBufferForMipLevel(0), static_cast<size_t>(width) * topHeight);
        std::memcpy(texture->GetBufferForMipLevel(0) + static_cast<size_t>(width) * topHeight,
                    fallback->GetBufferForMipLevel(0),
                    static_cast<size_t>(width) * fallback->GetHeight());

        const auto top = static_cast<float>(topHeight) / static_cast<float>(height);
        const auto bottom = static_cast<float>(fallback->GetHeight()) / static_cast<float>(height);
        for (auto& glyph : glyphs)
        {
            glyph.t0 *= top;
            glyph.t1 *= top;
        }
        for (auto& e : extra)
        {
            e.t0 = top + e.t0 * bottom;
            e.t1 = top + e.t1 * bottom;
            for (auto& glyph : glyphs)
            {
                if (glyph.letter == e.letter)
                    glyph = e;
            }
        }
        return texture;
    }

    // Moves the TrueType glyphs (0x20 and above) by dy pixels. False when a glyph would leave the int8 range.
    bool MoveGlyphs(std::vector<Glyph>& glyphs, const int dy)
    {
        for (const auto& glyph : glyphs)
        {
            if (glyph.letter >= REQUIRED_GLYPH_START && !font::FitsIn<decltype(Glyph::y0)>(glyph.y0 + dy))
                return false;
        }
        for (auto& glyph : glyphs)
        {
            if (glyph.letter >= REQUIRED_GLYPH_START)
                glyph.y0 = static_cast<decltype(Glyph::y0)>(glyph.y0 + dy);
        }
        return true;
    }

    // Gives the listed characters the stock advance and centres their ink in it. Returns the characters the stock
    // font or the compiled font lacks.
    std::vector<unsigned> MatchAdvances(std::vector<Glyph>& glyphs, const StockGlyphs& stock, const std::string& characters)
    {
        std::vector<unsigned> skipped;
        for (const auto c : characters)
        {
            const auto letter = static_cast<unsigned char>(c);
            const auto* reference = font::FindGlyph(stock.glyphs, letter);
            const auto glyph = std::ranges::find_if(glyphs,
                                                    [letter](const Glyph& g)
                                                    {
                                                        return g.letter == letter;
                                                    });
            if (!reference || glyph == glyphs.end())
            {
                skipped.emplace_back(letter);
                continue;
            }
            glyph->dx = reference->dx;
            const auto x0 = (static_cast<int>(reference->dx) - static_cast<int>(glyph->pixelWidth)) / 2;
            glyph->x0 = static_cast<decltype(Glyph::x0)>(std::clamp(x0, -128, 127));
        }
        return skipped;
    }

    std::string MetricsLine(const font::FontMetrics& m)
    {
        auto digits = 0;
        for (const auto d : m.digitAdvance)
            digits += d;
        return std::format("capTop {} capBottom {} lineTop {} lineBottom {} digits {} upper {} lower {} space {}",
                           m.capTop,
                           m.capBottom,
                           m.lineTop,
                           m.lineBottom,
                           digits,
                           m.upperAdvanceSum,
                           m.lowerAdvanceSum,
                           m.spaceAdvance);
    }

    // Compares the compiled TrueType glyphs with the stock font they replace and reports each rule they break with a
    // stable code. Returns false when the font must not be written: a letter of 0x21-0x7E with ink in the stock font has
    // none in the compiled one (always, unless the check is off), or any rule with "metricsCheck": "error".
    bool CheckAgainstStock(const Font& font, const std::vector<Glyph>& glyphs, const StockGlyphs& stock, const std::string& stockName, const MetricsCheck mode)
    {
        if (mode == MetricsCheck::OFF)
            return true;

        std::vector<Glyph> ours, theirs;
        for (const auto& g : glyphs)
            if (g.letter >= REQUIRED_GLYPH_START)
                ours.emplace_back(g);
        for (const auto& g : stock.glyphs)
            if (g.letter >= REQUIRED_GLYPH_START)
                theirs.emplace_back(g);
        const auto a = font::MeasureFontMetrics(ours);
        const auto b = font::MeasureFontMetrics(theirs);
        con::info(R"(Font "{}": {} (stock "{}": {}))", font.fontName, MetricsLine(a), stockName, MetricsLine(b));

        auto ok = true;
        auto rules = 0u;
        const auto report = [&](const std::string_view code, const std::string& text)
        {
            rules++;
            if (mode == MetricsCheck::FAIL)
            {
                con::error(R"([font.{}] Font "{}": {})", code, font.fontName, text);
                ok = false;
            }
            else
                con::warn(R"([font.{}] Font "{}": {})", code, font.fontName, text);
        };

        std::vector<unsigned> empty;
        for (const auto& reference : theirs)
        {
            if (reference.letter < 0x21 || reference.letter > 0x7E || !font::HasInk(&reference))
                continue;
            if (!font::HasInk(font::FindGlyph(ours, reference.letter)))
                empty.emplace_back(reference.letter);
        }
        if (!empty.empty())
        {
            con::error(R"([font.emptyGlyph] Font "{}": no ink for {} (stock "{}" has them). Use "fallbackFile" or another typeface.)",
                       font.fontName,
                       LetterList(empty),
                       stockName);
            ok = false;
        }

        if (a.hasCaps && b.hasCaps)
        {
            if (std::abs(a.capBottom - b.capBottom) > 1)
                report("capBottom",
                       std::format(R"(capitals end {} px {} than in stock ({}, stock {}); text sits {}. Use "alignTo".)",
                                   std::abs(a.capBottom - b.capBottom),
                                   a.capBottom > b.capBottom ? "lower" : "higher",
                                   a.capBottom,
                                   b.capBottom,
                                   a.capBottom > b.capBottom ? "low" : "high"));
            const auto capTolerance = std::max(1, static_cast<int>(std::lround(0.05 * font.pixelHeight)));
            if (std::abs(a.capTop - b.capTop) > capTolerance)
                report("capTop", std::format("capitals start at {} (stock {}); cap height {} against {}.", a.capTop, b.capTop, a.capBottom - a.capTop, b.capBottom - b.capTop));
        }
        if (a.lineBottom > b.lineBottom + 1)
            report("lineBottom", std::format("glyphs reach {} px below stock ({}, stock {}); rows sized for stock clip them.", a.lineBottom - b.lineBottom, a.lineBottom, b.lineBottom));
        if (a.lineTop < b.lineTop - 1)
            report("lineTop", std::format("glyphs reach {} px above stock ({}, stock {}).", b.lineTop - a.lineTop, a.lineTop, b.lineTop));

        std::vector<unsigned> digits;
        for (auto d = 0; d < 10; d++)
            if (a.hasDigit[d] && b.hasDigit[d] && std::abs(a.digitAdvance[d] - b.digitAdvance[d]) > 1)
                digits.emplace_back(static_cast<unsigned>('0' + d));
        if (!digits.empty())
            report("advance",
                   std::format(R"(digit advances differ from stock by more than 1 px ({}); right-aligned and fixed-layout numbers move. Use "matchAdvanceOf".)",
                               LetterList(digits)));
        const auto percent = [](const int x, const int y)
        {
            return y ? std::lround(100.0 * (x - y) / y) : 0L;
        };
        if (b.upperAdvanceSum && std::abs(percent(a.upperAdvanceSum, b.upperAdvanceSum)) > 10)
            report("width", std::format("capitals are {}% {} than stock ({}, stock {}).", std::abs(percent(a.upperAdvanceSum, b.upperAdvanceSum)), a.upperAdvanceSum < b.upperAdvanceSum ? "narrower" : "wider", a.upperAdvanceSum, b.upperAdvanceSum));
        if (b.lowerAdvanceSum && std::abs(percent(a.lowerAdvanceSum, b.lowerAdvanceSum)) > 10)
            report("width", std::format("lower case is {}% {} than stock ({}, stock {}).", std::abs(percent(a.lowerAdvanceSum, b.lowerAdvanceSum)), a.lowerAdvanceSum < b.lowerAdvanceSum ? "narrower" : "wider", a.lowerAdvanceSum, b.lowerAdvanceSum));
        if (std::abs(a.spaceAdvance - b.spaceAdvance) > 1)
            report("space", std::format("space advance {} (stock {}).", a.spaceAdvance, b.spaceAdvance));

        if (rules && mode == MetricsCheck::WARN)
            con::warn(R"(Font "{}": {} metric difference(s) from stock "{}"; set "metricsCheck": "error" to refuse them or "off" to silence them)", font.fontName, rules, stockName);
        return ok;
    }

    class FontCompiler final : public AssetCreator<AssetFont>
    {
    public:
        FontCompiler(MemoryManager& memory, ISearchPath& searchPath)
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
                if (jRoot.at("_type") != "font" || jRoot.at("_version") != 1u)
                {
                    con::error(R"(Tried to load font "{}" but did not find expected type font of version 1)", assetName);
                    return AssetCreationResult::Failure();
                }
                // The Xbox 360 font is the IW5 one: its JSON is the IW5 font JSON.
                if (jRoot.at("_game") != "iw5")
                {
                    con::error(R"(Tried to load font "{}" but "_game" did not have expected value iw5)", assetName);
                    return AssetCreationResult::Failure();
                }

                const auto jFont = jRoot.get<IW5::JsonFont>();
                if (!std::holds_alternative<IW5::JsonFileFont>(jFont.font))
                    return AssetCreationResult::NoAction();

                FontOptions options;
                if (jRoot.contains("keepGlyphsFrom"))
                    options.keepGlyphsFrom = jRoot.at("keepGlyphsFrom").get<std::string>();
                if (jRoot.contains("fitWidthTo"))
                    options.fitWidthTo = jRoot.at("fitWidthTo").get<std::string>();
                options.glyphScale = jRoot.value("glyphScale", 1.0f);
                options.centerScaled = jRoot.value("centerScaled", false);
                options.keptGlyphsOffsetY = jRoot.value("keptGlyphsOffsetY", 0);
                if (!(options.glyphScale > 0.0f))
                {
                    con::error(R"(Font "{}": "glyphScale" must be greater than 0)", assetName);
                    return AssetCreationResult::Failure();
                }
                if (jRoot.contains("alignTo"))
                    options.alignTo = jRoot.at("alignTo").get<std::string>();
                options.matchAdvanceOf = jRoot.value("matchAdvanceOf", std::string());
                if (jRoot.contains("fallbackFile"))
                    options.fallbackFile = jRoot.at("fallbackFile").get<std::string>();
                const auto metricsCheck = jRoot.value("metricsCheck", std::string("warn"));
                if (metricsCheck == "off")
                    options.metricsCheck = MetricsCheck::OFF;
                else if (metricsCheck == "error")
                    options.metricsCheck = MetricsCheck::FAIL;
                else if (metricsCheck != "warn")
                {
                    con::error(R"(Font "{}": "metricsCheck" must be "warn", "error" or "off")", assetName);
                    return AssetCreationResult::Failure();
                }
                if (options.alignTo && options.centerScaled)
                {
                    con::error(R"(Font "{}": "alignTo" replaces "centerScaled"; give only one)", assetName);
                    return AssetCreationResult::Failure();
                }
                if (!options.matchAdvanceOf.empty() && !options.alignTo && !options.keepGlyphsFrom)
                {
                    con::error(R"(Font "{}": "matchAdvanceOf" needs a stock font ("alignTo" or "keepGlyphsFrom"))", assetName);
                    return AssetCreationResult::Failure();
                }
                if (jRoot.contains("glyphImages"))
                {
                    for (const auto& [key, value] : jRoot.at("glyphImages").items())
                    {
                        unsigned letter = 0u;
                        const auto [end, ec] = std::from_chars(key.data(), key.data() + key.size(), letter);
                        if (ec != std::errc() || end != key.data() + key.size() || letter > 0xFFFFu)
                        {
                            con::error(R"(Font "{}": "glyphImages" key "{}" is not a codepoint)", assetName, key);
                            return AssetCreationResult::Failure();
                        }
                        options.glyphImages.emplace_back(letter, value.get<std::string>());
                    }
                }

                if (CreateFontFromJson(std::get<IW5::JsonFileFont>(jFont.font), options, *font, registration, context))
                    return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
            }
            catch (const json::exception& e)
            {
                con::error("Failed to parse json of font: {}", e.what());
            }

            return AssetCreationResult::Failure();
        }

    private:
        bool CreateFontFromJson(const IW5::JsonFileFont& jFont,
                                const FontOptions& options,
                                Font& font,
                                AssetRegistration<AssetFont>& registration,
                                AssetCreationContext& context) const
        {
            const auto& keepGlyphsFrom = options.keepGlyphsFrom;
            const auto& fitWidthTo = options.fitWidthTo;
            const auto glyphScale = options.glyphScale;
            const auto fontSize = jFont.fontSize.value_or(DEFAULT_FONT_SIZE);
            const auto yOffset = jFont.yOffset.value_or(DEFAULT_Y_OFFSET);
            font.pixelHeight = static_cast<decltype(Font::pixelHeight)>(fontSize);

            if (!utils::StringEqualsIgnoreCase(fs::path(jFont.file).extension().string(), ".ttf"))
            {
                PrintError(font, std::format("Only ttf files are supported: {}", jFont.file));
                return false;
            }

            const auto fontFile = m_search_path.Open(jFont.file);
            if (!fontFile.IsOpen())
            {
                PrintError(font, std::format("Failed to open font file: {}", jFont.file));
                return false;
            }

            std::vector<unsigned char> fontData(static_cast<size_t>(fontFile.m_length));
            fontFile.m_stream->read(reinterpret_cast<char*>(fontData.data()), fontFile.m_length);

            std::vector<Glyph> glyphs;
            for (auto letter = REQUIRED_GLYPH_START; letter <= OPTIONAL_GLYPH_END_INCLUSIVE; letter++)
            {
                Glyph glyph{};
                glyph.letter = static_cast<decltype(Glyph::letter)>(letter);
                glyphs.emplace_back(glyph);
            }

            auto renderHeight = static_cast<float>(fontSize);
            if (fitWidthTo)
            {
                std::string error;
                const auto stock = LoadStockGlyphs(*fitWidthTo, StockUse::METRICS, m_search_path, error);
                const auto fitted = stock ? FitRenderHeight(fontData.data(), fontSize, *stock, error) : std::nullopt;
                if (!fitted)
                {
                    PrintError(font, std::format(R"(cannot fit widths to stock font "{}": {})", *fitWidthTo, error));
                    return false;
                }
                renderHeight = *fitted;
                con::info(R"(Font "{}": glyphs rendered at height {:.3f} (scale {:.4f}) to fit the widths of "{}")",
                          font.fontName,
                          renderHeight,
                          renderHeight / static_cast<float>(fontSize),
                          *fitWidthTo);
            }
            if (glyphScale != 1.0f)
            {
                renderHeight *= glyphScale;
                con::info(R"(Font "{}": glyphs rendered at height {:.3f} (scale {:.4f}) with glyphScale {})",
                          font.fontName,
                          renderHeight,
                          renderHeight / static_cast<float>(fontSize),
                          glyphScale);
            }

            auto bakedYOffset = yOffset;
            if (options.centerScaled)
            {
                const auto shift = -static_cast<int>(std::lround((static_cast<float>(fontSize) - renderHeight) / 2.0f));
                bakedYOffset += shift;
                con::info(R"(Font "{}": glyphs moved by {} pixels to centre them in the line)", font.fontName, shift);
            }

            auto texture = font::BakeAlphaTextureAtHeight(fontData.data(), renderHeight, bakedYOffset, glyphs);
            if (!texture)
            {
                PrintError(font,
                           std::format("Failed to bake font alpha texture: {} (a glyph may be too large for the font format: offsets -128..127, sizes "
                                       "and advances 0..255; check fontSize)",
                                       jFont.file));
                return false;
            }

            // Letters the TrueType file lacks: baked from the fallback file, or reported.
            auto missing = MissingLetters(fontData.data());
            if (options.fallbackFile && !missing.empty())
            {
                const auto fallbackFile = m_search_path.Open(*options.fallbackFile);
                if (!fallbackFile.IsOpen())
                {
                    PrintError(font, std::format("Failed to open fallback font file: {}", *options.fallbackFile));
                    return false;
                }
                std::vector<unsigned char> fallbackData(static_cast<size_t>(fallbackFile.m_length));
                fallbackFile.m_stream->read(reinterpret_cast<char*>(fallbackData.data()), fallbackFile.m_length);

                std::vector<unsigned> stillMissing;
                auto merged = AddFallbackGlyphs(*texture, glyphs, fallbackData.data(), missing, renderHeight, bakedYOffset, stillMissing);
                if (merged)
                {
                    std::vector<unsigned> baked;
                    std::ranges::copy_if(missing,
                                         std::back_inserter(baked),
                                         [&stillMissing](const unsigned letter)
                                         {
                                             return std::ranges::find(stillMissing, letter) == stillMissing.end();
                                         });
                    con::info(R"(Font "{}": {} glyph(s) baked from fallback "{}": {})", font.fontName, baked.size(), *options.fallbackFile, LetterList(baked));
                    texture = std::move(merged);
                }
                else if (stillMissing.size() != missing.size())
                {
                    PrintError(font, std::format("Failed to bake the fallback glyphs from {}", *options.fallbackFile));
                    return false;
                }
                missing = std::move(stillMissing);
            }
            std::vector<unsigned> missingPrintable;
            std::ranges::copy_if(missing,
                                 std::back_inserter(missingPrintable),
                                 [](const unsigned letter)
                                 {
                                     return letter <= 0x7E;
                                 });
            if (!missingPrintable.empty())
                con::warn(R"([font.missingGlyph] Font "{}": {} has no glyph for {}; they draw as gaps. Use "fallbackFile" or another typeface.)",
                          font.fontName,
                          options.fallbackFile ? std::format("{} (and its fallback)", jFont.file) : jFont.file,
                          LetterList(missingPrintable));
            if (missing.size() > missingPrintable.size())
                con::info(R"(Font "{}": {} letter(s) of 0x80-0xFF have no glyph)", font.fontName, missing.size() - missingPrintable.size());

            if (options.alignTo || !options.matchAdvanceOf.empty())
            {
                const auto& referenceName = options.alignTo ? *options.alignTo : *options.keepGlyphsFrom;
                std::string error;
                const auto reference = LoadStockGlyphs(referenceName, StockUse::METRICS, m_search_path, error);
                if (!reference)
                {
                    PrintError(font, std::format("cannot read the metrics of stock font \"{}\": {}", referenceName, error));
                    return false;
                }
                if (options.alignTo)
                {
                    std::vector<Glyph> theirs;
                    for (const auto& g : reference->glyphs)
                        if (g.letter >= REQUIRED_GLYPH_START)
                            theirs.emplace_back(g);
                    const auto ours = font::MeasureFontMetrics(glyphs);
                    const auto target = font::MeasureFontMetrics(theirs);
                    if (!ours.hasCaps || !target.hasCaps)
                    {
                        PrintError(font, std::format(R"("alignTo": the font or stock "{}" has none of the capitals {} with ink)", referenceName, font::FLAT_CAPITALS));
                        return false;
                    }
                    const auto dy = target.capBottom - ours.capBottom;
                    if (!MoveGlyphs(glyphs, dy))
                    {
                        PrintError(font, std::format(R"("alignTo": moving the glyphs by {} px leaves the font format's range)", dy));
                        return false;
                    }
                    con::info(R"(Font "{}": glyphs moved by {} px so the capitals end where stock "{}" ends them ({}))", font.fontName, dy, referenceName, target.capBottom);
                }
                if (!options.matchAdvanceOf.empty())
                {
                    const auto skipped = MatchAdvances(glyphs, *reference, options.matchAdvanceOf);
                    if (!skipped.empty())
                        con::warn(R"([font.matchAdvance] Font "{}": "matchAdvanceOf" skipped {} (not in both fonts))", font.fontName, LetterList(skipped));
                }
            }
            {
                image::TextureConverter converter(texture.get(), &image::format::B8_G8_R8_A8);
                converter.SetColorFill(true, true, true);
                texture = converter.Convert();
            }

            if (keepGlyphsFrom)
            {
                std::string error;
                auto stock = LoadStockGlyphs(*keepGlyphsFrom, StockUse::KEEP_GLYPHS, m_search_path, error);
                if (!stock)
                {
                    PrintError(font, std::format("cannot keep glyphs: {}", error));
                    return false;
                }
                if (stock->atlas)
                    texture = AddStockGlyphs(*texture, glyphs, *stock, font.pixelHeight, error);
                if (!stock->atlas || !texture)
                {
                    PrintError(font, std::format(R"(cannot keep glyphs from stock font "{}": {})", *keepGlyphsFrom, error));
                    return false;
                }
                if (stock->glyphs.empty())
                    con::warn(R"(Font "{}": stock font "{}" has no glyphs below 0x20 to keep)", font.fontName, *keepGlyphsFrom);
                for (auto& glyph : glyphs)
                {
                    if (glyph.letter < REQUIRED_GLYPH_START)
                        glyph.y0 = static_cast<std::int8_t>(std::clamp(glyph.y0 + options.keptGlyphsOffsetY, -128, 127));
                }
                SortGlyphs(glyphs);
            }

            for (const auto& [letter, imageFileName] : options.glyphImages)
            {
                const auto glyph = std::ranges::find_if(glyphs,
                                                        [letter](const Glyph& g)
                                                        {
                                                            return g.letter == letter;
                                                        });
                if (glyph == glyphs.end())
                {
                    PrintError(font, std::format("glyph image \"{}\": the font has no glyph {}", imageFileName, letter));
                    return false;
                }

                const auto imageFile = m_search_path.Open(imageFileName);
                if (!imageFile.IsOpen())
                {
                    PrintError(font, std::format("cannot open glyph image \"{}\"", imageFileName));
                    return false;
                }
                std::vector<stbi_uc> imageData(static_cast<size_t>(imageFile.m_length));
                imageFile.m_stream->read(reinterpret_cast<char*>(imageData.data()), imageFile.m_length);
                int imageWidth, imageHeight, channels;
                const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> rgba(
                    stbi_load_from_memory(imageData.data(), static_cast<int>(imageData.size()), &imageWidth, &imageHeight, &channels, 4), stbi_image_free);
                if (!rgba)
                {
                    PrintError(font, std::format("cannot decode glyph image \"{}\": {}", imageFileName, stbi_failure_reason()));
                    return false;
                }

                std::string error;
                if (!ReplaceGlyphTexels(*texture, *glyph, rgba.get(), imageWidth, imageHeight, error))
                {
                    PrintError(font, std::format("glyph image \"{}\": {}", imageFileName, error));
                    return false;
                }
            }

            // The stock font this one replaces: "alignTo" or "keepGlyphsFrom", else the font of the same name in a loaded
            // zone. "fitWidthTo" is only a width target and can name any font, so it is not compared against.
            {
                std::optional<std::string> stockName = options.alignTo ? options.alignTo : options.keepGlyphsFrom;
                std::string error;
                std::optional<StockGlyphs> stock;
                if (stockName)
                    stock = LoadStockGlyphs(*stockName, StockUse::METRICS, m_search_path, error);
                else if ((stock = LoadStockGlyphsFromZone(font.fontName, StockUse::METRICS, error)))
                    stockName = font.fontName;
                if (stock)
                {
                    if (!CheckAgainstStock(font, glyphs, *stock, *stockName, options.metricsCheck))
                        return false;
                }
                else if (options.metricsCheck != MetricsCheck::OFF)
                    con::info(R"(Font "{}": no stock font to compare with (name one with "alignTo" or load the zone that has it))", font.fontName);
            }

            font.glyphCount = static_cast<decltype(Font::glyphCount)>(glyphs.size());
            font.glyphs = m_memory.Alloc<Glyph>(glyphs.size());
            std::memcpy(font.glyphs, glyphs.data(), glyphs.size() * sizeof(Glyph));

            const auto materialName = jFont.generatedMaterialName.value_or(font.fontName);
            auto* image = CreateFontImage(materialName, *texture, m_memory, context);
            if (!image)
            {
                PrintError(font, "Failed to create the font image");
                return false;
            }

            auto* fontMaterial = CreateFontMaterial(materialName, false, image, m_memory, context);
            if (!fontMaterial)
                return false;
            font.material = fontMaterial->Asset();
            registration.AddDependency(fontMaterial);

            const auto glowMaterialName = jFont.generatedGlowMaterialName.value_or(std::format("{}_glow", materialName));
            auto* fontGlowMaterial = CreateFontMaterial(glowMaterialName, true, image, m_memory, context);
            if (!fontGlowMaterial)
                return false;
            font.glowMaterial = fontGlowMaterial->Asset();
            registration.AddDependency(fontGlowMaterial);

            return true;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace font
{
    std::unique_ptr<AssetCreator<AssetFont>> CreateCompilerIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<FontCompiler>(memory, searchPath);
    }
} // namespace font
