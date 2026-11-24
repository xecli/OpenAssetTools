#include "LoaderScriptFileIW5Xenon.h"

#include "Game/IW5/Script/LoaderScriptFileIW5.h"

#include <format>

using namespace IW5Xenon;

namespace
{
    // The Xbox 360 build stores IW5::ScriptFile, so the .gscbin files are read like the PC ones. Stock zones hold
    // scripts with no bytecode, and code_post_gfx_mp's $default has no compressed source either (all lengths zero),
    // so those are accepted.
    class ScriptLoader final : public AssetCreator<AssetScript>
    {
    public:
        ScriptLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(std::format("{}.gscbin", assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* scriptFile = m_memory.Alloc<IW5::ScriptFile>();
            if (!script::LoadGscBinIW5(assetName, *file.m_stream, file.m_length, m_memory, *scriptFile, true))
                return AssetCreationResult::Failure();

            return AssetCreationResult::Success(context.AddAsset<AssetScript>(assetName, scriptFile));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace script
{
    std::unique_ptr<AssetCreator<AssetScript>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<ScriptLoader>(memory, searchPath);
    }
} // namespace script
