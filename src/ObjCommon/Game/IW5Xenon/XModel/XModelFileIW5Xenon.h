#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// Console model files: an IW5 Xbox 360 XModel or XModelSurfs as the fastfile stores it, written by the dumper next to
// the model JSON and glTF export, and read by the loader to link the model again exactly.
//
// The glTF export cannot carry the console data (packed normals and tangents, quantized positions, blend data, the
// collision trees of the rigid vertex lists, the bone arrays as the game stores them), so these files keep the records
// and buffers as stored, big-endian. Pointers are written as zero; what they point to follows the record:
//   - an asset by its name (materials, LOD surfaces, phys preset and collmap);
//   - bone names as strings (the fastfile stores them as script string indices);
//   - a buffer either as data, or as an alias into a buffer of an earlier asset of the same type (or of an earlier
//     surface of the same asset): a fastfile stores a buffer once and points other surfaces and models into it.
//
// Every integer outside the stored records is little-endian. A string is a 16-bit length and its bytes; the length
// 0xFFFF stands for no string.
//
// XModel file (xmodel/<name>.xbox360.xmodel):
//   magic "X5XM", version
//   root record (292 bytes)
//   bone names (boneData[0]): kind; data: count, count strings; alias: owner model, byte offset (as a buffer)
//   boneData[1..5]: buffer each
//   materials present (8 bit), then surfaceCount material names
//   4 LOD surface names
//   collision surfaces, bone info, surface info: buffer each (data only)
//   phys preset name, phys collmap name
//
// XModelSurfs file (xmodelsurfs/<name>.xbox360.xmodelsurfs):
//   magic "X5XS", version
//   record (36 bytes); surfaces present (8 bit); count surface records (128 bytes each)
//   per surface: blends, vertices (buffer each), rigid lists, triangles (buffer)
//   rigid lists: kind; data: rigidCount records (12 bytes) each followed by its tree; alias: owner, surface, list index
//   tree: kind; data: record (40 bytes), nodes, leaves (buffer each, data only); alias: owner, surface, list index
//
// buffer: kind; data: byte count, bytes; alias: owner, surface (surfaces files only), byte offset
namespace IW5Xenon::xmodel_file
{
    inline constexpr std::uint32_t VERSION = 1u;
    inline constexpr char XMODEL_MAGIC[4]{'X', '5', 'X', 'M'};
    inline constexpr char XMODEL_SURFS_MAGIC[4]{'X', '5', 'X', 'S'};
    inline constexpr std::uint16_t NO_STRING = 0xFFFFu;

    enum class Kind : std::uint8_t
    {
        NONE = 0u,
        DATA = 1u,
        ALIAS = 2u,
    };

    inline constexpr std::size_t XMODEL_RECORD_SIZE = 292u;
    inline constexpr std::size_t XMODEL_SURFS_RECORD_SIZE = 36u;
    inline constexpr std::size_t XSURFACE_RECORD_SIZE = 128u;
    inline constexpr std::size_t RIGID_LIST_RECORD_SIZE = 12u;
    inline constexpr std::size_t COLLISION_TREE_RECORD_SIZE = 40u;

    // The six bone arrays: names (script string indices), parents, local quaternions, local translations, part
    // classification, base pose. Names and the last two have one element per bone, the others one per non-root bone.
    inline constexpr std::size_t BONE_ARRAY_COUNT = 6u;
    inline constexpr std::size_t BONE_ARRAY_STRIDES[BONE_ARRAY_COUNT]{2u, 1u, 8u, 12u, 1u, 32u};
    inline constexpr bool BONE_ARRAY_PER_NON_ROOT[BONE_ARRAY_COUNT]{false, true, true, true, false, false};
    inline constexpr std::size_t COLLISION_SURFACE_SIZE = 36u;
    inline constexpr std::size_t BONE_INFO_SIZE = 28u;
    inline constexpr std::size_t SURFACE_INFO_SIZE = 2u;
    inline constexpr std::size_t TREE_NODE_SIZE = 16u;
    inline constexpr std::size_t TREE_LEAF_SIZE = 2u;

    // Pointer words of the stored records, written as zero.
    inline constexpr std::size_t XMODEL_POINTERS[]{0x00u, 0x24u, 0x28u, 0x2Cu, 0x30u, 0x34u, 0x38u, 0x3Cu,  0x48u,  0x64u, 0x70u,
                                                   0x8Cu, 0x98u, 0xB4u, 0xC0u, 0xDCu, 0xE4u, 0xF0u, 0x110u, 0x118u, 0x11Cu};
    inline constexpr std::size_t XMODEL_SURFS_POINTERS[]{0x00u, 0x04u};
    inline constexpr std::size_t XSURFACE_POINTERS[]{0x0Cu, 0x18u, 0x1Cu, 0x44u};
    inline constexpr std::size_t RIGID_LIST_POINTERS[]{0x08u};
    inline constexpr std::size_t COLLISION_TREE_POINTERS[]{0x1Cu, 0x24u};

    inline std::string GetXModelFileName(const std::string& assetName)
    {
        return "xmodel/" + assetName + ".xbox360.xmodel";
    }

    inline std::string GetXModelSurfsFileName(const std::string& assetName)
    {
        return "xmodelsurfs/" + assetName + ".xbox360.xmodelsurfs";
    }

    // Number of 16-bit blend words of a surface: blendCounts[i] vertices with i + 1 weights each take 2i + 1 words.
    inline std::size_t BlendWordCount(const std::int16_t (&blendCounts)[4])
    {
        std::size_t words = 0u;
        for (auto i = 0u; i < 4u; i++)
        {
            if (blendCounts[i] > 0)
                words += static_cast<std::size_t>(blendCounts[i]) * (2u * i + 1u);
        }
        return words;
    }
} // namespace IW5Xenon::xmodel_file
