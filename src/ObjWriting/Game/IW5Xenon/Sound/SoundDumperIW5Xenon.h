#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <string>
#include <vector>

namespace sound
{
    // Writes each loaded sound's XMA data in a RIFF XMA2 container (.xma), which common audio tools decode.
    class LoadedSoundDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetLoadedSound>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetLoadedSound::Type>& asset) override;

    private:
        static void PutRecordChunk(std::vector<char>& out, const IW5Xenon::LoadedSound& sound);
        static void WriteRiff(AssetDumpingContext& context, const std::string& fileName, std::vector<char>& out);
    };

    // Writes each sound alias list as a CSV table with one row per alias and language variant.
    class AliasDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetSound>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetSound::Type>& asset) override;
    };
} // namespace sound
