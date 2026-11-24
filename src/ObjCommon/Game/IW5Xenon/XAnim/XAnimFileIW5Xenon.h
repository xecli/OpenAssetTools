#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// Console animation file: an IW5 Xbox 360 XAnimParts as the fastfile stores it, written by the dumper next to the
// compiled animation (xanim/<name>) and read by the loader before it, to link the animation again exactly.
//
// The compiled animation is the IW5 PC form: it keeps rotations as 16-bit quaternion components and rebuilds the last
// one from the others, so it cannot say which packed form (16, 32 or 48 bit) a console track used or which of the two
// signs of a quaternion a frame was stored with. The console file keeps the stored data:
//
//   magic "X5XA", version
//   head: the first 0x30 bytes of the 88-byte record (counts, part type counts, frame rate, frequency), big-endian
//   names: boneCount[XANIM_PART_TYPE_ALL] strings; notes: notifyCount times a string and a big-endian float (time)
//   dataByte, dataShort, dataInt, randomDataShort, randomDataByte, randomDataInt, indices: present (8 bit), then the
//     elements big-endian (indices: bytes below 256 frames, 16-bit above)
//   delta part: present (8 bit), then the translation, 2D rotation and rotation tracks: present (8 bit), then the
//     track as stored (size, flags, constant frame or bounds, index span and frames)
//
// Integers outside the stored data are little-endian; a string is a 16-bit length and its bytes (0xFFFF: no string).
// Remove the console file to link the animation from an edited compiled animation instead.
namespace IW5Xenon::xanim_file
{
    inline constexpr std::uint32_t VERSION = 1u;
    inline constexpr char MAGIC[4]{'X', '5', 'X', 'A'};
    inline constexpr std::size_t HEAD_SIZE = 0x30u;

    inline std::string GetFileName(const std::string& assetName)
    {
        return "xanim/" + assetName + ".xbox360.xanim";
    }
} // namespace IW5Xenon::xanim_file
