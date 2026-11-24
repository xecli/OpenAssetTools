#pragma once

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Utils/Endianness.h"

#include <bit>
#include <cstdint>
#include <type_traits>

namespace IW5Xenon
{
    template<typename T>
        requires std::is_integral_v<T>
    inline void EndianSwap(T& value)
    {
        value = endianness::FromBigEndian(value);
    }

    template<typename T>
        requires std::is_enum_v<T>
    inline void EndianSwap(T& value)
    {
        auto raw = static_cast<std::underlying_type_t<T>>(value);
        EndianSwap(raw);
        value = static_cast<T>(raw);
    }

    template<typename T> inline void EndianSwap(T*& pointer)
    {
        auto raw = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pointer));
        EndianSwap(raw);
        pointer = reinterpret_cast<T*>(static_cast<std::uintptr_t>(raw));
    }

    inline void EndianSwap(float& value)
    {
        auto raw = std::bit_cast<std::uint32_t>(value);
        EndianSwap(raw);
        value = std::bit_cast<float>(raw);
    }

    inline void EndianSwapRawFile(IW5::RawFile& value)
    {
        EndianSwap(value.name);
        EndianSwap(value.compressedLen);
        EndianSwap(value.len);
        EndianSwap(value.buffer);
    }

    inline void EndianSwapScriptFile(IW5::ScriptFile& value)
    {
        EndianSwap(value.name);
        EndianSwap(value.compressedLen);
        EndianSwap(value.len);
        EndianSwap(value.bytecodeLen);
        EndianSwap(value.buffer);
        EndianSwap(value.bytecode);
    }

    inline void EndianSwapLocalizeEntry(IW5::LocalizeEntry& value)
    {
        EndianSwap(value.value);
        EndianSwap(value.name);
    }

    inline void EndianSwapStringTable(IW5::StringTable& value)
    {
        EndianSwap(value.name);
        EndianSwap(value.columnCount);
        EndianSwap(value.rowCount);
        EndianSwap(value.values);
    }

    inline void EndianSwapStringTableCell(IW5::StringTableCell& value)
    {
        EndianSwap(value.string);
        EndianSwap(value.hash);
    }

    inline void EndianSwapPhysPreset(IW5::PhysPreset& value)
    {
        EndianSwap(value.name);
        EndianSwap(value.type);
        EndianSwap(value.mass);
        EndianSwap(value.bounce);
        EndianSwap(value.friction);
        EndianSwap(value.bulletForceScale);
        EndianSwap(value.explosiveForceScale);
        EndianSwap(value.sndAliasPrefix);
        EndianSwap(value.piecesSpreadFraction);
        EndianSwap(value.piecesUpwardVelocity);
        EndianSwap(value.minMomentum);
        EndianSwap(value.maxMomentum);
        EndianSwap(value.minPitch);
        EndianSwap(value.maxPitch);
        EndianSwap(value.volumeType);
        EndianSwap(value.pitchType);
    }

    inline void EndianSwapXaReverbSettings(XaReverbSettings& value)
    {
        EndianSwap(value.presetOverridden);
        auto& settings = value.reverbSettings;
        EndianSwap(settings.ReflectionsDelay);
        EndianSwap(settings.RoomFilterFreq);
        EndianSwap(settings.RoomFilterMain);
        EndianSwap(settings.RoomFilterHF);
        EndianSwap(settings.ReflectionsGain);
        EndianSwap(settings.ReverbGain);
        EndianSwap(settings.DecayTime);
        EndianSwap(settings.Density);
        EndianSwap(settings.RoomSize);
    }

    // The SndCurve values after the name; swapping twice restores the original order.
    inline void EndianSwapSoundCurveValues(SoundCurve& value)
    {
        EndianSwap(value.knotCount);
        for (auto& knot : value.knots)
        {
            EndianSwap(knot[0]);
            EndianSwap(knot[1]);
        }
    }

} // namespace IW5Xenon
