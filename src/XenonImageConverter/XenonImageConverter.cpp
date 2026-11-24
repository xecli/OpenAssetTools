#include "XenonImageConverter.h"

#include "Image/BlockCompressor.h"
#include "Image/Compression/ImageDecompressor.h"
#include "Image/DdsLoader.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/ImageFormat.h"
#include "Image/Texture.h"
#include "Image/TextureConverter.h"
#include "Image/XenosTexture.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"
#include "XenonImageConverterArgs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <stb_image.h>
#include <stb_image_write.h>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace image;

namespace
{
    // A PNG becomes DXT1 when it is opaque and DXT5 otherwise, with a full mip chain.
    std::unique_ptr<Texture> LoadPng(const fs::path& path)
    {
        int width, height, channels;
        auto* pixels = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
        if (!pixels)
        {
            con::error("{}: {}", path.string(), stbi_failure_reason());
            return nullptr;
        }

        std::vector<std::uint8_t> rgba(pixels, pixels + static_cast<size_t>(width) * height * 4u);
        stbi_image_free(pixels);
        return CompressRgbaToBlocks(std::move(rgba), static_cast<unsigned>(width), static_cast<unsigned>(height), true);
    }

    std::unique_ptr<Texture> LoadDdsFile(const fs::path& path)
    {
        std::ifstream file(path, std::ios::in | std::ios::binary);
        if (!file.is_open())
        {
            con::error("{}: cannot open the file", path.string());
            return nullptr;
        }
        auto texture = LoadDds(file);
        if (!texture)
            con::error("{}: not a readable DDS file", path.string());
        return texture;
    }

    // Writes the base level of a DDS file (each face of a cube map) as PNG, so dumped images can be viewed. Formats
    // with one channel become grey PNGs (alpha-only A8 too, with its alpha as the grey value); two-channel normal maps
    // (BC5) get the blue channel the shader rebuilds from them, z = sqrt(1 - x^2 - y^2).
    bool WritePngFile(const fs::path& path)
    {
        const auto texture = LoadDdsFile(path);
        if (!texture)
            return false;
        if (texture->GetTextureType() == TextureType::T_3D)
        {
            con::error("{}: volume textures are not written as PNG", path.string());
            return false;
        }

        const auto* format = texture->GetFormat();
        std::unique_ptr<Texture> rgbaTexture;
        if (format->GetType() == ImageFormatType::BLOCK_COMPRESSED)
        {
            auto* decompressor = ImageDecompressor::GetDecompressorForFormat(format->GetId());
            if (decompressor)
                rgbaTexture = decompressor->Decompress(*texture, &format::R8_G8_B8_A8);
        }
        else if (format->GetType() == ImageFormatType::UNSIGNED)
            rgbaTexture = TextureConverter(texture.get(), &format::R8_G8_B8_A8).Convert();
        if (!rgbaTexture)
        {
            con::error("{}: image format {} cannot be written as PNG", path.string(), format->GetName());
            return false;
        }

        const auto hasR = format->HasR(), hasG = format->HasG(), hasB = format->HasB(), hasA = format->HasA();
        const auto normalMap = format->GetId() == ImageFormatId::BC5;
        const int components = normalMap ? 3 : (hasR && hasG && hasB) ? (hasA ? 4 : 3) : (hasR && hasA) ? 2 : 1;
        const auto width = static_cast<int>(texture->GetWidth());
        const auto height = static_cast<int>(texture->GetHeight());
        const auto faces = texture->GetFaceCount();
        auto ok = true;
        for (auto face = 0; face < faces; face++)
        {
            const auto* rgba = rgbaTexture->GetBufferForMipLevel(0, face);
            std::vector<std::uint8_t> pixels(static_cast<size_t>(width) * height * components);
            for (size_t i = 0; i < static_cast<size_t>(width) * height; i++)
            {
                const auto* in = &rgba[i * 4u];
                auto* out = &pixels[i * components];
                if (normalMap)
                {
                    const auto x = in[0] / 127.5f - 1.0f, y = in[1] / 127.5f - 1.0f;
                    const auto z = std::sqrt(std::max(0.0f, 1.0f - x * x - y * y));
                    out[0] = in[0];
                    out[1] = in[1];
                    out[2] = static_cast<std::uint8_t>(std::lround((z + 1.0f) * 127.5f));
                }
                else if (components >= 3)
                    std::memcpy(out, in, components);
                else if (components == 2)
                {
                    out[0] = in[0];
                    out[1] = in[3];
                }
                else
                    out[0] = hasR ? in[0] : in[3];
            }

            std::vector<std::uint8_t> png;
            stbi_write_png_to_func(
                [](void* context, void* data, const int size)
                {
                    auto* bytes = static_cast<std::uint8_t*>(data);
                    static_cast<std::vector<std::uint8_t>*>(context)->insert(static_cast<std::vector<std::uint8_t>*>(context)->end(), bytes, bytes + size);
                },
                &png,
                width,
                height,
                components,
                pixels.data(),
                width * components);

            auto outPath = path;
            outPath.replace_extension(faces > 1 ? std::format("face{}.png", face) : ".png");
            std::ofstream out(outPath, std::ios::out | std::ios::binary);
            if (png.empty() || !out.is_open())
            {
                con::error("{}: cannot write {}", path.string(), outPath.string());
                ok = false;
                continue;
            }
            out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
            con::info("{} -> {} ({}x{}, {})", path.string(), outPath.filename().string(), width, height, format->GetName());
        }
        return ok;
    }

