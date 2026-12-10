//   Important note about DLL memory management when your DLL uses the
//   static version of the RunTime Library:
//
//   If your DLL exports any functions that pass String objects (or structs/
//   classes containing nested Strings) as parameter or function results,
//   you will need to add the library MEMMGR.LIB to both the DLL project and
//   any other projects that use the DLL.  You will also need to use MEMMGR.LIB
//   if any other projects which use the DLL will be performing new or delete
//   operations on any non-TObject-derived classes which are exported from the
//   DLL. Adding MEMMGR.LIB to your project will change the DLL and its calling
//   EXE's to use the BORLNDMM.DLL as their memory manager.  In these cases,
//   the file BORLNDMM.DLL should be deployed along with your DLL.
//
//   To avoid using BORLNDMM.DLL, pass string information using "char *" or
//   ShortString parameters.
//
//   If your DLL uses the dynamic version of the RTL, you do not need to
//   explicitly add MEMMGR.LIB as this will be done implicitly for you.
//   If you are using the static version of the RTL, add #include<usebormm.h>
//   to one of the source files for your DLL

#pragma hdrstop
#pragma argsused

//#include <stdlib.h>
#include <string>
#include <cassert>
#include <windows.h>

#include "MFT.h"
#include "Functions.h"
#include "logengine2/LogEngine.h"
#include "strutils/include/string_utils.h"

#define MFTDLL_LOG_FILENAME "LogMFTReaderDLL_%PID%.log"
#define MFTDLL_LFG_FILENAME "MFTReaderDLL.lfg"
#define MFTDLL_LOGGER_NAME  "MFTLoggerDLL"
#define MFTDLL_MODULE_NAME  "MFTReaderDLL"

static void InitDefaultLogger(const std::string& logFileName)
{
    using namespace LogEngine;
    auto& logger = GetLogger(MFT::LOGGER_NAME);
    std::shared_ptr<FileLockSinkST> sink(new FileLockSinkST("filelocksink", logFileName));
    logger.AddSink(sink);
    // logger.SetAsyncMode(true);
    logger.SetLogLevel(LogEngine::llInfo);
    logger.Imbue(MFT::GetLoc());
    logger.Info(MFTDLL_MODULE_NAME " LogEngine STARTED");
}

static void InitLogger()
{
    try
    {
        // When run when windows starts current_dir=Windows/System32 or similar. 
        // DLL cannot create log file in this directory, that is why we get folder where .exe file located and and create log file there
        // It is assumed that .exe is located in a folder where it is possible to create log file
        std::string exePath;
        exePath.resize(MAX_PATH);
        DWORD res = GetModuleFileNameA(nullptr, exePath.data(), (DWORD)exePath.size()); // retrieve path to current .exe file
        UNREFERENCED_PARAMETER(res);
        assert(res > 0);

        exePath = ExtractFileDir(exePath);
        //OutputDebugStringA(exePath.c_str());
        
        // if MFTReaderDLL.lfg exists load loggers from that file
        if (std::filesystem::exists(exePath + MFT::LFG_FILENAME))
        {
            try
            {
                LogEngine::InitFromFile(exePath + MFT::LFG_FILENAME);

                if (!LogEngine::LoggerExist(MFT::LOGGER_NAME))
                    throw LogEngine::FileException(std::format("Logger '{}' is not found in '{}' file", MFT::LOGGER_NAME, MFT::LFG_FILENAME));

                GET_LOGGER;
                logger.Imbue(MFT::GetLoc());
            }
            catch (LogEngine::FileException&)
            {
                // error loading .lfg file or required logger is not found then configure logger in code
                InitDefaultLogger(exePath + MFT::LOG_FILENAME);
            }
        }
        else // otherwise configure logger in code 
        {            
            InitDefaultLogger(exePath + MFT::LOG_FILENAME);
        }
    }
    // catching various LogEngine exceptions
    catch (std::runtime_error& ex)
    {
        OutputDebugStringA((std::string(MFTDLL_MODULE_NAME " runtime_error. ") + ex.what()).c_str());
        throw ex;
    }
    catch (std::exception& ex)
    {
        OutputDebugStringA((std::string(MFTDLL_MODULE_NAME " std::exception. ") + ex.what()).c_str());
        throw ex;
    }
    catch (...)
    {
        OutputDebugStringA(MFTDLL_MODULE_NAME " error: UNKNOWN.");
        throw;
    }
}

static void ShutDownLogger()
{
    GET_LOGGER;
    logger.Info(MFTDLL_MODULE_NAME " LogEngine STOPPED");
    LogEngine::ShutdownLoggers();
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    UNREFERENCED_PARAMETER(lpReserved);

    try
    {
        switch (ul_reason_for_call)
        {
        case DLL_PROCESS_ATTACH:
        {
            //THIS_DLL_HANDLE = hModule;
            
            //first thing initialise global variables for logger
            MFT::LOGGER_NAME  = MFTDLL_LOGGER_NAME;
            MFT::LOG_FILENAME = MFTDLL_LOG_FILENAME;
            MFT::LFG_FILENAME = MFTDLL_LFG_FILENAME;

            std::string s = std::format("DLL_PROCESS_ATTACH. hModule: {}", (uint64_t)hModule);
            OutputDebugStringA(s.c_str());
    
            InitLogger();
            GET_LOGGER;
            //auto& logger = LogEngine::GetLogger(MFT::LOGGER_NAME);

            OutputDebugStringA("After InitLogger.");

            logger.InfoFmt("DLL_PROCESS_ATTACH hModule: {}", (uint64_t)hModule);

            break;
        }
        case DLL_THREAD_ATTACH:
            break;
        case DLL_THREAD_DETACH:
            break;
        case DLL_PROCESS_DETACH:
        {
            GET_LOGGER;
            std::string s = "DLL_PROCESS_DETACH. hModule: " + std::to_string((uint64_t)hModule);
            OutputDebugStringA(s.c_str());

            logger.InfoFmt("DLL_PROCESS_DETACH hModule: {}", (uint64_t)hModule);
            ShutDownLogger();

            //THIS_DLL_HANDLE = nullptr;
            
            break;
        }
        }
    }
    // catching various exceptions
    catch (std::runtime_error& ex)
    {
        GET_LOGGER;
        logger.ErrorFmt(MFTDLL_MODULE_NAME " runtime_error. {}", ex.what());
        return TRUE; // tell the system that DLL loaded successfully, otherwise start of .exe file that loads this DLL will fail.
    }
    catch (std::exception& ex)
    {
        GET_LOGGER;
        logger.ErrorFmt(MFTDLL_MODULE_NAME " runtime_error. {}", ex.what());
        return TRUE; // tell the system that DLL loaded successfully
    }
    catch (...)
    {
        GET_LOGGER;
        logger.Error(MFTDLL_MODULE_NAME " runtime_error: UNKNOWN.");

        return TRUE; // tell the system that DLL loaded successfully
    }

    return TRUE;
}

