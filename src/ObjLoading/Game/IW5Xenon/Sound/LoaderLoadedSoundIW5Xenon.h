#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace sound
{
    // Creates a loaded sound from its RIFF XMA2 file (sound/<name>.xma), as the loaded sound dumper writes it.
    std::unique_ptr<AssetCreator<IW5Xenon::AssetLoadedSound>> CreateLoadedSoundLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace sound
