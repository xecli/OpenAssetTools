#include "XenonImageConverterArgs.h"

#include "GitVersion.h"
#include "Utils/Arguments/UsageInformation.h"
#include "Utils/Logging/Log.h"

#include <format>
#include <string>
#include <type_traits>

// clang-format off
const CommandLineOption* const OPTION_HELP =
    CommandLineOption::Builder::Create()
    .WithShortName("?")
    .WithLongName("help")
    .WithDescription("Displays usage information.")
    .Build();

const CommandLineOption* const OPTION_VERSION =
    CommandLineOption::Builder::Create()
    .WithLongName("version")
    .WithDescription("Prints the application version.")
    .Build();

const CommandLineOption* const OPTION_VERBOSE =
    CommandLineOption::Builder::Create()
    .WithShortName("v")
    .WithLongName("verbose")
    .WithDescription("Outputs a lot more and more detailed messages.")
    .Build();

const CommandLineOption* const OPTION_NO_COLOR =
    CommandLineOption::Builder::Create()
    .WithLongName("no-color")
    .WithDescription("Disables colored terminal output.")
    .Build();

const CommandLineOption* const OPTION_PNG =
    CommandLineOption::Builder::Create()
    .WithLongName("png")
    .WithDescription("Writes the .dds files (for example those the Unlinker dumps) as <name>.png instead of converting them.")
    .Build();

const CommandLineOption* const OPTION_SEMANTIC =
    CommandLineOption::Builder::Create()
    .WithLongName("semantic")
    .WithDescription("Sets the semantic field of the GfxImage record. Defaults to 0.")
    .WithParameter("value")
    .Build();

const CommandLineOption* const OPTION_CATEGORY =
    CommandLineOption::Builder::Create()
    .WithLongName("category")
    .WithDescription("Sets the category field of the GfxImage record. Defaults to 3.")
    .WithParameter("value")
    .Build();

const CommandLineOption* const OPTION_FLAGS =
    CommandLineOption::Builder::Create()
    .WithLongName("flags")
    .WithDescription("Sets the flags field of the GfxImage record. Defaults to 0.")
    .WithParameter("value")
    .Build();

const CommandLineOption* const OPTION_SWIZZLE =
    CommandLineOption::Builder::Create()
    .WithLongName("swizzle")
    .WithDescription("Sets the fetch constant component selectors. Defaults to 0x60A (z, y, x, w) for 8_8_8_8 texels, "
                     "0x124 for alpha-only 8 bits and 0x688 (x, y, z, w) otherwise.")
    .WithParameter("value")
    .Build();
// clang-format on

const CommandLineOption* const COMMAND_LINE_OPTIONS[]{
    OPTION_HELP,
    OPTION_VERSION,
    OPTION_VERBOSE,
    OPTION_NO_COLOR,
    OPTION_PNG,
    OPTION_SEMANTIC,
    OPTION_CATEGORY,
    OPTION_FLAGS,
    OPTION_SWIZZLE,
};

XenonImageConverterArgs::XenonImageConverterArgs()
    : m_dds_to_png(false),
      m_argument_parser(COMMAND_LINE_OPTIONS, std::extent_v<decltype(COMMAND_LINE_OPTIONS)>)
{
}

void XenonImageConverterArgs::PrintUsage()
{
    UsageInformation usage("XenonImageConverter.exe");

    for (const auto* commandLineOption : COMMAND_LINE_OPTIONS)
    {
        usage.AddCommandLineOption(commandLineOption);
    }

    usage.AddArgument("fileToConvert");
    usage.SetVariableArguments(true);

    usage.Print();

    con::info("");
    con::info("Converts .png and .dds files into IW5 Xbox 360 images. Each file is written next to it as <name>.xbox360.img:");
    con::info("the GfxImage record (112 bytes) followed by the tiled, byte-swapped texture memory (base level, then the levels after it).");
}

void XenonImageConverterArgs::PrintVersion()
{
    con::info("OpenAssetTools XenonImageConverter {}", GIT_VERSION);
}

bool XenonImageConverterArgs::ParseNumber(const CommandLineOption* option, const std::uint32_t max, std::uint32_t& value)
{
    if (!m_argument_parser.IsOptionSpecified(option))
        return true;

    try
    {
        const auto number = std::stoul(m_argument_parser.GetValueForOption(option), nullptr, 0);
        if (number <= max)
        {
            value = static_cast<std::uint32_t>(number);
            return true;
        }
    }
    catch (const std::exception&)
    {
    }

    con::error("Option --{} needs a number up to {}", option->m_long_name, max);
    return false;
}

bool XenonImageConverterArgs::ParseArgs(const int argc, const char** argv, bool& shouldContinue)
{
    shouldContinue = true;
    if (!m_argument_parser.ParseArguments(argc, argv))
    {
        PrintUsage();
        return false;
    }

    if (m_argument_parser.IsOptionSpecified(OPTION_HELP))
    {
        PrintUsage();
        shouldContinue = false;
        return true;
    }

    if (m_argument_parser.IsOptionSpecified(OPTION_VERSION))
    {
        PrintVersion();
        shouldContinue = false;
        return true;
    }

    m_files_to_convert = m_argument_parser.GetArguments();
    if (m_files_to_convert.empty())
    {
        PrintUsage();
        return false;
    }

    if (m_argument_parser.IsOptionSpecified(OPTION_VERBOSE))
        con::set_log_level(con::LogLevel::DEBUG);
    else
        con::set_log_level(con::LogLevel::INFO);

    con::set_use_color(!m_argument_parser.IsOptionSpecified(OPTION_NO_COLOR));

    m_dds_to_png = m_argument_parser.IsOptionSpecified(OPTION_PNG);

    std::uint32_t semantic = m_record_fields.semantic, category = m_record_fields.category, flags = m_record_fields.flags, swizzle = 0;
    if (!ParseNumber(OPTION_SEMANTIC, 0xFFu, semantic) || !ParseNumber(OPTION_CATEGORY, 0xFFu, category) || !ParseNumber(OPTION_FLAGS, 0xFFu, flags)
        || !ParseNumber(OPTION_SWIZZLE, 0xFFFu, swizzle))
        return false;
    m_record_fields.semantic = static_cast<std::uint8_t>(semantic);
    m_record_fields.category = static_cast<std::uint8_t>(category);
    m_record_fields.flags = static_cast<std::uint8_t>(flags);
    if (m_argument_parser.IsOptionSpecified(OPTION_SWIZZLE))
        m_swizzle = static_cast<std::uint16_t>(swizzle);

    return true;
}
