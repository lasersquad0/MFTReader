// MFTReaderDLL.cpp : Defines the exported functions for the DLL.
//

#include "MFTReaderDLL.h"
#include "strutils/include/Ticks.h"
#include "Readers.h"


// This is an example of an exported variable
//MFTREADERDLL_API int nMFTReaderDLL=0;

// this cache variable needs to be global because cache needs to exist after ReadVolume call has finished
// because cache is returned to outer function. 
TWinAPIRecordsLoader gLoader;
TMFTSearchReader gSearchReader(gLoader);

// volume parameter can be any of these: C, C:, c:\, c:\folder
// only first two symbols from volume will be used as volume name. if volume contains single symbol ("C") one symbol will be used.
MFTREADERDLL_API TError ReadVolume(const wchar_t* volume, wchar_t* exclFolders, uint32_t* count, uint32_t** data, ProgressCallbackPtr callback)
{
    GET_LOGGER;

    try
    {
        gSearchReader.Clear(); // clear previous data if any
        
        logger.InfoFmt("Reading volume data for: {}", wtos(volume));

        gLoader.Open(convert_string<char_t>(volume));

        //string_t vol = ParseVolume(convert_string<string_t::value_type>(volume)); // gets first two symbols of volume (e.g. C:) and adds prefix "\\.\" in front of it 
        //VOLUME_DATA volData;
        //ReadVolumeData(vol, volData); // throws exceptions in case of errors

        //TODO finish this implementation exclIDs are not used anywhere below 
        // IDs here are MFT rec IDs of folders. folders do not have hard links. so we can use IDs instead of paths
        THArray<MFTRecIndex> exclIDs;
        wchar_t* currFolder = exclFolders;
        while (true)
        {
            if (*currFolder == '\0') break;
            auto mftId = gSearchReader.MFTRecIdByPath(convert_string<char_t>(currFolder).c_str());
            if(mftId) //if mftid is false it means "path not found", ignore it
                exclIDs.AddValue(mftId.value()); 
            currFolder += wcslen(currFolder) + 1;
        }
;
        Ticks::Start("ReadVolumeTime");

        logger.InfoFmt("Reading file system: {}", wtos(gLoader.GetVolumeData().Name));

        uint64_t rootDirSize{0};
        if (TErrorCode::Success != gSearchReader.ReadDirectoryV1(0, nullptr, rootDirSize, callback))
            throw std::runtime_error("ReadDirectoryV1 finished with error.");

        // pcache - array of pointers to levels
        // pcache[i] is a pointer to list of CACHE_ITEMs in memory for i'th level
        uint32_t** pcache = (uint32_t**)gSearchReader.FFileList.GetFirstLevelPointer(); //(uint32_t**)malloc(fileCache.LevelsCount() * sizeof(uint8_t*));
        
        *data = (uint32_t*)pcache;
        *count = gSearchReader.FFileList.LevelsCount();

        logger.DebugFmt("data: {:#X}", (uint64_t)(*data));

        /*for (uint32_t i = 0; i < gFileCache.LevelsCount(); i++)
        {
            auto lev = (TFileCache::TLevel*)pcache[i];//fileCache.GetLevel(i);
           // pcache[i] = (uint32_t*)lev;
            logger.InfoFmt("data[{}] = {:#X}", i, (uint64_t)(pcache[i]));
            logger.InfoFmt("data[{}].FCount = {}", i, (uint64_t)(lev->FCount));
            logger.InfoFmt("data[{}].FStart = {:#X}", i, (uint64_t)(lev->FStart));
        }*/

        //fileCache.SaveTo("MFTReader_items.txt");

        gLoader.Close();

        Ticks::Finish("ReadVolumeTime");

        logger.InfoFmt("Volume reading time : {}", MillisecToStr<std::string>(Ticks::GetTick("ReadVolumeTime")));
    }

    catch (std::system_error& ex) 
    {
        logger.ErrorFmt("MFTReaderDLL system_error. {}", ex.what());
        TError err{ 0 };
        err.ErrCode = ex.code().value();
        err.Important = 1; // all errors from DLL are important
        wcscpy_s(err.ErrText, sizeof(err.ErrText) / sizeof(err.ErrText[0]), stow(ex.what()).c_str());
        return err;
    }
    catch (std::runtime_error& ex)
    {
        logger.ErrorFmt("MFTReaderDLL runtime_error. {}", ex.what());
        TError err{ .ErrCode = 1, .Important = 1 }; // all errors from DLL are important
        wcscpy_s(err.ErrText, sizeof(err.ErrText)/sizeof(err.ErrText[0]), stow(ex.what()).c_str());
        return err;
    }
    catch (std::exception& ex)
    {
        logger.ErrorFmt("MFTReaderDLL std::exception. {}", ex.what());
        TError err{.ErrCode = 1, .Important = 1}; // all errors from DLL are important
        wcscpy_s(err.ErrText, sizeof(err.ErrText) / sizeof(err.ErrText[0]), stow(ex.what()).c_str());
        return err;
    }
    catch (...)
    {
        logger.Error("MFTReaderDLL error: UNKNOWN.");
        TError err{ 1, L"MFTReaderDLL error : UNKNOWN.", 1 };
        return err;
    }

    TError err{0};
    return err;
}


