#pragma once

#include "Loading/StreamProcessor.h"

#include <memory>

namespace processor
{
    // XMem's framed LZX stream. The dictionary is retained between 32 KiB frames.
    std::unique_ptr<StreamProcessor> CreateProcessorLzx(unsigned windowBits);
} // namespace processor
