#include "Image/Compression/ImageDecompressor.h"
#include "Image/DdsLoader.h"
#include "Image/DdsTypes.h"
#include "Image/DdsWriter.h"
#include "Image/Texture.h"
#include "Image/TextureConverter.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <sstream>
#include <string>

using namespace image;

namespace
{
    void Fill(Texture& texture)
    {
        for (auto face = 0; face < texture.GetFaceCount(); face++)
        {
            for (auto mip = 0; mip < (texture.HasMipMaps() ? texture.GetMipMapCount() : 1); mip++)
                std::memset(texture.GetBufferForMipLevel(mip, face), face * 16 + mip + 1, texture.GetSizeOfMipLevel(mip));
        }
    }

    int Levels(const Texture& texture)
    {
        return texture.HasMipMaps() ? texture.GetMipMapCount() : 1;
    }

    void RequireEqual(const Texture& expected, const Texture& actual)
    {
        REQUIRE(actual.GetTextureType() == expected.GetTextureType());
        REQUIRE(actual.HasMipMaps() == expected.HasMipMaps());
        REQUIRE(Levels(actual) == Levels(expected));
        for (auto face = 0; face < expected.GetFaceCount(); face++)
        {
            for (auto mip = 0; mip < Levels(expected); mip++)
                REQUIRE(std::memcmp(actual.GetBufferForMipLevel(mip, face), expected.GetBufferForMipLevel(mip, face), expected.GetSizeOfMipLevel(mip)) == 0);
        }
    }

    std::unique_ptr<Texture> WriteAndLoad(const Texture& texture)
    {
        std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
        DdsWriter().DumpImage(stream, &texture);
        stream.seekg(0);
        return LoadDds(stream);
    }
} // namespace

TEST_CASE("Texture keeps a mip chain shorter than the full chain", "[image][dds]")
{
    Texture2D texture(&format::A8, 64, 32, true);
    REQUIRE(texture.GetMipMapCount() == 7);
    texture.LimitMipMapCount(3);
    texture.Allocate();

    CHECK(texture.HasMipMaps());
    CHECK(texture.GetMipMapCount() == 3);
    CHECK(texture.GetBufferForMipLevel(2, 0) != nullptr);
}

TEST_CASE("A mip limit of one level leaves a texture without mip maps", "[image][dds]")
{
    Texture2D texture(&format::A8, 16, 16, true);
    texture.LimitMipMapCount(1);
    texture.Allocate();

    CHECK_FALSE(texture.HasMipMaps());
    CHECK(texture.GetMipMapCount() == 1);
}

TEST_CASE("DdsWriter and DdsLoader keep every mip count of a 2D texture", "[image][dds]")
{
    for (auto levels = 1; levels <= 7; levels++)
    {
        INFO("levels " << levels);
        Texture2D source(&format::A8, 64, 32, levels > 1);
        source.LimitMipMapCount(levels);
        source.Allocate();
        Fill(source);

        const auto loaded = WriteAndLoad(source);
        REQUIRE(loaded);
        RequireEqual(source, *loaded);
    }
}

TEST_CASE("DdsWriter and DdsLoader keep a partial mip chain of a cube map", "[image][dds]")
{
    TextureCube source(&format::BC1, 32, 32, true);
    source.LimitMipMapCount(4);
    source.Allocate();
    Fill(source);

    const auto loaded = WriteAndLoad(source);
    REQUIRE(loaded);
    RequireEqual(source, *loaded);
}

TEST_CASE("DdsWriter and DdsLoader keep a partial mip chain of a volume texture", "[image][dds]")
{
    Texture3D source(&format::A8, 16, 8, 4, true);
    source.LimitMipMapCount(3);
    source.Allocate();
    Fill(source);

    const auto loaded = WriteAndLoad(source);
    REQUIRE(loaded);
    REQUIRE(loaded->GetDepth() == 4u);
    RequireEqual(source, *loaded);
}

TEST_CASE("DdsWriter marks a volume texture as a volume", "[image][dds]")
{
    Texture3D source(&format::A8, 8, 8, 4, false);
    source.Allocate();

    std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
    DdsWriter().DumpImage(stream, &source);
    const auto data = stream.str();
    DDS_HEADER header{};
    REQUIRE(data.size() >= sizeof(std::uint32_t) + sizeof(header));
    std::memcpy(&header, data.data() + sizeof(std::uint32_t), sizeof(header));
    CHECK(header.dwDepth == 4u);
    CHECK((header.dwFlags & DDSD_DEPTH) != 0u);
    CHECK((header.dwCaps2 & DDSCAPS2_VOLUME) != 0u);
}

TEST_CASE("Block compressed textures with a partial mip chain are decompressed", "[image][dds]")
{
    const ImageFormat* formats[]{&format::BC1, &format::BC2, &format::BC3, &format::BC4, &format::BC5};
    for (const auto* compressedFormat : formats)
    {
        INFO("format " << static_cast<int>(compressedFormat->GetId()));
        Texture2D source(compressedFormat, 64, 64, true);
        REQUIRE(source.GetMipMapCount() == 7);
        source.LimitMipMapCount(4);
        source.Allocate();
        Fill(source);

        const auto loaded = WriteAndLoad(source);
        REQUIRE(loaded);
        REQUIRE(Levels(*loaded) == 4);

        auto* decompressor = ImageDecompressor::GetDecompressorForFormat(compressedFormat->GetId());
        REQUIRE(decompressor != nullptr);
        const auto decompressed = decompressor->Decompress(*loaded, &format::R8_G8_B8_A8);
        REQUIRE(decompressed);
        CHECK(decompressed->HasMipMaps());
        CHECK(decompressed->GetMipMapCount() == 4);
        CHECK(decompressed->GetBufferForMipLevel(3, 0) != nullptr);
    }
}

TEST_CASE("TextureConverter keeps a partial mip chain", "[image][dds]")
{
    Texture2D source(&format::R8_G8_B8_A8, 64, 32, true);
    source.LimitMipMapCount(3);
    source.Allocate();
    Fill(source);

    TextureConverter converter(&source, &format::B8_G8_R8_A8);
    const auto converted = converter.Convert();
    REQUIRE(converted);
    CHECK(converted->HasMipMaps());
    CHECK(converted->GetMipMapCount() == 3);
    CHECK(converted->GetSizeOfMipLevel(2) == source.GetSizeOfMipLevel(2));
}
