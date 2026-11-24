#pragma once

#include "Game/IW5Xenon/Fx/JsonFxIW5Xenon.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace IW5Xenon
{
    // The world assets of a map (clipMap_t, GfxWorld, ComWorld, FxWorld, GlassWorld) and the brush collision of addon map
    // entities are written to <folder>/<asset name>.json. Their bulk arrays (records the game stores in arrays, vertex,
    // index and light-grid data) are in <folder>/<asset name>.bin next to it; the JSON file names each array by a blob
    // reference {"offset": <byte offset in the .bin file>, "size": <byte count>}. A record in a blob keeps the form the
    // fastfile stores it in: big-endian, with every pointer word zero. Assets are named, strings are JSON strings, and
    // pointers that share data are written as indices into the arrays they point into. docs/IW5Xenon.md
    // describes the folder layout.
    inline constexpr auto CLIPMAP_FOLDER = "clipmap/";
    inline constexpr auto COMWORLD_FOLDER = "comworld/";
    inline constexpr auto FXWORLD_FOLDER = "fxworld/";
    inline constexpr auto GFXWORLD_FOLDER = "gfxworld/";
    inline constexpr auto GLASSWORLD_FOLDER = "glassworld/";
    inline constexpr auto ADDON_COLLISION_FOLDER = "addonmapents/";
    // The brush collision of a model or weapon (PhysCollmap), JSON only: every record by its PC member name, its planes
    // in one array ("planes") that brush sides and brush plane runs index, in the order the fastfile stores them.
    inline constexpr auto PHYSCOLLMAP_FOLDER = "physcollmap/";
    // The AI path nodes of a single-player map (PathData) and its vehicle tracks (VehicleTrack): members by PC name, script
    // strings as text, records that point at records of the same asset as indices (pathVis in the .bin file).
    inline constexpr auto PATHDATA_FOLDER = "pathdata/";
    inline constexpr auto VEHICLETRACK_FOLDER = "vehicletrack/";

    inline std::string GetWorldJsonFileName(const char* folder, const std::string& assetName)
    {
        return std::string(folder) + GetFxFilePathForAssetName(assetName) + ".json";
    }

    inline std::string GetWorldBinFileName(const char* folder, const std::string& assetName)
    {
        return std::string(folder) + GetFxFilePathForAssetName(assetName) + ".bin";
    }

    inline std::uint32_t WorldReadBe32(const std::uint8_t* p)
    {
        return (static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3];
    }

    inline std::uint16_t WorldReadBe16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>((p[0] << 8u) | p[1]);
    }

    inline void WorldWriteBe32(std::uint8_t* p, const std::uint32_t value)
    {
        p[0] = static_cast<std::uint8_t>(value >> 24u);
        p[1] = static_cast<std::uint8_t>(value >> 16u);
        p[2] = static_cast<std::uint8_t>(value >> 8u);
        p[3] = static_cast<std::uint8_t>(value);
    }

    inline void WorldWriteBe16(std::uint8_t* p, const std::uint16_t value)
    {
        p[0] = static_cast<std::uint8_t>(value >> 8u);
        p[1] = static_cast<std::uint8_t>(value);
    }

    // A float member: a JSON number, or for a value JSON cannot hold (NaN, infinity) the string "0x<8 hex digits>" of its
    // bits.
    inline nlohmann::ordered_json WorldFloatToJson(const float value)
    {
        if (std::isfinite(value))
            return static_cast<double>(value);
        return std::format("0x{:08X}", std::bit_cast<std::uint32_t>(value));
    }

    inline bool WorldFloatFromJson(const nlohmann::json& j, float& value)
    {
        if (j.is_number())
        {
            value = static_cast<float>(j.get<double>());
            return true;
        }
        if (j.is_string())
        {
            const auto text = j.get<std::string>();
            if (text.size() == 10u && text.starts_with("0x"))
            {
                value = std::bit_cast<float>(static_cast<std::uint32_t>(std::stoul(text.substr(2u), nullptr, 16)));
                return true;
            }
        }
        return false;
    }

    // Small records whose fields are not named are written as a string of hex digits.
    inline std::string WorldHex(const std::uint8_t* data, const size_t size)
    {
        static constexpr char DIGITS[] = "0123456789abcdef";
        std::string text(size * 2u, '0');
        for (size_t i = 0u; i < size; i++)
        {
            text[i * 2u] = DIGITS[data[i] >> 4u];
            text[i * 2u + 1u] = DIGITS[data[i] & 0xFu];
        }
        return text;
    }

    inline bool WorldUnhex(const nlohmann::json& j, std::uint8_t* data, const size_t size)
    {
        if (!j.is_string())
            return false;
        const auto& text = j.get_ref<const std::string&>();
        if (text.size() != size * 2u)
            return false;
        const auto digit = [](const char c) -> int
        {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'a' && c <= 'f')
                return c - 'a' + 10;
            if (c >= 'A' && c <= 'F')
                return c - 'A' + 10;
            return -1;
        };
        for (size_t i = 0u; i < size; i++)
        {
            const auto high = digit(text[i * 2u]), low = digit(text[i * 2u + 1u]);
            if (high < 0 || low < 0)
                return false;
            data[i] = static_cast<std::uint8_t>(high << 4 | low);
        }
        return true;
    }

    // Zeroes the pointer words of a record copy.
    template<size_t N> void WorldZeroWords(std::uint8_t* record, const size_t (&offsets)[N])
    {
        for (const auto offset : offsets)
            std::memset(record + offset, 0, 4u);
    }

    // Collects the bulk arrays of a dumped asset into its .bin file.
    class WorldBlobWriter
    {
    public:
        // A blob reference to a copy of the bytes, 4-byte aligned in the file.
        nlohmann::ordered_json Add(const void* data, const size_t size)
        {
            while (m_data.size() % 4u)
                m_data.push_back('\0');
            const auto offset = m_data.size();
            if (size)
                m_data.append(static_cast<const char*>(data), size);
            return nlohmann::ordered_json{
                {"offset", offset},
                {"size",   size  }
            };
        }

        nlohmann::ordered_json Add(const std::vector<std::uint8_t>& data)
        {
            return Add(data.data(), data.size());
        }

        [[nodiscard]] const std::string& Data() const
        {
            return m_data;
        }

    private:
        std::string m_data;
    };

    // Reads the blob references of a loaded asset from its .bin file.
    class WorldBlobReader
    {
    public:
        explicit WorldBlobReader(std::vector<std::uint8_t> data)
            : m_data(std::move(data))
        {
        }

        // The bytes a blob reference names; std::nullopt for a reference that is not an object with offset and size inside
        // the file, or whose size is not a whole number of records of the given size.
        [[nodiscard]] std::optional<std::pair<const std::uint8_t*, size_t>> Get(const nlohmann::json& ref, const size_t recordSize = 1u) const
        {
            if (!ref.is_object())
                return std::nullopt;
            const auto offset = ref.find("offset"), size = ref.find("size");
            if (offset == ref.end() || size == ref.end() || !offset->is_number_unsigned() || !size->is_number_unsigned())
                return std::nullopt;
            const auto o = offset->get<std::uint64_t>(), s = size->get<std::uint64_t>();
            if (o > m_data.size() || s > m_data.size() - o || (recordSize && s % recordSize))
                return std::nullopt;
            return std::make_pair(m_data.data() + o, static_cast<size_t>(s));
        }

    private:
        std::vector<std::uint8_t> m_data;
    };

    // Writes pointers that share data as indices: every array a pointer can point into is added in a fixed order, and a
    // pointer becomes the index of its element counted over all of them. The loader adds the same arrays in the same order
    // (WorldPoolResolver).
    class WorldPointerPool
    {
    public:
        void Add(const void* data, const size_t elementSize, const size_t count)
        {
            const auto* p = static_cast<const std::uint8_t*>(data);
            if (p && count)
                m_regions.emplace(p, Region{elementSize, count, m_total});
            m_total += count;
        }

        // The index of the element the pointer points to; with allowEnd also one past the last element of a region.
        // -1 for a null pointer, std::nullopt for a pointer that is in no region or not at the start of an element.
        [[nodiscard]] std::optional<std::int64_t> Index(const void* pointer, const bool allowEnd = false) const
        {
            if (!pointer)
                return -1;
            const auto* p = static_cast<const std::uint8_t*>(pointer);
            auto found = m_regions.upper_bound(p);
            if (found == m_regions.begin())
                return std::nullopt;
            --found;
            const auto& region = found->second;
            const auto offset = static_cast<size_t>(p - found->first);
            const auto bytes = region.count * region.elementSize;
            if (offset < bytes || (allowEnd && offset == bytes))
            {
                if (offset % region.elementSize)
                    return std::nullopt;
                return static_cast<std::int64_t>(region.first + offset / region.elementSize);
            }
            return std::nullopt;
        }

        [[nodiscard]] size_t Total() const
        {
            return m_total;
        }

    private:
        struct Region
        {
            size_t elementSize;
            size_t count;
            size_t first;
        };

        std::map<const std::uint8_t*, Region> m_regions;
        size_t m_total = 0u;
    };

    class WorldPoolResolver
    {
    public:
        void Add(void* data, const size_t elementSize, const size_t count)
        {
            m_regions.push_back({static_cast<std::uint8_t*>(data), elementSize, count, m_total});
            m_total += count;
        }

        // The element an index names (-1: null); with allowEnd also one past the last element of a region. Returns false
        // for an index outside every region.
        bool Resolve(const std::int64_t index, void*& pointer, const bool allowEnd = false) const
        {
            pointer = nullptr;
            if (index == -1)
                return true;
            if (index < 0)
                return false;
            const auto i = static_cast<size_t>(index);
            for (const auto& region : m_regions)
            {
                if (i >= region.first && (i < region.first + region.count || (allowEnd && i == region.first + region.count)))
                {
                    pointer = region.data + (i - region.first) * region.elementSize;
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] size_t Total() const
        {
            return m_total;
        }

    private:
        struct Region
        {
            std::uint8_t* data;
            size_t elementSize;
            size_t count;
            size_t first;
        };

        std::vector<Region> m_regions;
        size_t m_total = 0u;
    };

    // An array of pointer indices in a blob: big-endian 32-bit signed integers.
    inline std::vector<std::uint8_t> WorldIndexBytes(const std::vector<std::int64_t>& indices)
    {
        std::vector<std::uint8_t> bytes(indices.size() * 4u);
        for (size_t i = 0u; i < indices.size(); i++)
            WorldWriteBe32(&bytes[i * 4u], static_cast<std::uint32_t>(static_cast<std::int32_t>(indices[i])));
        return bytes;
    }

    inline std::int64_t WorldIndexAt(const std::uint8_t* bytes, const size_t i)
    {
        return static_cast<std::int32_t>(WorldReadBe32(bytes + i * 4u));
    }
} // namespace IW5Xenon