    struct Options
    {
        iw5xenon::GfxImageRecordFields fields;
        std::optional<std::uint16_t> swizzle;
        bool png = false;
    };

    bool ConvertFile(const fs::path& path, const Options& options)
    {
        auto extension = path.extension().string();
        utils::MakeStringLowerCase(extension);

        if (options.png)
        {
            if (extension == ".dds")
                return WritePngFile(path);
            con::error("{}: --png converts .dds files", path.string());
            return false;
        }

        std::unique_ptr<Texture> texture;
        if (extension == ".png")
            texture = LoadPng(path);
        else if (extension == ".dds")
            texture = LoadDdsFile(path);
        else
        {
            con::error("{}: only .png and .dds files are converted", path.string());
            return false;
        }
        if (!texture)
            return false;

        auto fetch = xenos::CreateFetchConstant(*texture);
        if (fetch && options.swizzle)
            fetch->swizzle = *options.swizzle;
        if (!fetch)
        {
            con::error("{}: image format {} has no Xbox 360 texture format", path.string(), texture->GetFormat()->GetName());
            return false;
        }

        std::vector<std::uint8_t> base, mips;
        std::string error;
        if (!xenos::CreateTextureMemory(*fetch, *texture, base, mips, error))
        {
            con::error("{}: {}", path.string(), error);
            return false;
        }

        const auto record = iw5xenon::CreateGfxImageRecord(*fetch, static_cast<std::uint32_t>(base.size() + mips.size()), options.fields);
        auto outPath = path;
        outPath.replace_extension(".xbox360.img");
        std::ofstream out(outPath, std::ios::out | std::ios::binary);
        if (!out.is_open())
        {
            con::error("{}: cannot write {}", path.string(), outPath.string());
            return false;
        }
        out.write(reinterpret_cast<const char*>(record.data()), static_cast<std::streamsize>(record.size()));
        out.write(reinterpret_cast<const char*>(base.data()), static_cast<std::streamsize>(base.size()));
        out.write(reinterpret_cast<const char*>(mips.data()), static_cast<std::streamsize>(mips.size()));

        con::info("{} -> {} ({}x{}, {}, {} levels)",
                  path.string(),
                  outPath.filename().string(),
                  texture->GetWidth(),
                  texture->GetHeight(),
                  xenos::GetFormatName(fetch->format),
                  fetch->mipMaxLevel + 1u);
        return true;
    }
} // namespace

bool RunXenonImageConverter(const int argc, const char** argv)
{
    con::init();

    XenonImageConverterArgs args;
    auto shouldContinue = true;
    if (!args.ParseArgs(argc, argv, shouldContinue))
        return false;
    if (!shouldContinue)
        return true;

    Options options;
    options.fields = args.m_record_fields;
    options.swizzle = args.m_swizzle;
    options.png = args.m_dds_to_png;

    auto ok = true;
    for (const auto& file : args.m_files_to_convert)
        ok = ConvertFile(file, options) && ok;
    return ok;
}
