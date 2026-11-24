#include "AutoSearchPathsIW5Xenon.h"

const std::vector<std::string>& AutoSearchPathsIW5Xenon::RecognizedZoneDirs() const
{
    static std::vector<std::string> recognizedZoneDirs = {
        "zone",
        "zone/english",
        "zone/french",
        "zone/german",
        "zone/italian",
        "zone/spanish",
        "zone/british",
        "zone/russian",
        "zone/polish",
        "zone/korean",
        "zone/taiwanese",
        "zone/japanese",
        "zone/chinese",
        "zone/thai",
        "zone/leet",
        "zone/czech",
        "zone/dlc",
    };
    return recognizedZoneDirs;
}

const std::vector<std::string>& AutoSearchPathsIW5Xenon::AdditionalSearchPaths() const
{
    static std::vector<std::string> additionalSearchPaths = {
        "main",
    };
    return additionalSearchPaths;
}
