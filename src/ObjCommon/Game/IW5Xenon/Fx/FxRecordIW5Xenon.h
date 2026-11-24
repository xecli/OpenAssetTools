#pragma once

#include "Game/IW5Xenon/FxTypesIW5Xenon.h"
#include "JsonFxIW5Xenon.h"

#include <cstdint>
#include <string>

// Field layout of the TU24 effect records (stored big-endian, the PC structures' layout): reads the value fields of a record
// into its JSON form and writes them back. Pointers, names and the counts the game stores next to arrays are not
// touched; the asset loader and dumper handle those.
namespace IW5Xenon::fx_record
{
    inline constexpr unsigned ELEM_TYPE_TRAIL = 3u;
    inline constexpr unsigned ELEM_TYPE_SPARK_FOUNTAIN = 6u;
    inline constexpr unsigned ELEM_TYPE_MODEL = 7u;
    inline constexpr unsigned ELEM_TYPE_OMNI_LIGHT = 8u;
    inline constexpr unsigned ELEM_TYPE_SPOT_LIGHT = 9u;
    inline constexpr unsigned ELEM_TYPE_SOUND = 10u;
    inline constexpr unsigned ELEM_TYPE_DECAL = 11u;
    inline constexpr unsigned ELEM_TYPE_RUNNER = 12u;

    // The word at a byte offset of a stored record, for checks that read the bytes independently of the record fields
    std::uint32_t GetU32(const std::uint8_t* record, size_t offset);
    void SetU32(std::uint8_t* record, size_t offset, std::uint32_t value);

    // The element type number of a type name, or FX_ELEM_TYPE_COUNT
    unsigned ElemTypeByName(const std::string& name);

    // The number of visual pointers of an element whose visuals are an array (a decal, or more than one visual); 0 for
    // the one visual an element record holds itself
    size_t VisualSlots(const JsonFxElem& elem);

    // The size the game's tools give an effect: the effect, element, sample, visual array, trail, spark fountain and
    // spot light records and the effect's name
    std::int32_t TotalSize(const std::string& name, const JsonFxEffect& effect);

    // Every value field but totalSize
    void ReadEffect(const FxEffectDefRecord& record, JsonFxEffect& effect);
    void WriteEffect(const JsonFxEffect& effect, FxEffectDefRecord& record);

    // looping: the element is in the effect's looping list (its spawn field is FxSpawnDefLooping)
    void ReadElem(const FxElemDefRecord& record, bool looping, JsonFxElem& elem);
    bool WriteElem(const JsonFxElem& elem, bool looping, FxElemDefRecord& record, std::string& error);

    void ReadVelSample(const FxVelStateSampleRecord& record, JsonFxVelStateSample& sample);
    void WriteVelSample(const JsonFxVelStateSample& sample, FxVelStateSampleRecord& record);
    void ReadVisSample(const FxVisStateSampleRecord& record, JsonFxVisStateSample& sample);
    bool WriteVisSample(const JsonFxVisStateSample& sample, FxVisStateSampleRecord& record, std::string& error);

    void ReadTrail(const FxTrailDefRecord& record, JsonFxTrail& trail);
    void WriteTrail(const JsonFxTrail& trail, FxTrailDefRecord& record);
    void ReadTrailVertex(const FxTrailVertexRecord& record, JsonFxTrailVertex& vertex);
    void WriteTrailVertex(const JsonFxTrailVertex& vertex, FxTrailVertexRecord& record);

    void ReadSparkFountain(const FxSparkFountainRecord& record, JsonFxSparkFountain& sparkFountain);
    void WriteSparkFountain(const JsonFxSparkFountain& sparkFountain, FxSparkFountainRecord& record);
    void ReadSpotLight(const FxSpotLightRecord& record, JsonFxSpotLight& spotLight);
    void WriteSpotLight(const JsonFxSpotLight& spotLight, FxSpotLightRecord& record);
} // namespace IW5Xenon::fx_record
