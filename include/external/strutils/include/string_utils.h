/* 
*   Various useful strings utilites. 
* 
*/

#pragma once

#ifndef SU_WIN32
#if defined(WIN32) || defined(_WIN32)
#define SU_WIN32
#endif
#endif

#ifdef SU_WIN32
// this is to remove defines min, max in windows headers because they conflict with std::min std::max 
#define NOMINMAX
#include <windows.h>
#endif

#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <filesystem>
#include <format>


#if defined(UNICODE) || defined(_UNICODE)

#define _U(quote) L ## quote   
typedef wchar_t char_t;
typedef std::wstring string_t;
typedef std::wstringstream stringstream_t;
typedef std::wostream ostream_t;
#define to_string_t std::to_wstring
#define cout_t std::wcout

#else

#define _U(quote) quote  
typedef char char_t; 
typedef std::string string_t;
typedef std::stringstream stringstream_t;
#define to_string_t std::to_string
#define cout_t std::cout
typedef std::ostream ostream_t;

#endif

#define U(quote) _U(quote) 

void Trim(string_t& str); // NOTE: str will be changed upon function return
void TrimSPCRLF(string_t& str);  //NOTE: str will be changed upon function return
void TrimAndUpper(string_t& str); // NOTE: str will be changed upon function return

// extracts filename from path with filename
std::string ExtractFileName(const std::string& path);
std::wstring ExtractFileName(const std::wstring& path);

// extracts file dir from path with filename
std::string ExtractFileDir(const std::string& path);
std::wstring ExtractFileDir(const std::wstring& path);

// extracts file extension from path
std::string ExtractFileExt(const std::string& FileName);
std::wstring ExtractFileExt(const std::wstring& FileName);

// removes an extension from file name
std::string StripFileExt(const std::string& FileName);
std::wstring StripFileExt(const std::wstring& FileName);

