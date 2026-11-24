#pragma once

#include "Game/IW5Xenon/StoredValueIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // The GlassWorld records as the fastfile stores them (the game's GlassWorld, G_GlassData, G_GlassPiece and
    // G_GlassName).
    struct GlassPieceRecord
    {
        StoredU16 damageTaken;
        StoredU16 collapseTime;
        StoredI32 lastStateChangeTime;
        std::uint8_t impactDir;
        std::uint8_t impactPos[2];
        std::uint8_t pad0B;
    };

    struct GlassNameRecord
    {
        StoredPointer nameStr;
        StoredU16 name;
        StoredU16 pieceCount;
        StoredPointer pieceIndices;
    };

    struct GlassDataRecord
    {
        StoredPointer glassPieces;
        StoredU32 pieceCount;
        StoredU16 damageToWeaken;
        StoredU16 damageToDestroy;
        StoredU32 glassNameCount;
        StoredPointer glassNames;
        std::uint8_t pad14[108];
    };

    struct GlassWorldRecord
    {
        StoredPointer name;
        StoredPointer g_glassData;
    };

    static_assert(sizeof(GlassPieceRecord) == 12u);
    static_assert(offsetof(GlassPieceRecord, collapseTime) == 0x02u);
    static_assert(offsetof(GlassPieceRecord, lastStateChangeTime) == 0x04u);
    static_assert(offsetof(GlassPieceRecord, impactDir) == 0x08u);
    static_assert(offsetof(GlassPieceRecord, impactPos) == 0x09u);
    static_assert(sizeof(GlassNameRecord) == 12u);
    static_assert(offsetof(GlassNameRecord, name) == 0x04u);
    static_assert(offsetof(GlassNameRecord, pieceCount) == 0x06u);
    static_assert(offsetof(GlassNameRecord, pieceIndices) == 0x08u);
    static_assert(sizeof(GlassDataRecord) == 128u);
    static_assert(offsetof(GlassDataRecord, pieceCount) == 0x04u);
    static_assert(offsetof(GlassDataRecord, damageToWeaken) == 0x08u);
    static_assert(offsetof(GlassDataRecord, damageToDestroy) == 0x0Au);
    static_assert(offsetof(GlassDataRecord, glassNameCount) == 0x0Cu);
    static_assert(offsetof(GlassDataRecord, glassNames) == 0x10u);
    static_assert(offsetof(GlassDataRecord, pad14) == 0x14u);
    static_assert(sizeof(GlassWorldRecord) == 8u);
    static_assert(offsetof(GlassWorldRecord, g_glassData) == 0x04u);

    struct GlassPiece
    {
        GlassPieceRecord source;
        std::uint16_t damageTaken;
        std::uint16_t collapseTime;
        std::int32_t lastStateChangeTime;
        std::uint8_t impactDir;
        std::uint8_t impactPos[2];
    };

    struct GlassName
    {
        GlassNameRecord source;
        const char* nameStr;
        std::uint16_t name;
        std::uint16_t pieceCount;
        std::uint16_t* pieceIndices;
    };

    struct GlassData
    {
        GlassDataRecord source;
        GlassPiece* glassPieces;
        std::uint32_t pieceCount;
        std::uint16_t damageToWeaken;
        std::uint16_t damageToDestroy;
        std::uint32_t glassNameCount;
        GlassName* glassNames;
    };

    struct GlassWorld
    {
        const char* name;
        GlassData* g_glassData;
        GlassWorldRecord source;
    };
} // namespace IW5Xenon
