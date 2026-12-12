
// this is to remove defines min, max in windows headers because they conflict with std::min std::max 
#define NOMINMAX

#include "Debug.h"
#include <iostream>
#include <cassert>
#include <string>
#include <algorithm>
#include <iterator>
#include <shlwapi.h>
#include <malloc.h>
#include <tchar.h>

#include "strutils/include/string_utils.h"
#include "strutils/include/Ticks.h"
#include "logengine2/DynamicArrays.h"
#include "logengine2/LogEngine.h"
#include "cli/OptionsList.h"
#include "cli/HelpFormatter.h"
#include "cli/DefaultParser.h"
#include "Readers.h"
#include "MFTReader.h"
#include "Utils.h"

#define DEFAULT_VOLUME U("C:")

int _tmain(int argc, TCHAR* argv[])
{
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
    _CrtMemState s1, s2, s3;
    _CrtMemCheckpoint(&s1); // Take a snapshot at the start of main()

    SetConsoleOutputCP(CP_UTF8);

    std::locale::global(MFT::GetLoc()); 
    //cout_t.imbue(MFT::GetLoc());
    std::cout.imbue(MFT::GetLoc());

    std::cout << std::endl << MFT::APP_NAME << " shows useful information about your NTFS file system." << std::endl << std::endl;

    InitLogger(); // Imbues locale into logger

    GET_LOGGER;
    assert(logger.SinkCount() > 0); // make sure that we've got properly configured logger

    logger.InfoFmt("LogEngine version {}.{}.{}", LOGENGINE_VER_MAJOR, LOGENGINE_VER_MINOR, LOGENGINE_VER_PATCH);

    CDefaultParser defaultParser;
    CCommandLine cmd;
    COptionsList options;

    DefineOptions(options);


    try
    {
        if (argc < 2) 
        {
            logger.Info("No command line arguments specified.\n");
            PrintUsage(options);
            throw std::domain_error("No command line arguments specified."); // throw special exception to properly shutdown loggers in one place
            //return 1;
        }

        if (!defaultParser.Parse(&options, &cmd, argv, argc))
        {
            auto errStr = std::format("Command line error: {}.\n", wtos(defaultParser.GetLastError()));
            logger.Error(errStr);
            std::cout << errStr << std::endl;

            PrintUsage(options);
            throw std::domain_error("Cmd parse error."); // throw special exception to properly shutdown loggers in one place
            //return 1;
        }
    
        if (cmd.HasOption(OPT_R)) // info about one MFT record requested
        {
            string_t volume = cmd.GetOptionValue(OPT_R, 1, DEFAULT_VOLUME);
            auto mftRecID = StringToMFTRecID(cmd.GetOptionValue(OPT_R, 0));

            auto absPath = IRecordsLoader::AbsPath(volume);

            IRecordsLoader* ldr{ nullptr };
            if (IRecordsLoader::IsPath(absPath)) //TODO shall we check here that path refered by absPath really exist?
            {
                ldr = new TFileImageRecordsLoader(absPath);
                std::cout << std::format("Information about MFT record ID: #{} on disk image file: {}", mftRecID, wtos(ldr->GetVolumeData().Name)) << std::endl;
            }
            else
            {
                ldr = new TWinAPIRecordsLoader(absPath);
                std::cout << std::format("Information about MFT record ID: #{} on volume: {}", mftRecID, wtos(ldr->GetVolumeData().Name)) << std::endl;
            }

            std::cout << std::endl;

            TMFTBaseReader rdr(*ldr);        
            MFT_REF MFTRef{ mftRecID };
            THArray<std::wstring> paths;
            
            auto res = rdr.PathByMFTRecID(MFTRef, paths);
            if (res != TErrorCode::Success)
            {
                auto errStr = std::format("Error getting path by specified MFT record ID ({}).", mftRecID);
                logger.Error(errStr);
                std::cout << errStr << std::endl;
            }
            else
            {
                std::cout << std::format("MFT record #{} contains the following files:", mftRecID) << std::endl;

                uint num = 1;
                for (auto& pth : paths)
                {
                    rdr.Indent() << std::format("#{} {}", num++, wtos(pth)) << std::endl;
                }

                //logger.SetLogLevel(LogEngine::Levels::llDebug);

                res = rdr.PrintMFTRecord(MFTRef);
                if (res != TErrorCode::Success)
                    logger.ErrorFmt("Error reading info about MFT record ID: {:L}, error: {}.", mftRecID, ErrorCodeNames[(uint8_t)res]);
            }

            delete ldr;

        }
        else if (cmd.HasOption(OPT_P)) // info about one item (file or dir) specified by path is requested
        {         
            string_t file = cmd.GetOptionValue(OPT_P, 0);
            DWORD len = GetFullPathName(file.c_str(), 0, nullptr, nullptr);
            assert(len > 0);
            string_t path(len, 0);
            len = GetFullPathName(file.c_str(), len, path.data(), nullptr);
            assert(len > 0);

            TWinAPIRecordsLoader ldr(path);
            TMFTStatCollector rdr(ldr);
           
            auto mftRecID = rdr.MFTRecIdByPath(path.c_str());
            if (mftRecID)
            {
                const uint32_t FW = 17; // field width for this ection of data

                std::cout << std::format("{:<{}}: {}", "Info About Item", FW, wtos(path)) << std::endl;
                std::cout << std::format("{:<{}}: {}", "MFT Record ID", FW, mftRecID.value()) << std::endl;
                
                MFT_REF MFTRef{ mftRecID.value()};
                THArray<std::wstring> paths;

                // this call fills IRecordLoader::FMFTRecCache with values (only when MFTRef has ATTR_LIST attr)
                auto res = rdr.PathByMFTRecID(MFTRef, paths);
                if (res != TErrorCode::Success)
                    logger.ErrorFmt("Error getting path by MFT record ID ({}). Error: {}.", mftRecID.value(), ErrorCodeNames[(uint8_t)res]);
                
                std::cout << std::format("{:<{}}: ", "Alternate paths", FW); // no need std::endl here

                assert(paths.Count() > 0);
                //assert((paths.Count() > 1) || ((paths.Count() == 1) && (paths[0] == path)));

                //uint num = 1;
                for (auto& pth : paths)
                {
                    std::cout << wtos(pth) << std::endl;
                    std::cout << std::format("{:<{}}", "", FW + 2);
                }

                std::cout << std::endl;
                
                // this call parses the same MFTRef record again and uses data from IRecordLoader::FMFTRecCache (only if MFTRef has ATTR_LIST attr)
                res = rdr.PrintMFTRecord(MFTRef);

                if (res != TErrorCode::Success)
                    logger.ErrorFmt("Error reading info about MFT record specified by path: {}.", ErrorCodeNames[(uint8_t)res]);
            }
            else
            {
                logger.ErrorFmt("Error reading MFT record specified by path: {}.", ErrorCodeNames[(uint8_t)mftRecID.error()]);
                //std::cout << "Specified path is incorrect." << std::endl;
            }
        }
        else if (cmd.HasOption(OPT_S)) // volume statistics requested.
        {
            Ticks::Start("FSReadingTime");
            string_t volume = cmd.GetOptionValue(OPT_S, 0, DEFAULT_VOLUME);

            auto absPath = IRecordsLoader::AbsPath(volume);
            
            IRecordsLoader* ldr{ nullptr };
            if (IRecordsLoader::IsPath(absPath)) //TODO shall we check here that path refered by volume really exist?
                ldr = new TFileImageRecordsLoader(absPath);
            else
                ldr = new TWinAPIRecordsLoader(absPath); // TWinAPICacheRecordsLoader ldr(absPath);

            TMFTStatCollector srdr(*ldr);

            std::cout << "Collecting statistic about filesystem " << wtos(ldr->GetVolumeData().Name) << std::endl << std::endl;
           // std::cout << "Progress:" << std::endl;

            auto res = srdr.CollectVolumeStat();
            if (res != TErrorCode::Success)
                logger.Error("Error reading volume files statistics.");

            std::cout << std::endl;

            srdr.ShowVolumeStat();

            //ReadDirsV2(vol);

            logger.InfoFmt("File System reading time : {}", MillisecToStr<std::string>(Ticks::Finish("FSReadingTime")));

            delete ldr;
        }
        else if (cmd.HasOption(OPT_C)) // volume statistics requested.
        {
            Ticks::Start("FSReadingTime");
            string_t volume = cmd.GetOptionValue(OPT_C, 0, DEFAULT_VOLUME);

            auto absPath = IRecordsLoader::AbsPath(volume);

            IRecordsLoader* ldr{ nullptr };
            if (IRecordsLoader::IsPath(absPath)) //TODO shall we check here that path refered by volume really exist?
                ldr = new TFileImageRecordsLoader(absPath);
            else
                ldr = new TWinAPIRecordsLoader(absPath); // TWinAPICacheRecordsLoader ldr(absPath);

            TMFTSearchReader srchrdr(*ldr);
            srchrdr.ReadDirsV1();

            logger.InfoFmt("File System reading time : {}", MillisecToStr<std::string>(Ticks::Finish("FSReadingTime")));

            delete ldr;
        }
        else if (cmd.HasOption(OPT_T))
        {
            TWinAPIRecordsLoader ldr(U("C"));
            TMFTBaseReader rdr(ldr);

            //rdr.FillAttrCollection()
        }
        else
        {
            std::cout << "Incorrect command line argument specified." << std::endl;
        }

        logger.Info(MFT::APP_NAME + " LogEngine STOPPED");
        LogEngine::ShutdownLoggers();

        _CrtMemCheckpoint(&s2); // Take a snapshot at the end of main()
        _CrtMemCheckpoint(&s2); // Take a snapshot at the end of main()
        if (_CrtMemDifference(&s3, &s1, &s2)) _CrtMemDumpStatistics(&s3); // Dump memory statistics excluding global variables
    }
    catch (std::domain_error&)
    {
        logger.Info(MFT::APP_NAME + " LogEngine STOPPED");
        LogEngine::ShutdownLoggers();
        return 0; // consider "no error occurred"
    }
    catch (std::runtime_error& ex)
    {
        auto errStr = std::format("{} Error: {}", MFT::APP_NAME, ex.what());
        logger.Error(errStr);
        std::cout << errStr << std::endl;
        return 1;
    }
    catch (std::exception& ex)
    {
        auto errStr = std::format("{} Error: {}", MFT::APP_NAME, ex.what());
        logger.Error(errStr);
        std::cout << errStr << std::endl;
        return 1;
    }
    catch (...)
    {
        auto errStr = std::format("{} error: UNKNOWN.", MFT::APP_NAME);
        logger.Error(errStr);
        std::cout << errStr << std::endl;
        return 1;
    }

    return 0;
}