#ifndef SU_WIN32
static std::string WideToUTF8(const std::wstring& ws)
{
    std::string result;

    // Максимум 4 байта UTF-8 на символ UTF-32
    result.reserve(ws.size() * 4);

    for (wchar_t wc : ws)
    {
        uint32_t cp = static_cast<uint32_t>(wc);

        if (cp <= 0x7F)
        {
            result.push_back(static_cast<char>(cp));
        }
        else if (cp <= 0x7FF)
        {
            result.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        else if (cp <= 0xFFFF)
        {
            // Запрещённые UTF-16 surrogate-коды
            if (cp >= 0xD800 && cp <= 0xDFFF)
                throw std::runtime_error("Error in WideToUTF8. Invalid Unicode surrogate code point");

            result.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        else if (cp <= 0x10FFFF)
        {
            result.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            result.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        else
        {
            throw std::runtime_error("Error in WideToUTF8. Invalid Unicode code point");
        }
    }

    return result;
}
#endif

// special non-template function for wchar_t*
//template<>
std::string wtos(const wchar_t* wstr);
//std::string wtos(const char* wstr);

template<class WSTRING>
std::string wtos(const WSTRING& wstr)
{
    // make sure that STRING is one of instantiations of strings
    static_assert(std::is_base_of<std::basic_string<typename WSTRING::value_type, typename WSTRING::traits_type>, WSTRING>::value);
    // make sure that wstr is either std::string (no conversion required) or std::wstring
    static_assert(std::is_same_v<typename WSTRING::value_type, wchar_t> || std::is_same_v<typename WSTRING::value_type, char>);

    if constexpr (std::is_same_v<typename WSTRING::value_type, char>)
    {
        return wstr.c_str(); // wstr is actually std::string
    }
    else
    {
        if (wstr.size() == 0) return "";

#ifdef SU_WIN32
        int len = WideCharToMultiByte(CP_UTF8, 0 /*WC_NO_BEST_FIT_CHARS*/, wstr.data(), (int)wstr.length(), nullptr, 0, nullptr, nullptr);

        if (len == 0)
			throw std::runtime_error(std::format("Error in WideCharToMultiByte 1. Error code: {}", GetLastError()));

        std::string dest;
        dest.resize(len);
        int err = WideCharToMultiByte(CP_UTF8, 0 /*WC_NO_BEST_FIT_CHARS*/, wstr.data(), (int)wstr.size(), dest.data(), len, nullptr, nullptr);

        if (!err)
            throw std::runtime_error(std::format("Error in WideCharToMultiByte 2. Error code: {}", GetLastError()));
            
        return dest;
#else
        return WideToUTF8(wstr);
#endif
    }
}

std::wstring stow(const char* str);

template<typename STRING>
std::wstring stow(const STRING& str)
{
    // make sure that STRING is one of instantiations of strings
    static_assert(std::is_base_of<std::basic_string<typename STRING::value_type, typename STRING::traits_type>, STRING>::value);
    // make sure that str is either std::wstring (no conversion required) or std::string
    static_assert(std::is_same_v<typename STRING::value_type, wchar_t> || std::is_same_v<typename STRING::value_type, char>);

    if constexpr (std::is_same_v<typename STRING::value_type, wchar_t>)
    {
        return str; // str is actually std::wstring
    }
    else
    {
#ifdef SU_WIN32
        if (str.size() == 0) return L"";

        int bufferSize = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0); // Get the required buffer size
        if (bufferSize == 0)
            throw std::runtime_error(std::format("Error in MultiByteToWideChar 1. Error code: {}", GetLastError()));

        std::wstring wstr(bufferSize, 0);

        int result = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &wstr[0], bufferSize);
        if (result == 0)
            throw std::runtime_error(std::format("Error in MultiByteToWideChar 2. Error code: {}", GetLastError()));

        wstr.resize(bufferSize - 1);

        return wstr;
#else
        throw std::runtime_error("Implement stow() for Linux");
#endif
    }
}

typedef wchar_t* pwchar_t; // needed for proper specialization for wchar_t*

// makes conversion between string and wstring back and forth
template<typename T>
[[nodiscard]] std::basic_string<T> convert_string(const std::filesystem::path& str)
{
    static_assert(std::is_same_v<T, char> || std::is_same_v<T, wchar_t>);

    if constexpr (std::is_same_v<T, char>)
    {
        return str.string();
    }
    else if constexpr (std::is_same_v<T, wchar_t>)
    {
        return str.wstring();
    }
    /*else if (std::is_same_v<T, char16_t>) {
        return str.u16string();
    }
    else if (std::is_same_v<T, char32_t>) {
        return str.u32string();
    } */
}


template<class STRING>
STRING MillisecToStr(uint64_t ms)
{
    // make sure that STRING is one of instantiations of std::string
    static_assert(std::is_base_of<std::basic_string<typename STRING::value_type, typename STRING::traits_type>, STRING>::value);
    static_assert(std::is_same_v<typename STRING::value_type, char> || std::is_same_v<typename STRING::value_type, wchar_t>);

    uint32_t milliseconds = ms % 1000;
    uint32_t seconds = (ms / 1000) % 60;
    uint32_t minutes = (ms / 60000) % 60;
    uint32_t hours = (ms / 3600000) % 24;

    STRING result;

    if constexpr (std::is_same_v<typename STRING::value_type, char>)
    {
        if (hours > 0)
            result = std::format("{} hours {} minutes {} seconds {} ms", hours, minutes, seconds, milliseconds);
        else if (minutes > 0)
            result = std::format("{} minutes {} seconds {} ms", minutes, seconds, milliseconds);
        else
            result = std::format("{} seconds {} ms", seconds, milliseconds);
    }
    else if constexpr (std::is_same_v<typename STRING::value_type, wchar_t>)
    {
        if (hours > 0)
            result = std::format(L"{} hours {} minutes {} seconds {} ms", hours, minutes, seconds, milliseconds);
        else if (minutes > 0)
            result = std::format(L"{} minutes {} seconds {} ms", minutes, seconds, milliseconds);
        else
            result = std::format(L"{} seconds {} ms", seconds, milliseconds);
    }
    else
        result = "UNKNOWN STRING TYPE";

    return result;
}

inline std::string MillisecToStr(uint64_t ms)
{
    return MillisecToStr<std::string>(ms);
}





/**
* @brief Converts any integer like type into a STRING-like type with group separator applied.
* @details Group separator is defined by MyGroupSeparator class
* @param IntType Any integral type (int, long, int64_t, bool, char, wchar_t, short, etc)
*/
/*
template<typename STRING, typename IntType>
STRING toStringSep(IntType v)
{
    static_assert(std::is_integral<IntType>::value);

    // make sure that STRING is one of instantiations of std::string
    static_assert(std::is_base_of<std::basic_string<typename STRING::value_type, typename STRING::traits_type>, STRING>::value);

    // helper class for integer formatting functions
    struct MyGroupSeparator : std::numpunct<typename STRING::value_type>
    {
        typename STRING::value_type do_thousands_sep() const override { return ' '; } // thousands separator
        std::string do_grouping() const override { return "\3"; } // group by 3
    };

    using stream_type = std::basic_stringstream<typename STRING::value_type, typename STRING::traits_type>;
    stream_type ss;
    ss.imbue(std::locale(ss.getloc(), new MyGroupSeparator()));
    ss << v;  // printing to string stream with formating
    return ss.str();
}

template<typename IntType>
string_t toStringSep(IntType v)
{
    return toStringSep<string_t, IntType>(v);
}
*/
/** 
* @brief Converts any integer like type into a std::string with group separator applied.
* @details Group separator is defined by MyGroupSeparator class
* @param IntType Any integral type (int, long, int64_t, bool, char, wchar_t, short, etc)
*/
/*
template<typename IntType>
std::string toStringSepA(IntType v)
{
    static_assert(std::is_integral<IntType>::value);

    // helper class for integer formatting functions
    struct MyGroupSeparator : std::numpunct<char>
    {
        char do_thousands_sep() const override { return ' '; } // thousands separator
        std::string do_grouping() const override { return "\3"; } // group by 3
    };

    std::stringstream ss;
    ss.imbue(std::locale(ss.getloc(), new MyGroupSeparator()));
    ss << v;  // printing to string stream with formating
    return ss.str();
}
*/
/**
* @brief Converts any integer like type into a std::wstring with group separator applied.
* @details Group separator is defined by MyGroupSeparator class
* @param IntType Any integral type (int, long, int64_t, bool, char, wchar_t, short, etc)
*/
/*
template<typename IntType>
std::wstring toStringSepW(IntType v)
{
    static_assert(std::is_integral<IntType>::value);

    // helper class for integer formatting functions
    struct MyGroupSeparator : std::numpunct<wchar_t>
    {
        wchar_t do_thousands_sep() const override { return L' '; } // thousands separator
        std::string do_grouping() const override { return "\3"; } // group by 3
    };

    std::wstringstream ss;
    ss.imbue(std::locale(ss.getloc(), new MyGroupSeparator()));
    ss << v;  // printing to string stream with formating
    return ss.str();
}
*/
// split string into array of strings using Delim as delimiter
template<class STRING>
void StringToArray(const STRING& str, std::vector<STRING>& arr, const typename STRING::value_type Delim = '\n')
{
    // make sure that STRING is one of instantiations of std::string
    static_assert(std::is_base_of<std::basic_string<typename STRING::value_type, typename STRING::traits_type>, STRING>::value);

    size_t i = 0;
    size_t len = str.length();
    STRING s;
    s.reserve(len);

    while (i < len) //TODO mabe we can use here one while loop instead of two ?
    {
        s.clear();
        while (i < len)
        {
            if (str[i] == Delim)
            {
                i++;
                break;
            }
            s += str[i++];
        }

        if (s.length() > 0)
            arr.push_back(s);
    }
}

// split string into array of strings using any symbol from DelimStr string as delimiter
template<class STRING>
void StringToArray(const STRING& str, std::vector<STRING>& arr, const STRING DelimStr)
{
    // make sure that STRING is one of instantiations of std::basic_string
    static_assert(std::is_base_of<std::basic_string<typename STRING::value_type, typename STRING::traits_type>, STRING>::value);

    size_t i = 0;
    size_t len = str.length();
    STRING s{};
    s.reserve(len);

    while (i < len)
    {
        if (DelimStr.find(str[i]) != STRING::npos)
        {
            if (s.length() > 0)
            {
                arr.push_back(s);
                s.clear();
            }
            i++;
        }
        else
        {
            s += str[i++];
        }
    }

    if (s.length() > 0)
        arr.push_back(s);
}

// splits string to array of strings using Delim as delimiter
template<class STRING>
void StringToArrayAccum(const STRING& str, std::vector<STRING>& arr, const typename STRING::value_type Delim = '\n')
{
    // make sure that STRING is one of instantiations of std::string
    static_assert(std::is_base_of<std::basic_string<typename STRING::value_type, typename STRING::traits_type>, STRING>::value);

    size_t i = 0;
    size_t len = str.length();
    STRING s;
    s.reserve(len);

    while (i < len)
    {
        if (str[i] == Delim)
            if (s.length() > 0) arr.push_back(s);
        s += str[i++];

    }

    if (s.length() > 0)
        arr.push_back(s);
}


template <typename T>
class Singleton
{
public:
    template <typename... Args>
    static T* getInstance(Args&&... args)
    {
        if (!FInstance)
        {
            FInstance = new T(std::forward<Args>(args)...);
        }
        return FInstance;
    }

    static void Release()
    {
        delete FInstance;
        FInstance = nullptr;
    }

private:
    Singleton() = default;
    static T* FInstance;
};

template <typename T>
T* Singleton<T>::FInstance = nullptr;

