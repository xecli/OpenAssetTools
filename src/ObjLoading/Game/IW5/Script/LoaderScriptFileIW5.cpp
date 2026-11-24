#include "LoaderScriptFileIW5.h"

#include "Game/IW5/IW5.h"
#include "Pool/GlobalAssetPool.h"
#include "Utils/Logging/Log.h"

#include <cstring>
#include <filesystem>
#include <format>
#include <iostream>

using namespace IW5;

namespace
{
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
            // See https://github.com/xensik/gsc-tool#file-format for an in-depth explanation about the .gscbin format
            const auto file = m_search_path.Open(std::format("{}.gscbin", assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* scriptFile = m_memory.Alloc<ScriptFile>();
            if (!script::LoadGscBinIW5(assetName, *file.m_stream, file.m_length, m_memory, *scriptFile, false))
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
    bool LoadGscBinIW5(
        const std::string& assetName, std::istream& stream, const int64_t length, MemoryManager& memory, ScriptFile& scriptFile, const bool allowEmptyBuffers)
    {
        const auto fileBuffer = std::make_unique<char[]>(static_cast<size_t>(length));
        stream.read(fileBuffer.get(), length);
        if (stream.gcount() != length)
            return false;

        scriptFile.name = memory.Dup(assetName.c_str());

        // Retrieve data from the buffer
        size_t offset = 0;

        // Read past the name pointer, we will use the one from assetName
        offset += strlen(fileBuffer.get()) + 1;

        std::memcpy(&scriptFile.compressedLen, fileBuffer.get() + offset, sizeof(scriptFile.compressedLen));
        offset += sizeof(scriptFile.compressedLen);

        std::memcpy(&scriptFile.len, fileBuffer.get() + offset, sizeof(scriptFile.len));
        offset += sizeof(scriptFile.len);

        std::memcpy(&scriptFile.bytecodeLen, fileBuffer.get() + offset, sizeof(scriptFile.bytecodeLen));
        offset += sizeof(scriptFile.bytecodeLen);

        if (scriptFile.compressedLen < 0 || scriptFile.bytecodeLen < 0
            || ((scriptFile.compressedLen == 0 || scriptFile.bytecodeLen == 0) && !allowEmptyBuffers))
        {
            con::error("Invalid length of the buffers in {} specified", assetName);
            return false;
        }

        if (offset + static_cast<size_t>(scriptFile.compressedLen + scriptFile.bytecodeLen) > static_cast<size_t>(length))
        {
            con::error("Specified length in {} GSC BIN structure exceeds the actual file size", assetName);
            return false;
        }

        // A script without compressed source has no source buffer, one without bytecode no bytecode buffer.
        if (scriptFile.compressedLen == 0)
            scriptFile.buffer = nullptr;
        else
        {
            scriptFile.buffer = memory.Alloc<char>(scriptFile.compressedLen);
            std::memcpy(const_cast<char*>(scriptFile.buffer), fileBuffer.get() + offset, scriptFile.compressedLen);
            offset += scriptFile.compressedLen;
        }

        if (scriptFile.bytecodeLen == 0)
        {
            scriptFile.bytecode = nullptr;
            return true;
        }

        scriptFile.bytecode = memory.Alloc<unsigned char>(scriptFile.bytecodeLen);
        std::memcpy(scriptFile.bytecode, fileBuffer.get() + offset, scriptFile.bytecodeLen);

        return true;
    }

    std::unique_ptr<AssetCreator<AssetScript>> CreateLoaderIW5(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<ScriptLoader>(memory, searchPath);
    }
} // namespace script