void PrintUsage(COptionsList& options)
{
    std::cout << wtos(CHelpFormatter::Format(convert_string<char_t>(MFT::APP_EXE_NAME), &options)) << std::endl;
}

void DefineOptions(COptionsList& options)
{
    COption mm;
    mm.ShortName(OPT_R).LongName(U("record")).Descr(U("Display detailed information about MFT record. First argument is MFT record ID, \nsecond argument - volume name (if omitted default volume c:\\ is used).")).Required(false).NumArgs(2).RequiredArgs(1);
    options.AddOption(mm);

    COption pp;
    pp.ShortName(OPT_P).LongName(U("path")).Descr(U("Display detailed information about file/directory by specified path.")).Required(false).NumArgs(1).RequiredArgs(1);
    options.AddOption(pp);

    COption ss;
    ss.ShortName(OPT_S).LongName(U("stat")).Descr(U("Show interesting volume statistics.")).Required(false).NumArgs(1).RequiredArgs(0);
    options.AddOption(ss);

    COption cc;
    cc.ShortName(OPT_C).LongName(U("cache")).Descr(U("Build cache for file search and show some statistics.")).Required(false).NumArgs(1).RequiredArgs(0);
    options.AddOption(cc);

    options.AddOption(OPT_T, U("test"), U("For testing purposes."), 0, false);

    options.MutuallyExclusive(OPT_R, OPT_P, OPT_S);
    options.MutuallyExclusive(OPT_C, OPT_P, OPT_S);
    options.MutuallyExclusive(OPT_C, OPT_R);
}

