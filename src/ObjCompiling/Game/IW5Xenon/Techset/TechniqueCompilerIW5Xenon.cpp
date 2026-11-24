#include "TechniqueCompilerIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Techset/LoaderPixelShaderIW5Xenon.h"
#include "Game/IW5Xenon/Techset/TechsetCommonIW5Xenon.h"
#include "Techset/LiteralConstsZoneState.h"
#include "Techset/TechsetCommon.h"
#include "TechsetNamesZoneStateIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <array>
#include <cctype>
#include <charconv>
#include <cstring>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace IW5Xenon;

namespace
{
    // Argument types whose value points to a literal vector, and those that name a code constant. The other types
    // carry a code sampler or a material constant or texture name hash.
    bool IsLiteralArgument(const std::uint16_t type)
    {
        return type == 1u || type == 8u;
    }

    bool IsCodeConstArgument(const std::uint16_t type)
    {
        return type == 4u || type == 6u;
    }

    // Vertex shaders are not assets on the Xbox 360 build; a zone holds each one once, shared by every pass that uses it.
    class VertexShadersZoneState final : public IZoneAssetCreationState
    {
    public:
        void Inject(ZoneAssetCreationInjection& inject) override
        {
            m_memory = &inject.m_zone.Memory();
        }

        VertexShader* Find(const std::string& name) const
        {
            const auto found = m_shaders.find(name);
            return found != m_shaders.end() ? found->second : nullptr;
        }

        void Add(const std::string& name, VertexShader* shader)
        {
            m_shaders.emplace(name, shader);
        }

        // Vertex declarations are not assets either; passes with the same declaration share one.
        VertexDeclaration* GetDeclaration(const VertexDeclaration& declaration)
        {
            std::array<std::uint8_t, sizeof(VertexDeclaration)> key{};
            std::memcpy(key.data(), &declaration, key.size());
            const auto found = m_declarations.find(key);
            if (found != m_declarations.end())
                return found->second;

            auto* allocated = m_memory->Alloc<VertexDeclaration>();
            *allocated = declaration;
            m_declarations.emplace(key, allocated);
            return allocated;
        }

    private:
        MemoryManager* m_memory = nullptr;
        std::unordered_map<std::string, VertexShader*> m_shaders;
        std::map<std::array<std::uint8_t, sizeof(VertexDeclaration)>, VertexDeclaration*> m_declarations;
    };

    enum class TokenKind
    {
        WORD,
        STRING,
        PUNCTUATION,
        END,
    };

    struct Token
    {
        TokenKind kind;
        std::string text;
        unsigned line;
    };

    // Splits a technique file into words, quoted strings and the punctuation { } [ ] ;. Line comments are skipped.
    std::vector<Token> Tokenize(const std::string& text)
    {
        std::vector<Token> tokens;
        unsigned line = 1u;
        size_t pos = 0u;
        while (pos < text.size())
        {
            const auto c = text[pos];
            if (c == '\n')
            {
                line++;
                pos++;
            }
            else if (std::isspace(static_cast<unsigned char>(c)))
                pos++;
            else if (c == '/' && pos + 1u < text.size() && text[pos + 1u] == '/')
            {
                while (pos < text.size() && text[pos] != '\n')
                    pos++;
            }
            else if (c == '"')
            {
                const auto end = text.find('"', pos + 1u);
                if (end == std::string::npos)
                {
                    tokens.emplace_back(TokenKind::STRING, text.substr(pos + 1u), line);
                    pos = text.size();
                }
                else
                {
                    tokens.emplace_back(TokenKind::STRING, text.substr(pos + 1u, end - pos - 1u), line);
                    pos = end + 1u;
                }
            }
            else if (c == '{' || c == '}' || c == '[' || c == ']' || c == ';')
            {
                tokens.emplace_back(TokenKind::PUNCTUATION, std::string(1u, c), line);
                pos++;
            }
            else
            {
                const auto start = pos;
                while (pos < text.size() && !std::isspace(static_cast<unsigned char>(text[pos])) && std::strchr("{}[];\"", text[pos]) == nullptr)
                    pos++;
                tokens.emplace_back(TokenKind::WORD, text.substr(start, pos - start), line);
            }
        }
        tokens.emplace_back(TokenKind::END, std::string(), line);
        return tokens;
    }

