#include "ImageToCommonConverterIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Image/XenosTexture.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <format>
#include <lzx.h>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    // GfxImage root (TU24, 112 bytes; layout of the build 419 symbols, confirmed against the stored
    // textures): the Xbox 360 D3D texture header with its six-dword fetch constant at +0x1C, the
    // D3DFORMAT at +0x34, the map type at +0x38, the edge lengths at +0x40..+0x45, the level count at
    // +0x46, the streamed flag at +0x47 and four stream parts at +0x4C.
    constexpr size_t FETCH_CONSTANT_OFFSET = 0x1Cu;
    constexpr size_t D3D_FORMAT_OFFSET = 0x34u;
    constexpr size_t MAP_TYPE_OFFSET = 0x38u;
    constexpr std::uint8_t MAP_TYPE_3D = 4u;
    constexpr std::uint8_t MAP_TYPE_CUBE = 5u;
    constexpr size_t DEPTH_OFFSET = 0x44u - 0x40u; // the depth, inside opaque40To47
    constexpr std::uint8_t RUNTIME_PIXELS_SELECTOR = 11u;

    // A stream part is a complete texture of one resolution: BE16 width, BE16 height and a BE32 word with
    // the level count in its top six bits and the byte count below. Each part has a 12-byte record in the
    // fastfile's stream table: BE32 pak number, BE32 start and BE32 end offset in imagefile<n>.pak.
    constexpr unsigned STREAM_PARTS = 4u;
    constexpr size_t STREAM_RECORD_SIZE = 12u;

    std::uint32_t ReadLittleEndian32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8u) | (static_cast<std::uint32_t>(bytes[2]) << 16u)
               | (static_cast<std::uint32_t>(bytes[3]) << 24u);
    }

    std::uint32_t ReadBigEndian32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | static_cast<std::uint32_t>(bytes[3]);
    }

    unsigned ReadBigEndian16(const std::uint8_t* bytes)
    {
        return (static_cast<unsigned>(bytes[0]) << 8u) | bytes[1];
    }

    // The console keeps the fetch constant in the GPU's little-endian word order.
    bool ReadFetchConstant(const Image& image, image::xenos::FetchConstant& fetch)
    {
        std::uint32_t dwords[6];
        for (auto i = 0u; i < 6u; i++)
            dwords[i] = ReadLittleEndian32(image.opaque00To38 + FETCH_CONSTANT_OFFSET + i * 4u);

        // A texture fetch constant has type 2 in its low bits; streamed images store an empty header.
        if ((dwords[0] & 3u) != 2u)
            return false;

        fetch = image::xenos::DecodeFetchConstant(dwords);
        return true;
    }

    // Decodes an XMem (LZX, 512 KiB window) stream and appends it to output.
    bool DecodeXMem(const std::vector<std::uint8_t>& input, std::vector<std::uint8_t>& output)
    {
        constexpr size_t FRAME_SIZE = 0x8000u;
        constexpr int WINDOW_BITS = 19;

        const std::unique_ptr<lzx_state, decltype(&lzx_teardown)> state(lzx_init_xmem(WINDOW_BITS), lzx_teardown);
        if (!state)
            return false;

        std::vector<std::uint8_t> frameInput(0x10000u + 2u);
        std::vector<std::uint8_t> frameOutput(FRAME_SIZE);
        size_t position = 0u;
        while (position + 2u <= input.size())
        {
            size_t outputSize = FRAME_SIZE;
            size_t inputSize = ReadBigEndian16(&input[position]);
            size_t headerSize = 2u;
            if (input[position] == 0xFFu)
            {
                if (position + 5u > input.size())
                    return false;
                outputSize = ReadBigEndian16(&input[position + 1u]);
                inputSize = ReadBigEndian16(&input[position + 3u]);
                headerSize = 5u;
            }
            else if (inputSize == 0u)
                return true;

            if (!inputSize || !outputSize || outputSize > FRAME_SIZE || position + headerSize + inputSize > input.size())
                return false;

            std::memcpy(frameInput.data(), &input[position + headerSize], inputSize);
            frameInput[inputSize] = 0u;
            frameInput[inputSize + 1u] = 0u;
            if (lzx_decompress(state.get(), frameInput.data(), frameOutput.data(), static_cast<int>(inputSize), static_cast<int>(outputSize)) != DECR_OK)
                return false;

            output.insert(output.end(), frameOutput.begin(), frameOutput.begin() + static_cast<std::ptrdiff_t>(outputSize));
            position += headerSize + inputSize;
        }

        return position == input.size();
    }

    void ReportMissingPak(const std::string& pakName)
    {
        static std::mutex mutex;
        static std::set<std::string> reported;
        std::lock_guard lock(mutex);
        if (reported.emplace(pakName).second)
            con::warn("Streamed images need {} (pass the game folder with --search-path); images stored in it are not dumped", pakName);
    }

    std::unique_ptr<image::Texture> ConvertStreamedImage(const XAssetInfoGeneric& assetInfo, const Image& image, ISearchPath& searchPath)
    {
        if (!image.streamFileNames)
            return nullptr;

        // The largest stored part; parts are listed smallest first and unused parts are zero.
        const auto* parts = image.opaque4CTo6B;
        auto part = STREAM_PARTS;
        while (part > 0u
               && (!ReadBigEndian16(parts + (part - 1u) * 8u) || !ReadBigEndian16(parts + (part - 1u) * 8u + 2u)
                   || !ReadBigEndian32(image.streamFileNames + (part - 1u) * STREAM_RECORD_SIZE)))
            --part;
        if (part == 0u)
        {
            con::warn("Image \"{}\" is streamed but lists no stream part", assetInfo.m_name);
            return nullptr;
        }
        --part;

        const auto* partInfo = parts + part * 8u;
        const auto width = ReadBigEndian16(partInfo);
        const auto height = ReadBigEndian16(partInfo + 2u);
        const auto sizeWord = ReadBigEndian32(partInfo + 4u);
        const auto levelCount = sizeWord >> 26u;
        const size_t byteCount = sizeWord & 0x3FFFFFFu;

        // Each part holds what its resolution adds to the next smaller one: the largest part is the base
        // level, the next part the level after it, and the smallest part a complete small texture with its
        // own mips. Concatenated from the largest part down they form the texture memory of the largest
        // part, whose byte count the size word gives. The first language's records are used; images do
        // not differ by language.
        std::vector<std::uint8_t> pixels;
        for (auto current = part + 1u; current-- > 0u;)
        {
            const auto* record = image.streamFileNames + current * STREAM_RECORD_SIZE;
            const auto pakNumber = ReadBigEndian32(record);
            const auto start = ReadBigEndian32(record + 4u);
            const auto end = ReadBigEndian32(record + 8u);
            if (end <= start)
            {
                con::warn("Image \"{}\": stream part {} has an empty range", assetInfo.m_name, current);
                return nullptr;
            }

            const auto pakName = std::format("imagefile{}.pak", pakNumber);
            const auto pak = searchPath.Open(pakName);
            if (!pak.IsOpen())
            {
                ReportMissingPak(pakName);
                return nullptr;
            }

            std::vector<std::uint8_t> compressed(end - start);
            pak.m_stream->seekg(start);
            pak.m_stream->read(reinterpret_cast<char*>(compressed.data()), static_cast<std::streamsize>(compressed.size()));
            if (!*pak.m_stream || !DecodeXMem(compressed, pixels))
            {
                con::warn("Image \"{}\": stream part {} in {} [{:#x}, {:#x}) did not decode", assetInfo.m_name, current, pakName, start, end);
                return nullptr;
            }
        }
        if (pixels.size() != byteCount)
        {
            con::warn("Image \"{}\": stream parts decoded to {:#x} bytes, {:#x} expected", assetInfo.m_name, pixels.size(), byteCount);
            return nullptr;
        }

        // The part is laid out as the console would load it: a tiled texture of the image's D3DFORMAT with
        // its mip levels following the base level on the next 4 KiB boundary.
        const auto d3dFormat = ReadBigEndian32(image.opaque00To38 + D3D_FORMAT_OFFSET);
        image::xenos::FetchConstant fetch{};
        fetch.format = static_cast<image::xenos::TextureFormat>(d3dFormat & 0x3Fu);
        fetch.endian = static_cast<image::xenos::Endian>((d3dFormat >> 6u) & 3u);
        fetch.tiled = ((d3dFormat >> 8u) & 1u) != 0u;
        fetch.swizzle = static_cast<std::uint16_t>((d3dFormat >> 18u) & 0xFFFu);
        fetch.width = width;
        fetch.height = height;
        // A part is the texture at a lower level; a volume's depth, kept in the record, halves with each level.
        const auto mapType = image.opaque00To38[MAP_TYPE_OFFSET];
        if (mapType == MAP_TYPE_3D)
        {
            const auto fullWidth = std::max(ReadBigEndian16(image.opaque40To47), 1u);
            const auto level = width && width < fullWidth ? static_cast<unsigned>(std::bit_width(fullWidth / width) - 1) : 0u;
            fetch.depth = std::max(ReadBigEndian16(image.opaque40To47 + DEPTH_OFFSET) >> level, 1u);
        }
        else
            fetch.depth = 1u;
        fetch.pitch = (width + 31u) & ~31u;
        fetch.dimension = mapType == MAP_TYPE_CUBE ? image::xenos::Dimension::D_CUBE
                          : mapType == MAP_TYPE_3D ? image::xenos::Dimension::D_3D
                                                   : image::xenos::Dimension::D_2D;
        fetch.mipMinLevel = 0u;
        fetch.mipMaxLevel = levelCount > 0u ? levelCount - 1u : 0u;
        fetch.packedMips = levelCount > 1u;
        fetch.baseAddress = 0u;
        fetch.mipAddress = levelCount > 1u ? static_cast<std::uint32_t>(image::xenos::GetBaseLevelSize(fetch)) : 0u;

        const auto mipOffset = std::min<size_t>(fetch.mipAddress, pixels.size());
        std::string error;
        auto texture = image::xenos::ConvertTexture(fetch, pixels.data(), pixels.size(), pixels.data() + mipOffset, pixels.size() - mipOffset, error);
        if (!texture)
            con::warn("Image \"{}\": {}", assetInfo.m_name, error);
        return texture;
    }
} // namespace

