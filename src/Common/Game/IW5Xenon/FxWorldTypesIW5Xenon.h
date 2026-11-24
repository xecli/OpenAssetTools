#pragma once
#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/MaterialTypesIW5Xenon.h"
#include "Game/IW5Xenon/StoredValueIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // The FxWorld records as the fastfile stores them (the game's FxWorld, its FxGlassSystem and FxGlassDef).
    struct FxGlassDefRecord
    {
        StoredFloat halfThickness;
        StoredFloat texVecs[2][2];
        std::uint8_t color[4];
        StoredPointer material;
        StoredPointer materialShattered;
        StoredPointer physPreset;
        StoredFloat invHighMipRadius;
        StoredFloat shatteredInvHighMipRadius;
    };

    struct FxGlassSystemRecord
    {
        StoredI32 time;
        StoredI32 prevTime;
        StoredU32 defCount;
        StoredU32 pieceLimit;
        StoredU32 pieceWordCount;
        StoredU32 initPieceCount;
        StoredU32 cellCount;
        StoredU32 activePieceCount;
        StoredU32 firstFreePiece;
        StoredU32 geoDataLimit;
        StoredU32 geoDataCount;
        StoredU32 initGeoDataCount;
        StoredPointer defs;
        StoredPointer piecePlaces;
        StoredPointer pieceStates;
        StoredPointer pieceDynamics;
        StoredPointer geoData;
        StoredPointer isInUse;
        StoredPointer cellBits;
        StoredPointer visData;
        StoredPointer linkOrg;
        StoredPointer halfThickness;
        StoredPointer lightingHandles;
        StoredPointer initPieceStates;
        StoredPointer initGeoData;
        std::uint8_t needToCompactData;
        std::uint8_t initCount;
        std::uint8_t pad66[2];
        StoredFloat effectChanceAccum;
        StoredI32 lastPieceDeletionTime;
    };

    struct FxWorldRecord
    {
        StoredPointer name;
        FxGlassSystemRecord glassSys;
    };

    static_assert(sizeof(FxGlassDefRecord) == 44u);
    static_assert(offsetof(FxGlassDefRecord, texVecs) == 0x04u);
    static_assert(offsetof(FxGlassDefRecord, color) == 0x14u);
    static_assert(offsetof(FxGlassDefRecord, material) == 0x18u);
    static_assert(offsetof(FxGlassDefRecord, materialShattered) == 0x1Cu);
    static_assert(offsetof(FxGlassDefRecord, physPreset) == 0x20u);
    static_assert(offsetof(FxGlassDefRecord, invHighMipRadius) == 0x24u);
    static_assert(sizeof(FxGlassSystemRecord) == 112u);
    static_assert(offsetof(FxGlassSystemRecord, defCount) == 0x08u);
    static_assert(offsetof(FxGlassSystemRecord, pieceLimit) == 0x0Cu);
    static_assert(offsetof(FxGlassSystemRecord, pieceWordCount) == 0x10u);
    static_assert(offsetof(FxGlassSystemRecord, initPieceCount) == 0x14u);
    static_assert(offsetof(FxGlassSystemRecord, cellCount) == 0x18u);
    static_assert(offsetof(FxGlassSystemRecord, activePieceCount) == 0x1Cu);
    static_assert(offsetof(FxGlassSystemRecord, firstFreePiece) == 0x20u);
    static_assert(offsetof(FxGlassSystemRecord, geoDataLimit) == 0x24u);
    static_assert(offsetof(FxGlassSystemRecord, geoDataCount) == 0x28u);
    static_assert(offsetof(FxGlassSystemRecord, initGeoDataCount) == 0x2Cu);
    static_assert(offsetof(FxGlassSystemRecord, defs) == 0x30u);
    static_assert(offsetof(FxGlassSystemRecord, piecePlaces) == 0x34u);
    static_assert(offsetof(FxGlassSystemRecord, pieceStates) == 0x38u);
    static_assert(offsetof(FxGlassSystemRecord, pieceDynamics) == 0x3Cu);
    static_assert(offsetof(FxGlassSystemRecord, geoData) == 0x40u);
    static_assert(offsetof(FxGlassSystemRecord, isInUse) == 0x44u);
    static_assert(offsetof(FxGlassSystemRecord, cellBits) == 0x48u);
    static_assert(offsetof(FxGlassSystemRecord, visData) == 0x4Cu);
    static_assert(offsetof(FxGlassSystemRecord, linkOrg) == 0x50u);
    static_assert(offsetof(FxGlassSystemRecord, halfThickness) == 0x54u);
    static_assert(offsetof(FxGlassSystemRecord, lightingHandles) == 0x58u);
    static_assert(offsetof(FxGlassSystemRecord, initPieceStates) == 0x5Cu);
    static_assert(offsetof(FxGlassSystemRecord, initGeoData) == 0x60u);
    static_assert(offsetof(FxGlassSystemRecord, needToCompactData) == 0x64u);
    static_assert(offsetof(FxGlassSystemRecord, initCount) == 0x65u);
    static_assert(offsetof(FxGlassSystemRecord, effectChanceAccum) == 0x68u);
    static_assert(offsetof(FxGlassSystemRecord, lastPieceDeletionTime) == 0x6Cu);
    static_assert(sizeof(FxWorldRecord) == 116u);
    static_assert(offsetof(FxWorldRecord, glassSys) == 0x04u);

    struct GlassDefinition
    {
        FxGlassDefRecord source;
        IW5::PhysPreset* physics;
        Material* material;
        Material* shatteredMaterial;
    };

    struct GlassBuffer
    {
        std::uint8_t* data;
        size_t size;
    };

    struct FxWorld
    {
        const char* name;
        FxWorldRecord source;
        std::uint32_t definitionCount;
        GlassDefinition* definitions;
        GlassBuffer runtime[9];
        GlassBuffer initial[3];
    };
} // namespace IW5Xenon
