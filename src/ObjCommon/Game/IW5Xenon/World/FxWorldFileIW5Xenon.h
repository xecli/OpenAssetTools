#pragma once

#include "Game/IW5Xenon/FxWorldTypesIW5Xenon.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // fxworld/<name>.json: the glass system of the FxWorld root (116 bytes: name, then FxGlassSystem) by the PC member
    // names, its glass definitions (44-byte records, "record" as hex, with their materials and physics preset by name) and
    // the three buffers the fastfile stores (blobs in fxworld/<name>.bin). The nine runtime buffers hold no data in the
    // fastfile; their sizes follow from the counts as the game computes them (GetFxWorldRuntimeSizes).
    inline constexpr size_t FXWORLD_ROOT_SIZE = 116u;
    inline constexpr size_t FXWORLD_GLASS_DEF_SIZE = 44u;
    inline constexpr size_t FXWORLD_RUNTIME_COUNT = 9u;
    inline constexpr size_t FXWORLD_INITIAL_COUNT = 3u;

    // The 32-bit members of the glass system the file holds by their PC names, in file order.
    template<typename Record, typename Visitor> void VisitFxWorldU32Members(Record& glassSys, Visitor&& visit)
    {
        visit("time", glassSys.time);
        visit("prevTime", glassSys.prevTime);
        visit("pieceLimit", glassSys.pieceLimit);
        visit("pieceWordCount", glassSys.pieceWordCount);
        visit("initPieceCount", glassSys.initPieceCount);
        visit("cellCount", glassSys.cellCount);
        visit("activePieceCount", glassSys.activePieceCount);
        visit("firstFreePiece", glassSys.firstFreePiece);
        visit("geoDataLimit", glassSys.geoDataLimit);
        visit("geoDataCount", glassSys.geoDataCount);
        visit("initGeoDataCount", glassSys.initGeoDataCount);
    }

    inline constexpr const char* FXWORLD_RUNTIME_NAMES[FXWORLD_RUNTIME_COUNT]{
        "piecePlaces", "pieceStates", "pieceDynamics", "geoData", "isInUse", "cellBits", "visData", "linkOrg", "halfThickness"};
    inline constexpr const char* FXWORLD_INITIAL_NAMES[FXWORLD_INITIAL_COUNT]{"lightingHandles", "initPieceStates", "initGeoData"};

    // The sizes of the runtime buffers (TU24 FxWorld load): pieceLimit 32-, 32- and 36-byte records, geoDataLimit words,
    // pieceWordCount words, pieceWordCount * cellCount words, pieceLimit bytes rounded up to 16, pieceLimit vectors and
    // (pieceLimit + 3) * 4 bytes rounded down to 16.
    inline std::array<std::uint64_t, FXWORLD_RUNTIME_COUNT> GetFxWorldRuntimeSizes(const FxGlassSystemRecord& glassSys)
    {
        const std::uint64_t pieces = glassSys.pieceLimit.Get(), words = glassSys.pieceWordCount.Get(), cells = glassSys.cellCount.Get();
        return {pieces * 32u,
                pieces * 32u,
                pieces * 36u,
                std::uint64_t(glassSys.geoDataLimit.Get()) * 4u,
                words * 4u,
                words * cells * 4u,
                (pieces + 15u) & ~std::uint64_t(15u),
                pieces * 12u,
                ((pieces + 3u) * 4u) & ~std::uint64_t(15u)};
    }

    // The sizes of the stored buffers: initPieceCount 16-bit lighting handles and 52-byte piece states, initGeoDataCount
    // words of geometry.
    inline std::array<std::uint64_t, FXWORLD_INITIAL_COUNT> GetFxWorldInitialSizes(const FxGlassSystemRecord& glassSys)
    {
        const std::uint64_t initial = glassSys.initPieceCount.Get();
        return {initial * 2u, initial * 52u, std::uint64_t(glassSys.initGeoDataCount.Get()) * 4u};
    }
} // namespace IW5Xenon