namespace image
{
    std::unique_ptr<Texture> ToCommonConverterIW5Xenon::Convert(const XAssetInfoGeneric& assetInfo, ISearchPath& searchPath)
    {
        const auto* image = static_cast<const Image*>(assetInfo.m_ptr);

        xenos::FetchConstant fetch{};
        if (!ReadFetchConstant(*image, fetch))
            return ConvertStreamedImage(assetInfo, *image, searchPath);

        // Pixels in the runtime block are reserved by the fastfile and filled by the game.
        if (!image->pixels || image->selectorBytePlus39 == RUNTIME_PIXELS_SELECTOR)
        {
            con::debug("Image \"{}\" has no stored pixels", assetInfo.m_name);
            return nullptr;
        }

        const size_t size = image->byteCountPlus3C;
        if (fetch.baseAddress > size || fetch.mipAddress > size)
        {
            con::warn("Image \"{}\": texture addresses {:#x}/{:#x} lie outside its {:#x} bytes", assetInfo.m_name, fetch.baseAddress, fetch.mipAddress, size);
            return nullptr;
        }

        std::string error;
        const auto mipOffset = fetch.mipAddress ? fetch.mipAddress : fetch.baseAddress;
        auto texture =
            xenos::ConvertTexture(fetch, image->pixels + fetch.baseAddress, size - fetch.baseAddress, image->pixels + mipOffset, size - mipOffset, error);
        if (!texture)
            con::warn("Image \"{}\": {}", assetInfo.m_name, error);
        return texture;
    }
} // namespace image
