#include "LoaderPixelShaderIW5Xenon.h"

#include "Game/IW5Xenon/Techset/TechsetCommonIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <cstdint>
#include <limits>

using namespace IW5Xenon;

namespace
{
    // Reads one program part. A missing file leaves the part empty.
    bool LoadProgramPart(
        MemoryManager& memory, ISearchPath& searchPath, const std::string& fileName, std::uint8_t*& bytes, std::uint16_t& byteCount, bool& failure)
    {
        bytes = nullptr;
        byteCount = 0u;

        const auto file = searchPath.Open(fileName);
        if (!file.IsOpen())
            return false;

        // The program sizes are 16-bit fields. An empty file stands for a shader without that part.
        if (file.m_length == 0)
            return true;
        if (file.m_length < 0 || file.m_length > std::numeric_limits<std::uint16_t>::max())
        {
            con::error("Invalid shader program \"{}\": size must be at most {} bytes", fileName, std::numeric_limits<std::uint16_t>::max());
            failure = true;
            return true;
        }

        auto* buffer = memory.Alloc<std::uint8_t>(static_cast<size_t>(file.m_length));
        file.m_stream->read(reinterpret_cast<char*>(buffer), file.m_length);
        if (file.m_stream->gcount() != file.m_length)
        {
            con::error("Could not read shader program \"{}\"", fileName);
            failure = true;
            return true;
        }

        bytes = buffer;
        byteCount = static_cast<std::uint16_t>(file.m_length);
        return true;
    }

    class PixelShaderLoaderIW5Xenon final : public AssetCreator<AssetPixelShader>
    {
    public:
        PixelShaderLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            ShaderLoadDef program{};
            bool failure = false;
            if (!techset::LoadShaderProgramIW5Xenon(m_memory,
                                                    m_search_path,
                                                    techset::GetFileNameForPixelShaderIW5Xenon(assetName, techset::XenonShaderProgramPart::CACHED),
                                                    techset::GetFileNameForPixelShaderIW5Xenon(assetName, techset::XenonShaderProgramPart::PHYSICAL),
                                                    program,
                                                    failure))
                return AssetCreationResult::NoAction();
            if (failure)
                return AssetCreationResult::Failure();

            auto* pixelShader = m_memory.Alloc<PixelShader>();
            pixelShader->name = m_memory.Dup(assetName.c_str());
            pixelShader->program = program;

            return AssetCreationResult::Success(context.AddAsset<AssetPixelShader>(assetName, pixelShader));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace techset
{
    bool LoadShaderProgramIW5Xenon(MemoryManager& memory,
                                   ISearchPath& searchPath,
                                   const std::string& cachedFileName,
                                   const std::string& physicalFileName,
                                   ShaderLoadDef& program,
                                   bool& failure)
    {
        program = {};
        const auto foundCached = LoadProgramPart(memory, searchPath, cachedFileName, program.cachedProgram, program.cachedBytes, failure);
        const auto foundPhysical = LoadProgramPart(memory, searchPath, physicalFileName, program.physicalProgram, program.physicalBytes, failure);

        return foundCached || foundPhysical;
    }

    std::unique_ptr<AssetCreator<AssetPixelShader>> CreatePixelShaderLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<PixelShaderLoaderIW5Xenon>(memory, searchPath);
    }
} // namespace techset
