#pragma once

#include "Image/GfxImageRecordIW5Xenon.h"
#include "Utils/Arguments/ArgumentParser.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class XenonImageConverterArgs
{
public:
    XenonImageConverterArgs();
    bool ParseArgs(int argc, const char** argv, bool& shouldContinue);

    std::vector<std::string> m_files_to_convert;

    // Fields of the GfxImage record; the defaults are those of most stock images.
    image::iw5xenon::GfxImageRecordFields m_record_fields;
    std::optional<std::uint16_t> m_swizzle;
    // Writes the .dds files given as PNG instead of converting images
    bool m_dds_to_png;

private:
    static void PrintUsage();
    static void PrintVersion();
    bool ParseNumber(const CommandLineOption* option, std::uint32_t max, std::uint32_t& value);

    ArgumentParser m_argument_parser;
};
