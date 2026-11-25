#include "Log.h"

#include <format>
#include <fstream>
#include <iostream>
#include <mutex>

#ifdef _WIN32
#include <Windows.h>
#endif

namespace
{
    bool logLevelSet = false;

    bool globalUseColor = true;
    bool colorSet = false;

    std::mutex logFileMutex;
    std::ofstream logFile;

    void WriteToLogFile(const char* prefix, const std::string& str)
    {
        std::lock_guard lock(logFileMutex);
        if (logFile.is_open())
            logFile << prefix << str << '\n' << std::flush;
    }

    bool CanUseColor()
    {
#ifdef _WIN32
        DWORD dwMode = 0;
        const auto stdoutHandle = GetStdHandle(STD_OUTPUT_HANDLE);
        GetConsoleMode(stdoutHandle, &dwMode);
        if (!(dwMode & ENABLE_VIRTUAL_TERMINAL_PROCESSING))
        {
            SetConsoleMode(stdoutHandle, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
            dwMode = 0;
            GetConsoleMode(stdoutHandle, &dwMode);
            if (!(dwMode & ENABLE_VIRTUAL_TERMINAL_PROCESSING))
                return false;
        }

        const auto stderrHandle = GetStdHandle(STD_ERROR_HANDLE);
        GetConsoleMode(stderrHandle, &dwMode);
        if (!(dwMode & ENABLE_VIRTUAL_TERMINAL_PROCESSING))
        {
            SetConsoleMode(stderrHandle, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
            dwMode = 0;
            GetConsoleMode(stderrHandle, &dwMode);
            if (!(dwMode & ENABLE_VIRTUAL_TERMINAL_PROCESSING))
                return false;
        }
#endif

        return true;
    }
} // namespace

namespace con
{
    LogLevel _globalLogLevel = LogLevel::INFO;
    std::atomic_size_t _warningCount(0);
    std::atomic_size_t _errorCount(0);

    void init()
    {
        if (!logLevelSet)
            set_log_level(LogLevel::INFO);

        if (!colorSet)
            set_use_color(true);
    }

    void set_log_level(const LogLevel value)
    {
        logLevelSet = true;
        _globalLogLevel = value;
    }

    void set_use_color(const bool value)
    {
        colorSet = true;
        globalUseColor = value && CanUseColor();
    }

    bool set_log_file(const std::string& path, const std::string& header)
    {
        std::lock_guard lock(logFileMutex);
        logFile.close();
        logFile.open(path, std::ios::out | std::ios::trunc);
        if (!logFile.is_open())
            return false;
        logFile << header << '\n' << std::flush;
        return true;
    }

    void reset_counts()
    {
        _warningCount = 0;
        _errorCount = 0;
    }

    size_t warning_count()
    {
        return _warningCount;
    }

    size_t error_count()
    {
        return _errorCount;
    }

    void _debug_internal(const std::string& str)
    {
        WriteToLogFile("", str);
        if (globalUseColor)
            std::cout << std::format("\x1B[90m{}\x1B[0m\n", str);
        else
            std::cout << std::format("{}\n", str);
    }

    void _info_internal(const std::string& str)
    {
        WriteToLogFile("", str);
        if (globalUseColor)
            std::cout << std::format("\x1B[37m{}\x1B[0m\n", str);
        else
            std::cout << std::format("{}\n", str);
    }

    void _warn_internal(const std::string& str)
    {
        WriteToLogFile("WARN: ", str);
        if (globalUseColor)
            std::cout << std::format("\x1B[33mWARN: {}\x1B[0m\n", str);
        else
            std::cout << std::format("WARN: {}\n", str);
    }

    void _error_internal(const std::string& str)
    {
        WriteToLogFile("ERROR: ", str);
        if (globalUseColor)
            std::cerr << std::format("\x1B[31mERROR: {}\x1B[0m\n", str);
        else
            std::cerr << std::format("ERROR: {}\n", str);
    }
} // namespace con
