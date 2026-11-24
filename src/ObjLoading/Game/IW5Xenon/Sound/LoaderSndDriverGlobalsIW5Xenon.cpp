#include "LoaderSndDriverGlobalsIW5Xenon.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/Sound/SndDriverGlobalsCommonIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <cstdint>

using namespace IW5Xenon;

namespace
{
    // Reads the reverb settings table the dumper writes, big-endian as the fastfile stores it.
    class SndDriverGlobalsLoader final : public AssetCreator<AssetSndDriverGlobals>
    {
    public:
        SndDriverGlobalsLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(snd_driver_globals::GetFileNameForAssetIW5Xenon(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            if (file.m_length != static_cast<int64_t>(snd_driver_globals::REVERB_SETTINGS_SIZE_IW5XENON))
            {
                con::error("Sound driver globals \"{}\" must be {} bytes, the file has {}",
                           assetName,
                           snd_driver_globals::REVERB_SETTINGS_SIZE_IW5XENON,
                           file.m_length);
                return AssetCreationResult::Failure();
            }

            auto* globals = m_memory.Alloc<SndDriverGlobals>();
            globals->name = m_memory.Dup(assetName.c_str());
            globals->reverbSettings = m_memory.Alloc<XaReverbSettings>(SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT);
            file.m_stream->read(reinterpret_cast<char*>(globals->reverbSettings),
                                static_cast<std::streamsize>(snd_driver_globals::REVERB_SETTINGS_SIZE_IW5XENON));
            if (file.m_stream->gcount() != static_cast<std::streamsize>(snd_driver_globals::REVERB_SETTINGS_SIZE_IW5XENON))
            {
                con::error("Failed to read sound driver globals \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }
            for (auto i = 0u; i < SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT; i++)
                EndianSwapXaReverbSettings(globals->reverbSettings[i]);

            return AssetCreationResult::Success(context.AddAsset<AssetSndDriverGlobals>(assetName, globals));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace snd_driver_globals
{
    std::unique_ptr<AssetCreator<AssetSndDriverGlobals>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<SndDriverGlobalsLoader>(memory, searchPath);
    }
} // namespace snd_driver_globals
