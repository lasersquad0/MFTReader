#pragma once

#include "strutils/include/string_utils.h"

namespace MFT
{
    const inline std::string APP_EXE_NAME = "MFTReader.exe";
    const inline std::string APP_NAME = "MFTReader";
    inline std::string LOGGER_NAME = "mftlogger"; // three fields below are overwritten by MFTReaderDLL, that is why they are NOT const
    inline std::string LOG_FILENAME = "LogMFTReader_%PID%.log";
    inline std::string LFG_FILENAME = "MFTReader.lfg";
    //inline LogEngine::Logger& GetLogger()
    //{
    //    return LogEngine::GetLogger(LOGGER_NAME);
    //}

    template<typename CharT>
    struct MyGroupSeparator : std::numpunct<CharT>
    {
        CharT do_thousands_sep() const override { return static_cast<CharT>('\''); }  // thousands separator
        std::string do_grouping() const override { return "\3"; } // group by 3
    };

    // used in std::wcout and in std::format
    inline const std::locale& GetLoc()
    {
        static std::locale LLocale = std::locale(std::locale(std::locale("ru_RU"), new MFT::MyGroupSeparator<char>()), new MFT::MyGroupSeparator<wchar_t>());
        return LLocale;
    }

    // convenient analogue of std::format() that uses MFT locale by default for formatting output.
    template<class ... Args>
    std::string Format(const std::format_string<Args...> fmt, Args&& ...args)
    {
        return std::format(GetLoc(), fmt, std::forward<Args>(args)...);
    }

    template<class ... Args>
    std::wstring Format(const std::wformat_string<Args...> fmt, Args&& ...args)
    {
        return std::format(GetLoc(), fmt, std::forward<Args>(args)...);
    }
};
