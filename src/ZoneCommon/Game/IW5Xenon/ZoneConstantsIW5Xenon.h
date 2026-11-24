#pragma once
#include "Game/IW5/IW5.h"
#include "Game/IW5/ZoneConstantsIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Zone/ZoneTypes.h"

#include <cstdint>
#include <string>

namespace IW5Xenon
{
    class ZoneConstants final
    {
        ZoneConstants() = default;

    public:
        static constexpr const char* MAGIC_SIGNED_INFINITY_WARD = IW5::ZoneConstants::MAGIC_SIGNED_INFINITY_WARD;
        static constexpr const char* MAGIC_UNSIGNED = IW5::ZoneConstants::MAGIC_UNSIGNED;

        // The Xbox 360 TU24 fastfile version. Stored big-endian in the zone header.
        static constexpr int ZONE_VERSION = 112;

        static constexpr const char* MAGIC_AUTH_HEADER = IW5::ZoneConstants::MAGIC_AUTH_HEADER;

        // Official Xbox 360 zones are signed with the same Infinity Ward key as the PC build.
        inline static const auto& RSA_PUBLIC_KEY_INFINITY_WARD = IW5::ZoneConstants::RSA_PUBLIC_KEY_INFINITY_WARD;

        static constexpr size_t AUTHED_CHUNK_SIZE = IW5::ZoneConstants::AUTHED_CHUNK_SIZE;
        static constexpr unsigned AUTHED_CHUNK_COUNT_PER_GROUP = IW5::ZoneConstants::AUTHED_CHUNK_COUNT_PER_GROUP;

        // Zone data is one XMemCompress LZX stream: 32 KiB frames with a 512 KiB window that is retained across frames.
        static constexpr unsigned LZX_WINDOW_BITS = 19;

        static constexpr unsigned OFFSET_BLOCK_BIT_COUNT = XENON_OFFSET_BLOCK_BIT_COUNT;
        static constexpr block_t INSERT_BLOCK = XFILE_BLOCK_VIRTUAL;
    };
} // namespace IW5Xenon
