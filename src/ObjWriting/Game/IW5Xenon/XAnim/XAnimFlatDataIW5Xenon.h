#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <optional>
#include <string>
#include <vector>

namespace IW5Xenon
{
    // The IW5 PC streams converted from an Xbox 360 animation's flat data.
    struct XAnimPcFlatData
    {
        std::vector<short> dataShort;
        std::vector<int> dataInt;
        std::vector<short> randomDataShort;
    };

    // Converts the console flat data (seven rotation part types, packed quaternions) into the IW5 PC layout and
    // fills an IW5 XAnimParts that points into data and into the console asset. Returns an error message when
    // the console streams do not hold what the part counts need.
    std::optional<std::string> ConvertXAnimFlatData(const XAnimParts& parts, XAnimPcFlatData& data, IW5::XAnimParts& out);
} // namespace IW5Xenon
