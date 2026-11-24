#pragma once

#include "Techset/CommonTechset.h"

#include <type_traits>

namespace IW5Xenon
{
    // MaterialTechniqueType of the Xbox 360 build. It is the IW5 PC list without the instanced techniques; the names are
    // the ones IW5 PC techset files use.
    static inline const char* techniqueTypeNames[]{
        "depth prepass",
        "build floatz",
        "build shadowmap depth",
        "build shadowmap color",
        "unlit",
        "emissive",
        "emissive dfog",
        "emissive shadow",
        "emissive shadow dfog",
        "lit",
        "lit dfog",
        "lit sun",
        "lit sun dfog",
        "lit sun shadow",
        "lit sun shadow dfog",
        "lit spot",
        "lit spot dfog",
        "lit spot shadow",
        "lit spot shadow dfog",
        "lit spot shadow cucoloris",
        "lit spot shadow cucoloris dfog",
        "lit omni",
        "lit omni dfog",
        "lit omni shadow",
        "lit omni shadow dfog",
        "light spot",
        "light omni",
        "light spot shadow",
        "light spot shadow cucoloris",
        "fakelight normal",
        "fakelight view",
        "sunlight preview",
        "case texture",
        "solid wireframe",
        "shaded wireframe",
        "thermal",
        "debug bumpmap",
    };
    static constexpr auto TECHNIQUE_COUNT = std::extent_v<decltype(techniqueTypeNames)>;
    static_assert(TECHNIQUE_COUNT == 37u);
    static inline techset::CommonTechniqueTypeNames commonTechniqueTypeNames(techniqueTypeNames, TECHNIQUE_COUNT);
} // namespace IW5Xenon
