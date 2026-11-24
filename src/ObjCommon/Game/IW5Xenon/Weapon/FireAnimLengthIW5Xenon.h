#pragma once

#include "Game/IW5Xenon/IW5Xenon.h"

// The game's linker sets the fire animation lengths of a weapon (WeaponCompleteDef +0x8C and +0x90) from its fire
// animations: fireAnimLength from the fire animation, fireAnimLengthAkimbo from the right-handed one. The dumped weapon
// file names both lengths (the animation can be in another zone, and a zone linked from weapon files alone holds none);
// a weapon file without them takes the lengths from the animations the zone or a loaded zone holds.
namespace IW5Xenon::fire_anim_length
{
    inline constexpr auto KEY = "fireAnimLength";
    inline constexpr auto KEY_AKIMBO = "fireAnimLengthAkimbo";

    // The length of an animation in milliseconds, from its frames and frame rate.
    [[nodiscard]] inline int AnimLengthMsec(const XAnimParts& anim)
    {
        if (anim.framerate <= 0.0f)
            return 0;

        return static_cast<int>(static_cast<float>(anim.numframes) / anim.framerate * 1000.0f);
    }
} // namespace IW5Xenon::fire_anim_length