static void InitDefaultLogger()
{
    std::shared_ptr<LogEngine::Sink> consoleSink(DBG_NEW LogEngine::StdoutSinkST("consolesink"));
    consoleSink->SetPattern("%MSG%");
    consoleSink->SetLogLevel(LogEngine::llError); // show error messages only on console

    std::shared_ptr<LogEngine::Sink> fileSink(DBG_NEW LogEngine::FileSinkST("file_sink", MFT::LOG_FILENAME));
    fileSink->SetLogLevel(LogEngine::llInfo);

    LogEngine::Logger& logger = LogEngine::GetMultiLogger(MFT::LOGGER_NAME, { fileSink, consoleSink });
    //logger.SetAsyncMode(true);//TODO uncomment to increase performance, also change sinks from ST to MT
    logger.SetLogLevel(LogEngine::llInfo, false); // do not overwrite sink's log levels.
    logger.Imbue(MFT::GetLoc());
}

void InitLogger()
{
    // if MFTReader.lfg exists load loggers from that file
    if (std::filesystem::exists(MFT::LFG_FILENAME))
    {
        try
        {
            LogEngine::InitFromFile(MFT::LFG_FILENAME);

            if (!LogEngine::LoggerExist(MFT::LOGGER_NAME))
                throw LogEngine::FileException(std::format("Logger '{}' is not found in '{}' file", MFT::LOGGER_NAME, MFT::LFG_FILENAME));

            GET_LOGGER;
            logger.Imbue(MFT::GetLoc());
        }
        catch (LogEngine::FileException&)
        {
            InitDefaultLogger();
        }
    }
    else // otherwise configure loggers in code 
    {
        InitDefaultLogger();
    }

    GET_LOGGER;
    logger.Info(MFT::APP_NAME + " LogEngine STARTED");
}
