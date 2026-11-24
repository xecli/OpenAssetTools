#pragma once

#include "Loading/ILoadingStep.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

struct ZoneImageHeaders
{
    std::uint32_t languageFlags = 0u;
    std::uint32_t imageCount = 0u;      // records per language
    std::vector<std::uint8_t> records;  // 12 * imageCount * languages bytes, as stored
    std::array<std::uint8_t, 8> tail{}; // the two trailing words, as stored
};

namespace step
{
    // Called only after the complete header has been consumed successfully.
    std::unique_ptr<ILoadingStep> CreateStepSkipZoneImageHeaders(std::function<void(std::uint32_t)> onLanguageFlags = {});

    // Same layout, but keeps the image records and trailing words for the caller.
    std::unique_ptr<ILoadingStep> CreateStepReadZoneImageHeaders(std::function<void(ZoneImageHeaders&&)> onHeaders);
} // namespace step