    template<typename T> bool ParseInteger(const std::string& text, T& value)
    {
        const auto* begin = text.data();
        const auto* end = begin + text.size();
        auto base = 10;
        if (text.size() > 2u && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        {
            begin += 2;
            base = 16;
        }

        unsigned long long parsed = 0u;
        const auto [ptr, ec] = std::from_chars(begin, end, parsed, base);
        if (ec != std::errc() || ptr != end || begin == end || parsed > std::numeric_limits<T>::max())
            return false;

        value = static_cast<T>(parsed);
        return true;
    }

    bool ParseFloat(const std::string& text, float& value)
    {
        const auto* begin = text.data();
        const auto* end = begin + text.size();
        const auto [ptr, ec] = std::from_chars(begin, end, value);
        return ec == std::errc() && ptr == end && begin != end;
    }

    bool ParseHexBytes(const std::string& text, std::uint8_t* bytes, const size_t byteCount)
    {
        if (text.size() != byteCount * 2u)
            return false;

        for (auto i = 0u; i < byteCount; i++)
        {
            const auto [ptr, ec] = std::from_chars(&text[i * 2u], &text[i * 2u + 2u], bytes[i], 16);
            if (ec != std::errc() || ptr != &text[i * 2u + 2u])
                return false;
        }

        return true;
    }

    struct ParsedArgument
    {
        ShaderArgument argument;
        std::optional<std::array<float, 4>> literal;
    };

    struct ParsedPass
    {
        std::optional<std::string> vertexShaderMain;
        std::array<std::optional<std::string>, std::extent_v<decltype(MaterialPass::vertexShader)>> vertexShaders;
        std::optional<std::string> pixelShader;
        std::optional<VertexDeclaration> vertexDecl;
        std::uint8_t perPrimArgCount = 0u;
        std::uint8_t perObjArgCount = 0u;
        std::uint8_t stableArgCount = 0u;
        std::uint8_t customSamplerFlags = 0u;
        std::uint8_t precompiledIndex = 0u;
        std::uint8_t opaque65To67[3]{};
        std::vector<ParsedArgument> args;
    };

    struct ParsedTechnique
    {
        std::uint16_t flags = 0u;
        std::vector<ParsedPass> passes;
    };

    class TechniqueFileReader
    {
    public:
        TechniqueFileReader(std::string fileName, std::vector<Token> tokens)
            : m_file_name(std::move(fileName)),
              m_tokens(std::move(tokens)),
              m_pos(0u)
        {
        }

        std::optional<ParsedTechnique> Read()
        {
            ParsedTechnique technique;
            while (Peek().kind != TokenKind::END)
            {
                if (IsWord("flags"))
                {
                    Next();
                    if (!ReadInteger(technique.flags) || !ExpectSemicolon())
                        return std::nullopt;
                }
                else if (IsPunctuation('{'))
                {
                    Next();
                    auto pass = ReadPass();
                    if (!pass)
                        return std::nullopt;
                    technique.passes.emplace_back(std::move(*pass));
                }
                else
                    return Error("Expected \"flags\" or a pass");
            }

            if (technique.passes.empty())
                return Error("A technique needs at least one pass");
            if (technique.passes.size() > std::numeric_limits<decltype(MaterialTechnique::passCount)>::max())
                return Error("Too many passes");

            return technique;
        }

    private:
        const Token& Peek() const
        {
            return m_tokens[m_pos];
        }

        const Token& Next()
        {
            const auto& token = m_tokens[m_pos];
            if (token.kind != TokenKind::END)
                m_pos++;
            return token;
        }

        bool IsWord(const char* word) const
        {
            return Peek().kind == TokenKind::WORD && Peek().text == word;
        }

        bool IsPunctuation(const char c) const
        {
            return Peek().kind == TokenKind::PUNCTUATION && Peek().text[0] == c;
        }

        std::nullopt_t Error(const std::string& message) const
        {
            con::error("{}:{}: {}", m_file_name, Peek().line, message);
            return std::nullopt;
        }

        bool Fail(const std::string& message) const
        {
            Error(message);
            return false;
        }

        bool ExpectPunctuation(const char c)
        {
            if (!IsPunctuation(c))
                return Fail(std::format("Expected '{}'", c));
            Next();
            return true;
        }

        bool ExpectSemicolon()
        {
            return ExpectPunctuation(';');
        }

        bool ExpectWord(const char* word)
        {
            if (!IsWord(word))
                return Fail(std::format("Expected \"{}\"", word));
            Next();
            return true;
        }

        bool ReadString(std::string& value)
        {
            if (Peek().kind != TokenKind::STRING)
                return Fail("Expected a quoted name");
            value = Next().text;
            return true;
        }

        template<typename T> bool ReadInteger(T& value)
        {
            if (Peek().kind != TokenKind::WORD || !ParseInteger(Peek().text, value))
                return Fail("Expected an integer in range");
            Next();
            return true;
        }

        bool ReadFloat(float& value)
        {
            if (Peek().kind != TokenKind::WORD || !ParseFloat(Peek().text, value))
                return Fail("Expected a number");
            Next();
            return true;
        }

        bool ReadHexBytes(std::uint8_t* bytes, const size_t byteCount)
        {
            if (Peek().kind != TokenKind::WORD || !ParseHexBytes(Peek().text, bytes, byteCount))
                return Fail(std::format("Expected {} bytes as hexadecimal digits", byteCount));
            Next();
            return true;
        }

        // "rows <first>..<end>": the code constant rows from first up to, not including, end.
        bool ReadRowRange(std::uint8_t& firstRow, std::uint8_t& rowCount)
        {
            if (Peek().kind != TokenKind::WORD)
                return Fail("Expected a row range");

            const auto& text = Peek().text;
            const auto separator = text.find("..");
            std::uint8_t endRow = 0u;
            if (separator == std::string::npos || !ParseInteger(text.substr(0u, separator), firstRow) || !ParseInteger(text.substr(separator + 2u), endRow)
                || endRow < firstRow)
                return Fail("Expected a row range <first>..<end>");

            rowCount = static_cast<std::uint8_t>(endRow - firstRow);
            Next();
            return true;
        }

        bool ReadArgument(ParsedPass& pass)
        {
            ParsedArgument parsed{};
            auto& argument = parsed.argument;
            if (!ExpectWord("type") || !ReadInteger(argument.type) || !ExpectWord("dest") || !ReadInteger(argument.dest))
                return false;

            if (IsWord("literal"))
            {
                Next();
                if (!IsLiteralArgument(argument.type))
                    return Fail("Only argument types 1 and 8 take a literal");
                std::array<float, 4> literal{};
                for (auto& component : literal)
                {
                    if (!ReadFloat(component))
                        return false;
                }
                parsed.literal = literal;
            }
            else if (IsWord("codeConst"))
            {
                Next();
                if (!IsCodeConstArgument(argument.type))
                    return Fail("Only argument types 4 and 6 take a code constant");
                if (!ReadInteger(argument.u.codeConst.index) || !ExpectWord("rows")
                    || !ReadRowRange(argument.u.codeConst.firstRow, argument.u.codeConst.rowCount))
                    return false;
            }
            else if (IsWord("value"))
            {
                Next();
                if (IsLiteralArgument(argument.type) || IsCodeConstArgument(argument.type))
                    return Fail("Argument types 1, 4, 6 and 8 do not take a value");
                if (!ReadInteger(argument.u.nameHash))
                    return false;
            }
            else if (!IsLiteralArgument(argument.type))
                return Fail("Expected \"literal\", \"codeConst\" or \"value\"");

            if (!ExpectSemicolon())
                return false;

            pass.args.emplace_back(parsed);
            return true;
        }

        std::optional<ParsedPass> ReadPass()
        {
            ParsedPass pass;
            while (!IsPunctuation('}'))
            {
                if (Peek().kind == TokenKind::END)
                    return Error("Expected '}'");

                bool success;
                if (IsWord("vertexShader"))
                {
                    Next();
                    std::string name;
                    if (IsPunctuation('['))
                    {
                        Next();
                        size_t index = 0u;
                        success = ReadInteger(index) && ExpectPunctuation(']');
                        if (success && index >= pass.vertexShaders.size())
                            success = Fail(std::format("Vertex shader index must be below {}", pass.vertexShaders.size()));
                        if (success)
                            success = ReadString(name) && ExpectSemicolon();
                        if (success)
                            pass.vertexShaders[index] = std::move(name);
                    }
                    else
                    {
                        success = ReadString(name) && ExpectSemicolon();
                        if (success)
                            pass.vertexShaderMain = std::move(name);
                    }
                }
                else if (IsWord("pixelShader"))
                {
                    Next();
                    std::string name;
                    success = ReadString(name) && ExpectSemicolon();
                    if (success)
                        pass.pixelShader = std::move(name);
                }
                else if (IsWord("vertexDecl"))
                {
                    Next();
                    VertexDeclaration declaration{};
                    success = ReadHexBytes(reinterpret_cast<std::uint8_t*>(&declaration), sizeof(declaration)) && ExpectSemicolon();
                    if (success)
                        pass.vertexDecl = declaration;
                }
                else if (IsWord("perPrimArgs"))
                {
                    Next();
                    success = ReadInteger(pass.perPrimArgCount) && ExpectSemicolon();
                }
                else if (IsWord("perObjArgs"))
                {
                    Next();
                    success = ReadInteger(pass.perObjArgCount) && ExpectSemicolon();
                }
                else if (IsWord("stableArgs"))
                {
                    Next();
                    success = ReadInteger(pass.stableArgCount) && ExpectSemicolon();
                }
                else if (IsWord("customSamplerFlags"))
                {
                    Next();
                    success = ReadInteger(pass.customSamplerFlags) && ExpectSemicolon();
                }
                else if (IsWord("precompiledIndex"))
                {
                    Next();
                    success = ReadInteger(pass.precompiledIndex) && ExpectSemicolon();
                }
                else if (IsWord("opaque65To67"))
                {
                    Next();
                    success = ReadHexBytes(pass.opaque65To67, sizeof(pass.opaque65To67)) && ExpectSemicolon();
                }
                else if (IsWord("arg"))
                {
                    Next();
                    success = ReadArgument(pass);
                }
                else
                    return Error(std::format("Unknown pass statement \"{}\"", Peek().text));

                if (!success)
                    return std::nullopt;
            }
            Next();

            const auto argCount = static_cast<size_t>(pass.perPrimArgCount) + pass.perObjArgCount + pass.stableArgCount;
            if (pass.args.size() != argCount)
                return Error(std::format("The pass lists {} arguments but its counts add up to {}", pass.args.size(), argCount));

            return pass;
        }

        std::string m_file_name;
        std::vector<Token> m_tokens;
        size_t m_pos;
    };

    class TechniqueCompilerIW5Xenon final : public SubAssetCreator<SubAssetTechnique>
    {
    public:
        TechniqueCompilerIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateSubAsset(const std::string& subAssetName, AssetCreationContext& context) override
        {
            const auto fileName = techset::GetFileNameForTechniqueName(subAssetName);
            const auto file = m_search_path.Open(fileName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            std::ostringstream text;
            text << file.m_stream->rdbuf();

            TechniqueFileReader reader(fileName, Tokenize(text.str()));
            const auto parsed = reader.Read();
            if (!parsed)
                return AssetCreationResult::Failure();

            auto* technique = ConvertTechnique(subAssetName, *parsed, context);
            if (!technique)
                return AssetCreationResult::Failure();

            return AssetCreationResult::Success(context.AddSubAsset(AssetRegistration<SubAssetTechnique>(subAssetName, technique)));
        }

    private:
        VertexShader* LoadVertexShader(const std::string& name, AssetCreationContext& context) const
        {
            auto& shaders = context.GetZoneAssetCreationState<VertexShadersZoneState>();
            if (auto* existing = shaders.Find(name))
                return existing;

            ShaderLoadDef program{};
            bool failure = false;
            if (!techset::LoadShaderProgramIW5Xenon(m_memory,
                                                    m_search_path,
                                                    techset::GetFileNameForVertexShaderIW5Xenon(name, techset::XenonShaderProgramPart::CACHED),
                                                    techset::GetFileNameForVertexShaderIW5Xenon(name, techset::XenonShaderProgramPart::PHYSICAL),
                                                    program,
                                                    failure))
            {
                con::error("Could not find vertex shader \"{}\"", name);
                return nullptr;
            }
            if (failure)
                return nullptr;

            auto* shader = m_memory.Alloc<VertexShader>();
            shader->name = context.GetZoneAssetCreationState<techset::TechsetNamesZoneStateIW5Xenon>().GetName(name);
            shader->program = program;
            shaders.Add(name, shader);

            return shader;
        }

        bool ConvertPass(const ParsedPass& parsed, MaterialPass& pass, AssetCreationContext& context) const
        {
            if (parsed.pixelShader)
            {
                auto* pixelShader = context.LoadDependency<AssetPixelShader>(*parsed.pixelShader);
                if (!pixelShader)
                {
                    con::error("Could not find pixel shader \"{}\"", *parsed.pixelShader);
                    return false;
                }
                pass.pixelShader = pixelShader->Asset();

                if (pass.pixelShader->name)
                    pass.pixelShader->name = context.GetZoneAssetCreationState<techset::TechsetNamesZoneStateIW5Xenon>().ShareName(pass.pixelShader->name);
            }

            if (parsed.vertexShaderMain)
            {
                pass.vertexShaderMain = LoadVertexShader(*parsed.vertexShaderMain, context);
                if (!pass.vertexShaderMain)
                    return false;
            }
            for (auto i = 0u; i < parsed.vertexShaders.size(); i++)
            {
                if (!parsed.vertexShaders[i])
                    continue;
                pass.vertexShader[i] = LoadVertexShader(*parsed.vertexShaders[i], context);
                if (!pass.vertexShader[i])
                    return false;
            }

            if (parsed.vertexDecl)
                pass.vertexDecl = context.GetZoneAssetCreationState<VertexShadersZoneState>().GetDeclaration(*parsed.vertexDecl);

            pass.perPrimArgCount = parsed.perPrimArgCount;
            pass.perObjArgCount = parsed.perObjArgCount;
            pass.stableArgCount = parsed.stableArgCount;
            pass.customSamplerFlags = parsed.customSamplerFlags;
            pass.precompiledIndex = parsed.precompiledIndex;
            std::memcpy(pass.opaque65To67, parsed.opaque65To67, sizeof(pass.opaque65To67));

            if (!parsed.args.empty())
            {
                auto& literals = context.GetZoneAssetCreationState<techset::LiteralConstsZoneState<float>>();
                pass.args = m_memory.Alloc<ShaderArgument>(parsed.args.size());
                for (auto i = 0u; i < parsed.args.size(); i++)
                {
                    pass.args[i] = parsed.args[i].argument;
                    if (parsed.args[i].literal)
                        pass.args[i].u.literalConst = literals.GetAllocatedLiteral(techset::LiteralConst<float>(*parsed.args[i].literal))->GamePtr();
                }
            }

            return true;
        }

        MaterialTechnique* ConvertTechnique(const std::string& name, const ParsedTechnique& parsed, AssetCreationContext& context) const
        {
            auto* technique = m_memory.Alloc<MaterialTechnique>();
            technique->name = context.GetZoneAssetCreationState<techset::TechsetNamesZoneStateIW5Xenon>().GetName(name);
            technique->flags = parsed.flags;
            technique->passCount = static_cast<std::uint16_t>(parsed.passes.size());
            technique->passArray = m_memory.Alloc<MaterialPass>(parsed.passes.size());

            for (auto i = 0u; i < parsed.passes.size(); i++)
            {
                if (!ConvertPass(parsed.passes[i], technique->passArray[i], context))
                {
                    con::error("Could not compile pass {} of technique \"{}\"", i, name);
                    return nullptr;
                }
            }

            return technique;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace techset
{
    std::unique_ptr<ISubAssetCreator> CreateTechniqueCompilerIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<TechniqueCompilerIW5Xenon>(memory, searchPath);
    }
} // namespace techset
