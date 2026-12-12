
// this is to remove defines min, max in windows headers because they conflict with std::min std::max 
#define NOMINMAX

#include "Debug.h"
#include <windows.h>
#include <iostream>
#include <cassert>
#include <cstdint>
#include <string>
#include <utility>
#include <execution>

#include "strutils/include/string_utils.h"
#include "strutils/include/Ticks.h"
#include "LogEngine2/DynamicArrays.h"
#include "LogEngine2/LogEngine.h"
#include "Caches.h"
#include "FileLevel.h"
#include "FileCache.h"
#include "NTFS.h"
#include "Readers.h"



/**
* @brief Fills level with files/dirs read from MFT record
* @details Fills one TLevel level with files/dirs read from MFT record refered by mftRecData
* mftRecData must refer to directory MFT record for base records 
* Parses the following FOUR attributes ONLY: ATTR_ROOT, ATTR_ALLOC, ATTR_BITMAP, ATTR_LIST_ATTR
*   ATTR_ROOT - gets list of files (usually this list is empty when appropriate ATTR_ALLOC exists)
*   ATTR_LIST_ATTR - goes to child records and parses 4 listed above attributes from there
*   ATTR_ALLOC - only does data runs decoding, does not go to LCNs.
* mftRec buffer should be volData.BytesPerMFTRec size
* @param mftRecData Pointer to MFT_FILE_RECORD structure in memory
* @param node Will be filled with BITMAP and Data Runs data
* @param parentIdx Index of parent item in upper level. Need for connection read items to parent item.
* @param level Pointer to level where new items will be added (current level)
* @return TErrorCode value that contains code for success or code of error occurred
*/
TErrorCode TMFTSearchReader::ParseMFTRecord(uint8_t* mftRecData, DIR_NODE& node, AddFileAttrPred addFilePred /*uint32_t parentIdx, TFileCache::TLevel* level*/)
{
    GET_LOGGER;

    /*AddFileAttrPred AddFilePred = [parentIdx, &level](const ATTR_FILE_NAME* attr, const MFT_REF& ref)
        {
            // do not add NTFS internal files that are in root dir and start from $
            //if (!AttrIsNtfsInt(attr))
                level->AddValue(parentIdx, ref, attr);
        };*/

    MFT_FILE_RECORD* mftRec = (MFT_FILE_RECORD*)mftRecData;

    assert(mftRec->FileRecSize > mftRec->FirstAttrOffset);
    assert(ntfs_is_file_recp(mftRec->RecHeader.Signature));

    // This record is NOT in use. Does not contain info about any file. Do not parse it because it can contain any garbage.
    if ((mftRec->Flags & MFT_FLAG_IN_USE) == 0)
    {
        logger.WarnFmt("Warn! Record is not in use. MFT Rec ID: {}", MFT_REF::toHexString(mftRec->IndexMFTRec));
        return TErrorCode::MFTRecordNotInUse;
    }

    logger.Debug("---------- PARSING MFT RECORD ---------");

    bool IsBASERec = mftRec->ParentFileRec.Id == 0;
    
    if (logger.ShouldLog(LogEngine::llDebug))
    {
        logger.DebugFmt("Signature: {}", std::string((char*)mftRec->RecHeader.Signature, 4));
        logger.DebugFmt("MFT Rec ID: {}", MFT_REF::toHexString(mftRec->IndexMFTRec));
        logger.DebugFmt("MFT Rec Num re-used: {:L}", mftRec->SeqNum);
        logger.DebugFmt("MFT Parent Rec ID: {} {}", mftRec->ParentFileRec.toHexString(), IsBASERec ? " BASE" : "CHILD");
        logger.DebugFmt("MFT Hard links Count: {:L}", mftRec->HardLinksCnt, !IsBASERec ? " (may be inaccurate for child records)" : "");
        logger.DebugFmt("MFT Rec Size: {:L}", mftRec->FileRecSize);
        logger.DebugFmt("MFT Alloc Rec Size: {:L}", mftRec->AllocFileRecSize);
    }

    switch (mftRec->Flags)
    {
    case MFT_FLAG_IN_USE: logger.Debug("MFT Rec Type: 'IN USE' (file or anything else)"); break;
    case MFT_FLAG_IS_DIRECTORY: logger.Warn("MFT Rec Type: DELETED Directory - unusual case"); break;
    case MFT_FLAG_IN_USE | MFT_FLAG_IS_DIRECTORY: logger.DebugFmt("MFT Rec Type: 'FILE or DIRECTORY' {:#x}", (uint16_t)mftRec->Flags); break;
    default:
        logger.WarnFmt("MFT Rec Type: UNKNOWN {:#x}", (uint16_t)mftRec->Flags);
    }

    
    // usually we call ParseMFTRecord ONLY for directories (for base MFT records).
    // somethimes ParseMFTRecord can be called for special kinds of records e.g. when attributes do not fit into base record and moved into a another "child" record.
    // such special MFT records may be either IN_USE or IN_USE|IS_DIRECTORY type
    // therefore 'if' added before assert
    if (IsBASERec)
    {
        if (mftRec->Flags != (MFT_FLAG_IN_USE | MFT_FLAG_IS_DIRECTORY))
            logger.WarnFmt("Expecting directory base record, but MFT Record is NOT a directory. MFT Rec ID: {}, mftRec->Flags: {:#x}", 
                    MFT_REF::toHexString(mftRec->IndexMFTRec), (uint16_t)mftRec->Flags);
        assert(mftRec->Flags == (MFT_FLAG_IN_USE | MFT_FLAG_IS_DIRECTORY)); // only "directory" record should go here for base records
    }

    MFT_ATTR_HEADER* currAttr = (MFT_ATTR_HEADER*)Add2Ptr(mftRec, mftRec->FirstAttrOffset);

    int attroOrderNum = 1;
    do  // reading all attributes in a loop
    {
        if (logger.ShouldLog(LogEngine::llDebug))
        {
            logger.DebugFmt("********** #{} Attribute ({} {:#x}) **********", attroOrderNum++, AttrName(currAttr->AttrType), (uint32_t)currAttr->AttrType);
            logger.Debug(currAttr->NonResidentFlag == ATTR_FLAG_NONRESIDENT ? "Attr Type: NON-RESIDENT" : "Attr Type: RESIDENT");
            logger.DebugFmt("Attr ID: {:L}", currAttr->AttrID);
            logger.DebugFmt("Attr Size: {:L}", currAttr->AttrSize);
            logger.DebugFmt("Attr Flags: {}", currAttr->Flags);
        }

        std::wstring nameOfAttrW;
        std::string nameOfAttrA = "<noname>";
        if (currAttr->AttrNameSize > 0) // if attr has name - show it
        {
            nameOfAttrW.assign(GetAttrName(currAttr, AttrNameOffset), currAttr->AttrNameSize);
            nameOfAttrA = wtos(nameOfAttrW);
            logger.DebugFmt("Attr Name: '{}'", nameOfAttrA);
        }

        if (currAttr->NonResidentFlag == ATTR_FLAG_RESIDENT) // attribute is RESident
        {
            logger.DebugFmt("Attr Indexed: {}", currAttr->res.IndexedFlag);

            assert(currAttr->res.DataSize + currAttr->res.DataOffset <= currAttr->AttrSize);
            uint8_t* attrValue = Add2Ptr(currAttr, currAttr->res.DataOffset); 

            switch (currAttr->AttrType)
            {
            case ATTR_ROOT: // Resident. ATTR_ROOT is always resident
            {
                assert(node.FileList.Count() == 0);

                ATTR_INDEX_ROOT* indexR = (ATTR_INDEX_ROOT*)attrValue;
                assert(indexR->AttrType == ATTR_FILENAME);
                assert(indexR->IndexBlockSize >= getVolData().BytesPerCluster);
                assert((indexR->IndexBlockSize % getVolData().BytesPerCluster) == 0);
                assert(indexR->IndexBlockClst == indexR->IndexBlockSize / getVolData().BytesPerCluster);
                assert(indexR->Rule == COLLATION_RULE::FILENAME);

                node.IndexBlockSize = indexR->IndexBlockSize; // need this value for further processing ALLOC Data Runs

                if (logger.ShouldLog(LogEngine::llDebug))
                {
                    logger.DebugFmt("IndexRoot Indexed Attr Type: {} {:#x}", AttrName(indexR->AttrType), (uint32_t)indexR->AttrType);
                    logger.DebugFmt("IndexRoot Collation Rule: {} ({:#x})", CollRuleName((uint32_t)indexR->Rule), (uint32_t)indexR->Rule);
                    logger.DebugFmt("IndexRoot Dir Type: {} ({:#x})", indexR->ihdr.Flags == 0 ? "SMALL DIR" : "BIG DIR", indexR->ihdr.Flags);
                    logger.DebugFmt("IndexRoot IndexBlockSize: {:L}", indexR->IndexBlockSize);
                    logger.DebugFmt("IndexRoot IndexBlockClst: {:L}", indexR->IndexBlockClst);
                }

                auto pihdr = &(indexR->ihdr);
                logger.DebugFmt("IHDR Used Bytes: {:L}", pihdr->Used);

                // does not go to subnodes
                GetFileList(pihdr, addFilePred);

                break;
            }
            case ATTR_LIST_ATTR: // Resident. ATTR_LIST_ATTR can be either resident or non-resident
            {
                logger.Debug("Resident ATTR_LIST_ATTR START");

                assert(IsBASERec); // ATTR_LIST cannot be located in child record
                assert(node.FileList.Count() == 0);

                THArray<MFTRecIndex> visitedMFTRec;
                visitedMFTRec.AddValue(mftRec->IndexMFTRec);

                ATTR_LIST_ENTRY* attrListItem = (ATTR_LIST_ENTRY*)attrValue;
                uint8_t* currAttrEnd = Add2Ptr(currAttr, currAttr->AttrSize);
                assert(attrListItem->AttrType > 0);
                assert(attrListItem->AttrSize > 0);
                assert(attrListItem->StartVCN == 0);
                assert(((uint32_t)(attrListItem->AttrType) & 0x0F) == 0); // Attr type minor byte is always zero

                // at least one attribute is located in another MFT record, so we will need this alloc at least once
                uint8_t* mftRecBuf = (uint8_t*)alloca(getVolData().BytesPerMFTRec);

                while (true)
                {
                    // attributes in attr list located in a separate cluster may refer back to the base record
                    // because some attributes reside in base mft record and the others in "child" mft record(s)
                    // the attr list attribute itself is located in cluster that is not mft record, it does not contain signature or Fixups values, etc.
                    
                    if ((attrListItem->AttrType == ATTR_ALLOC) || (attrListItem->AttrType == ATTR_ROOT) || (attrListItem->AttrType == ATTR_BITMAP))
                    {
                        // StartVCN might be >0 when one attribute does not fit into one MFT record.
                        // This attribute may have very long Data Run list or anything else
                        // In this case ATTR_LIST contains several ATTR_LIST_ENTRY entries for this big attribute.
                        // First entry has StartVCN=0, others - preventry.StartVCN+num_of_vcns_in_preventry_dataruns, etc.
                        // all these entries build up a continious list of VCNs 
                        if (attrListItem->AttrType != ATTR_ALLOC) // StartVCN should be 0 for all attrs except ATTR_DATA and ATTR_ALLOC
                        {
                            if (attrListItem->StartVCN != 0)
                                logger.WarnFmt("Looks like we have met incorrect case. StartVCN({}) <> 0 for {} attribute. MFT Rec ID: {}.",
                                    attrListItem->StartVCN, AttrName(attrListItem->AttrType), MFT_REF::toHexString(mftRec->IndexMFTRec));
                            assert(attrListItem->StartVCN == 0);
                        }

                        if (visitedMFTRec.IndexOf(attrListItem->RecRef.sId.low) == -1) // make sure we parse each record only once
                        {
                            if (TErrorCode::Success == FLoader.LoadMFTRecord(attrListItem->RecRef, mftRecBuf))
                            {
                                if (TErrorCode::Success == ParseMFTRecord(mftRecBuf, node, addFilePred /*parentIdx, level*/)) //TODO shall we break in case of an error in LoadMFTRecord or ParseMFTRecord 
                                    visitedMFTRec.AddValue(attrListItem->RecRef.sId.low);
                                else
                                    logger.Error("ParseMFTRecord finished with error.");
                            }
                            else
                            {
                                logger.Error("LoadMFTRecord finished with error.");
                            }
                        }
                    }

                    attrListItem = (ATTR_LIST_ENTRY*)Add2Ptr(attrListItem, attrListItem->AttrSize);
                    //if (attrListItem->AttrType == ATTR_ZERO) break;
                    if ((uint8_t*)attrListItem >= currAttrEnd) break;
                    assert(attrListItem->AttrType > 0);
                    assert(attrListItem->AttrSize > 0);
                    //assert(attrListItem->StartVCN == 0);
                    assert(((uint32_t)(attrListItem->AttrType) & 0x0F) == 0); // Attr type minor byte is always zero
                }

                logger.Debug("Resident ATTR_LIST_ATTR FINISHED");

                break;
            }
            case ATTR_BITMAP: // Resident. Bitmap can be resident or non-resident
            {
                assert(node.Bitmap.Count() == 0);

                ATTR_BITMAP_ATTR* bmp = (ATTR_BITMAP_ATTR*)attrValue;
                logger.DebugFmt("ATTR_BITMAP Size in bytes: {:L}, Value64: {:#x}", currAttr->res.DataSize, *(uint64_t*)bmp);

                assert((currAttr->res.DataSize & 0x07) == 0); // bitmap data size always multiple of 8

                node.Bitmap.SetData((uint64_t*)bmp->bitmap, currAttr->res.DataSize >> 3);

                break;
            }
            case ATTR_DATA: // can be resident or non-resident
            case ATTR_STD_INFO: // resident only
            case ATTR_FILENAME: // resident only
            case ATTR_ID:
            case ATTR_SECURE:
            case ATTR_VOL_INFO: // resident only
            case ATTR_LABEL:
            case ATTR_REPARSE: // can be resident or non-resident
            case ATTR_EA:      // can be resident or non-resident  
            case ATTR_EA_INFO: // can be resident or non-resident
            case ATTR_LOGGED_UTILITY_STREAM: // can be resident or non-resident
            {
                logger.DebugFmt("We do not process this resident attribute. Attr: '{}', AttrName: '{}'.", AttrName(currAttr->AttrType), nameOfAttrA);
                break;
            }
            
            default:
                logger.WarnFmt("UNKNOWN Resident ATTR has been met. Attr: {0}, AttrName: {1}, MFT Rec ID: {2:#x} ({2:L})", AttrName(currAttr->AttrType), nameOfAttrA, mftRec->IndexMFTRec);
            } //switch
        }
        else // Attribute is NON-Resident
        {
            if (logger.ShouldLog(LogEngine::llDebug))
            {
                logger.DebugFmt("Attr StartVCN: {:L}", currAttr->nonres.StartVCN);
                logger.DebugFmt("Attr LastVCN: {:L}", currAttr->nonres.LastVCN);
                logger.DebugFmt("Attr RealSize: {:L}", currAttr->nonres.RealSize);
                logger.DebugFmt("Attr StreamSize: {:L}", currAttr->nonres.StreamSize);
                logger.DebugFmt("Attr AllocatedSize: {:L}", currAttr->nonres.AllocatedSize);

                if (currAttr->nonres.CompressionUnitSize > 0) // for compressed files
                {
                    logger.DebugFmt("Attr CompressionUnitSize: {:L}", 2 << currAttr->nonres.CompressionUnitSize);
                    logger.DebugFmt("Attr CompressedSize: {:L}", currAttr->nonres.CompressedSize);
                }

                // this is rare case when file contains non-initialised portion of data
                // in this case RealSize contains total file size while StreamSize contains size of initialised data (StreamSize<RealSize) 
                if (currAttr->nonres.RealSize != currAttr->nonres.StreamSize)
                    logger.DebugFmt("Rare case has been met when file contains non-initialised portion of data (RealSize != StreamSize). ReadlSize: {:L}, StreamSize: {:L}, MFT Rec ID: {}",
                        currAttr->nonres.RealSize, currAttr->nonres.StreamSize, MFT_REF::toHexString(mftRec->IndexMFTRec));
            }

            if (currAttr->nonres.RealSize < currAttr->nonres.StreamSize)
                logger.WarnFmt("'currAttr.RealSize < currAttr.StreamSize'. ReadlSize: {:L}, StreamSize: {:L}, MFT Rec ID: {}",
                    currAttr->nonres.RealSize, currAttr->nonres.StreamSize, MFT_REF::toHexString(mftRec->IndexMFTRec));

            switch (currAttr->AttrType)
            {
            case ATTR_BITMAP: // NON-Resident. ATTR_BITMAP can be either resident and non-resident
            {
                logger.InfoFmt("Non-Resident ATTR_BITMAP ('{}') has been met. MFT Rec ID {}", nameOfAttrA, MFT_REF::toHexString(mftRec->IndexMFTRec));
            
                if (TErrorCode::Success != ParseNonresBitmap(currAttr, node.Bitmap)) 
                {
                    logger.Error("ParseNonresBitmap finished with error."); //TODO shall we break and return error here?
                }

                break;
            }
            case ATTR_ALLOC: // NON-resident. ATTR_ALLOC is always non-resident.
            {
                // sometimes one ATTR_LIST_ATTR list may contain two ATTR_ALLOC attributes
                // it means we come here two times during parsing one MFT BASE record with such ATTR_LIST_ATTR 
                if (node.DataRuns.Count() > 0)
                {
                    assert(!IsBASERec); // base record cannot contain two ATTR_ALLOC attributes, while child records referred by ATTR_LIST can
                    logger.InfoFmt("Multiple ATTR_ALLOC attributes have met. node.DataRuns.Count(): {:L}, Child MFT Rec ID: {}, Base MFT Rec ID: {}",  
                            node.DataRuns.Count(), MFT_REF::toHexString(mftRec->IndexMFTRec), mftRec->ParentFileRec.toHexString());
                }

                if (TErrorCode::Success != DecodeDataRuns(currAttr, node.DataRuns))
                {
                    logger.Error("DataRunsDecode finished with error."); //TODO shall we stop and return error here?
                }

                // we do not process ALLOC data runs here because in this place we do not know all required info, for example Bitmap attribute.
                // that is why data runs processing is done in calling function.
                break;
            }
            case ATTR_LIST_ATTR: // NON-resident. ATTR_LIST_ATTR can be either resident and non-resident
            {
                logger.Info("NON-Resident ATTR_LIST has been met");
                logger.Debug("[NON-Resident ATTR_LIST_ATTR] - START PARSING");

                assert(IsBASERec); // ATTR_LIST cannot be located in child record
                assert(node.FileList.Count() == 0);

                TDataRuns dataRuns;
                if (TErrorCode::Success != DecodeDataRuns(currAttr, dataRuns)) // DataRunsDecode writes a message into log file in case of an error
                {
                    break; //TODO shall we stop and return error here?
                }

                assert(dataRuns.Count() == 1); //assuming that one data run is always enough for directory attr list

                DATA_RUN_ITEM& rli = dataRuns[0];
                logger.DebugFmt("Data Run Item VCN: {:L}, LCN: {:L}, Length:{:L}", rli.vcn, rli.lcn, rli.len);

                assert(rli.len == 1); // assuming that one LCN is enough for directory attr list
                
                auto dataBufSize = rli.len * getVolData().BytesPerCluster;
                uint8_t* dataBuf = (uint8_t*)alloca(dataBufSize);

                if (TErrorCode::Success != FLoader.ReadClusters(rli.lcn, rli.len, dataBuf)) // ReadClusters writes a message into log file in case of an error
                {
                    logger.Error("ReadClusters finished with error.");  
                    break; //TODO shall we stop and return error here?
                }

                ATTR_LIST_ENTRY* attrListItem = (ATTR_LIST_ENTRY*)dataBuf;
                uint8_t* attrListEnd1 = dataBuf + currAttr->nonres.RealSize;
                uint8_t* attrListEnd2 = dataBuf + dataBufSize;
                
                assert(attrListItem->AttrType > 0);
                assert(attrListItem->AttrSize > 0);
                assert(attrListItem->StartVCN == 0);
                assert(((uint32_t)(attrListItem->AttrType) & 0x0F) == 0); // Attr type minor byte is always zero

                THArray<MFTRecIndex> visitedMFTRec;
                visitedMFTRec.AddValue(mftRec->IndexMFTRec);

                while (true) // loop by LCNs in one data run
                {
                    // attributes in attr list located in a separate cluster may refer back to the base record
                    // because some attributes reside in base mft record and the others in "child" mft record(s)
                    // the attr list attribute itself is located in cluster that is not mft record, it does not contain signature or Fixups values, etc.

                    if ((attrListItem->AttrType == ATTR_ALLOC) || (attrListItem->AttrType == ATTR_ROOT) || (attrListItem->AttrType == ATTR_BITMAP))
                    {
                        // StartVCN might be >0 when one attribute does not fit into one MFT record.
                        // This attribute may have very long Data Run list or anything else
                        // In this case ATTR_LIST contains several ATTR_LIST_ENTRY entries for this big attribute.
                        // First entry has StartVCN=0, others - prevEntry.StartVCN+num_of_vcns_in_prevEntry_dataruns, etc.
                        // all these entries build up a continious list of VCNs 
                        if (attrListItem->AttrType == ATTR_ALLOC) // StartVCN should be 0 for all attrs except ATTR_DATA and ATTR_ALLOC
                        {
                            // StartVCN is a cluster where attribute portion value is located
                            if (attrListItem->StartVCN != 0)
                            {
                                logger.WarnFmt("One attribute does not fit into one MFT record. StartVCN: {:L}, AttrType: {}, RecRef: {}, MFT Rec ID: {}",
                                    attrListItem->StartVCN, AttrName(attrListItem->AttrType), attrListItem->RecRef.toHexString(), MFT_REF::toHexString(mftRec->IndexMFTRec));
                            }
                        }
                        else
                        {
                            if (attrListItem->StartVCN != 0)
                                logger.WarnFmt("Looks like we have met incorrect case. StartVCN({:L}) <> 0 for {} attribute. MFT Rec ID: {}.",
                                    attrListItem->StartVCN, AttrName(attrListItem->AttrType), MFT_REF::toHexString(mftRec->IndexMFTRec));
                            assert(attrListItem->StartVCN == 0);
                        }

                        if (visitedMFTRec.IndexOf(attrListItem->RecRef.sId.low) == -1) // make sure we parse each record only once
                        {
                            auto mftRecBuf = FLoader.LoadMFTRecordCache(attrListItem->RecRef);
                            assert(mftRecBuf);
                            if (mftRecBuf)
                            {
                                //TODO There may be a case when 2 attributes located in a one child MFT record. 
                                // They will be parsed twice now. Think of solution for it. 
                                if (TErrorCode::Success != ParseMFTRecord(mftRecBuf.value(), node, addFilePred /*parentIdx, level*/))
                                    logger.Error("ParseMFTRecord finished with error.");
                            }
                            else
                            {
                                logger.Error("LoadMFTRecordCache returned nullptr.");
                            }

                            visitedMFTRec.AddValue(attrListItem->RecRef.sId.low);
                        }
                    }

                    attrListItem = (ATTR_LIST_ENTRY*)Add2Ptr(attrListItem, attrListItem->AttrSize);
                    if ((uint8_t*)attrListItem >= attrListEnd1) break;
                    if ((uint8_t*)attrListItem >= attrListEnd2) break;
                    assert(attrListItem->AttrType > 0);
                    assert(attrListItem->AttrType != ATTR_LIST_ATTR);// cannot be ATTR_LIST inside another ATTR_LIST
                    assert(((uint32_t)(attrListItem->AttrType) & 0x0F) == 0); // Attr type minor byte is always zero
                    assert(attrListItem->AttrSize > 0);
                }

                logger.Debug("[NON-Resident ATTR_LIST_ATTR] - FINISH PARSING");
                break;
            }

            case ATTR_DATA:    // can be resident or non-resident
            case ATTR_REPARSE: // can be resident or non-resident
            case ATTR_EA_INFO: // can be resident or non-resident
            case ATTR_EA:      // can be resident or non-resident
            case ATTR_LOGGED_UTILITY_STREAM: // can be resident or non-resident
            {
                logger.DebugFmt("We do not process this non-resident attribute. Attr: '{}', AttrName: '{}'.", 
                        AttrName(currAttr->AttrType), nameOfAttrA);
                break;
            }

            default:
                logger.WarnFmt("UNKNOWN NON-Resident ATTR has been met. Attr: {0}, AttrName: {1}, MFT Rec Id: {2:#x} ({2})", 
                         AttrName(currAttr->AttrType), nameOfAttrA, mftRec->IndexMFTRec);

            } //switch
        }

        currAttr = (MFT_ATTR_HEADER*)Add2Ptr(currAttr, currAttr->AttrSize);
        assert(mftRec->FileRecSize > Diff2Ptr(mftRec, currAttr));

    } while (*((DWORD*)currAttr) != ATTR_END);

    logger.Debug("---------- END OF PARSING MFT RECORD ---------");

    return TErrorCode::Success;
}

/**
 * @brief Loads files/dirs into FFileList recursively
 * @details Loads files/dirs refered by parentItem, then goes into parentItem subdirs and loads files/dirs from there
 * Adds loaded info FFileList level by level. FFileList can then be used for very quick searching for files in volume.
 * Reads only INDEX_ROOT, ALLOC, BiTMAP attributes. Also parses ATTR_LIST attribute too when met.
 * File information is got from an INDEX_ROOT and ALLOC attributes only.
 * Calculates and stores size of each directory met.
 * ReadDirectoryV1 calls itself reccurcively to go to subdirs of subdirs.
 * @param parentIdx Index of parent item in previous/parent level of FFileList
 * @param parentItem Item (directory) whose files will be read. NULL for root item.
 * @param dirSize Passed by ref because we return dir size to upper directory 
 * @param callback Since reading may take a time function tells its progress to caller via callback of ProgressCallbackPtr type.
 * @return TErrorCode value that contains code for success or code of error occurred 
*/
TErrorCode TMFTSearchReader::ReadDirectoryV1(uint32_t parentIdx, CACHE_ITEM* parentItem, uint64_t& dirSize, ProgressCallbackPtr callback)
{
    static int32_t ProgressCounter = 0;

    if (parentItem == nullptr) assert(parentIdx == 0); // parentIdx must be 0 for root item

    GET_LOGGER;

    uint8_t* mftRecBuf = (uint8_t*)alloca(getVolData().BytesPerMFTRec);

    MFT_REF MFTRef{};
    if (parentItem == nullptr)
        MFTRef.Id = MFT_ROOT_REC_ID;
    else
        MFTRef = parentItem->FMFTRecID;

    auto res = FLoader.LoadMFTRecord(MFTRef, mftRecBuf);
    if (res != TErrorCode::Success)
    {
        logger.ErrorFmt("LoadMFTRecord finished with error: {}.", ErrorCodeNames[(uint8_t)res]);
        return res;
    }

    // if we are on the root dir - add root item into FFileList
    // then change levelIdx to 1 to properly read root dirs/files into level 1 instead of 0
    if (parentItem == nullptr)
    {
        ProgressCounter = 0;
        MFT_FILE_RECORD* mftRec = (MFT_FILE_RECORD*)mftRecBuf;
        MFT_ATTR_HEADER* currAttr = (MFT_ATTR_HEADER*)Add2Ptr(mftRec, mftRec->FirstAttrOffset);
        ATTR_STD_INFO5* stdinfo = (ATTR_STD_INFO5*)Add2Ptr(currAttr, currAttr->res.DataOffset);
        
        assert(currAttr->AttrType == ATTR_STD_INFO);

        auto level0 = FFileList.GetLevel(0);
        assert(level0->Count() == 0);

        auto fattrSize = sizeof(ATTR_FILE_NAME) + getVolData().Name.size() * sizeof(wchar_t);
        ATTR_FILE_NAME* fattr = (ATTR_FILE_NAME*)alloca(fattrSize);
        ZeroMemory(fattr, fattrSize);

        fattr->FileNameLen        = (uint8_t)getVolData().Name.size(); //name of disk (C:, D:, etc)
        fattr->NameType           = FILE_NAME_UNICODE_AND_DOS;
        fattr->ParentDir          = MFTRef;
        fattr->dup.CreateTime     = stdinfo->CreateTime;
        fattr->dup.ModifyTime     = stdinfo->ModifyTime;
        fattr->dup.ModifyAttrTime = stdinfo->ModifyAttrTime;
        fattr->dup.LastAccessTime = stdinfo->LastAccessTime;

        // this is HACK because STD attr does not contain dir flag for '.' directory for some reason. while FILENAME attr for '.' does contain dir flag.
        // many articles about NTFS tell us that STD attr does not contain DIR flag while FILENAME does 
        fattr->dup.FileAttrib = stdinfo->FileAttrib | (uint32_t)FILE_ATTR_FLAGS::DIRECTORY; 

        auto res2 = wmemcpy_s((wchar_t*)Add2Ptr(fattr, sizeof(ATTR_FILE_NAME)), fattr->FileNameLen, getVolData().Name.c_str(), fattr->FileNameLen);
        UNREFERENCED_PARAMETER(res2);
        assert(!res2);

        level0->AddValue(0, MFTRef, fattr);

        //IMPORTANT: change parentItem to new parent to proper read files from root dir into level 1 (level 0 is a root dir like C: or D:) 
        parentItem = level0->GetValue(0);
    }

    assert(parentItem->IsDir()); // only directory can be as parentItem

    auto level = FFileList.GetLevel(parentItem->FLevel + 1);
    assert(level->Level() == parentItem->FLevel + 1);

    uint32_t startPos = level->Count(); // remember start position for newly added items
    CACHE_ITEM* startItem = level->Last(); // NOTE! Last() returns pointer to item that WILL BE added next. Also startItem may become invalid if realloc happened in the level duing adding new items

    AddFileAttrPred addToFileListPred = [parentIdx, &level, this](const ATTR_FILE_NAME* attr, const MFT_REF& ref)
        {
            // we need this check here to do NOT add NTFS internal files in to list
            if (!FLoader.IsMetaFile(ref.sId.low))
                level->AddValue(parentIdx, ref, attr);
        };

    DIR_NODE node;
    // ParseMFTRecord may add several files into level from INDEX_ROOT attr using addToFileListPred predicate
    res = ParseMFTRecord(mftRecBuf, node, addToFileListPred/*parentIdx, level */ ); 
    if (res != TErrorCode::Success)
    {
        logger.ErrorFmt("ParseMFTRecord finished with error: {}.", ErrorCodeNames[(uint8_t)res]);
        return res;
    }

    //TODO this is the same predicate code as in MFTStatReader.cpp. Think how to avoid duplication
    ProcessiBlocksPred processAllocPred = [this, &addToFileListPred](uint8_t* dataBuf, uint64_t VCN, uint64_t LCN)
        {
            auto allocIndex = (INDEX_BUFFER*)dataBuf;

            // read items only if Index Block starts from correct signature INDX
            // sometimes fully empty (filled with zero) clusters present in run list without INDX signature
            if (ntfs_is_indx_recp(allocIndex->RecHeader.Signature))
            {
                assert(VCN == allocIndex->vcn);
                UNREFERENCED_PARAMETER(VCN);

                auto pihdr = &(allocIndex->ihdr);
                GetFileList(pihdr, addToFileListPred);
            }
            else
            {
                GET_LOGGER;
                uint8_t* sign = allocIndex->RecHeader.Signature;
                logger.WarnFmt("Signature 'INDX' has not been found in LCN cluster {:L}. Signature found: {}{}{}{}", LCN, sign[0], sign[1], sign[2], sign[3]);
            }
        };

    if (node.DataRuns.Count() > 0) // this is only true when ALLOC attribute(s) present in MFT record
    {
        if (TErrorCode::Success != ProcessAllocDataRuns(node, processAllocPred) )
        {
            logger.Error("ProcessAllocDataRuns finished with error.");
            //return is not needed here because node.FileList may contain items from INDEX_ROOT and partially from ALLOCATION
            //return false;
        }
    }

    auto newcnt = level->Count(); // count will be changing during for loop below 
    CACHE_ITEM* item = nullptr;

    if (newcnt > startPos) // whether new items were added (directory is NOT empty)
    {
        // this is check if realloc has happened in level array during ParseMFTRecord and ProcessAllocDataRuns calls
        // if it is then startItem pointer became invalid and we need to locate that item again
        if (level->Belongs(startItem))
        {
            item = startItem;
        }
        else
        {
            item = level->GetValue(startPos); // this is long operation
            assert(item->FLevel == parentItem->FLevel + 1);
            assert(item->FParent == parentIdx);
        }
    }
    
    // item may be NULL here for empty directories when startPos=newcnt
    
    assert(parentItem->IsDir());

    dirSize = 0;
    parentItem->FFilesCount = newcnt - startPos;

    for (uint32_t i = startPos; i < newcnt; i++)
    {
        assert(item);
        //if (!item->NtfsInternal())
        assert(!FLoader.IsMetaFile(item->FMFTRecID.sId.low)); // meta files should not present in the list

        if (item->IsDir())
        {
            if (!item->IsReparse()) //bypass reparse items
            {
                uint64_t childDirSize{ 0 };
                if (TErrorCode::Success != ReadDirectoryV1(i, item, childDirSize, callback))
                    logger.ErrorFmt("ReadDirectoryV1 finished with error for MFT Rec ID: {}", item->FMFTRecID.toHexString());
                dirSize += childDirSize;
            }
        }
        else // file, not a directory
        {
            dirSize += item->FileAttr.dup.FileSize;
        }

        // print only dirs of first level.
        if (parentItem->FLevel == 0)
        {
            // callback can be NULL
            if (callback) callback(ProgressCounter++); //call callback only for items from root directory
            logger.InfoFmt("{:<25}  [{:L}]", wtos(std::wstring(item->Name(), item->FileAttr.FileNameLen)), item->FileAttr.dup.FileSize);
        }

        //if (parentItem->FLevel == 1) 
        //    logger.InfoFmt("\t{} [{:L}]", wtos(std::wstring(item->Name(), item->FileAttr.FileNameLen)), toStringSepA(item->FileAttr.dup.FileSize));

        item = level->Next(item);
    }

    parentItem->FileAttr.dup.FileSize = dirSize;

    return TErrorCode::Success;
}

static int32_t __stdcall PrintV1Progress(int32_t progress) // stdcall needed for 32bit configuration, no needed for 64bit configs
{
    UNREFERENCED_PARAMETER(progress);

    //do nothing at the moment
    //std::cout << progress << std::endl;
    return 1; // not used at the moment
}

void TMFTSearchReader::ReadDirsV1()
{
    Clear(); //delete previous data if any

    uint64_t rootDirSize{0};

    std::cout << "Reading volume: '" << wtos(getVolData().Name) << "'" << std::endl << std::endl;

    Ticks::Start("Loading time");
    auto res = ReadDirectoryV1(0, nullptr, rootDirSize, PrintV1Progress);
    if (res != TErrorCode::Success)
    {
        throw std::runtime_error(std::format("ReadDirectoryV1 finished with error: {}.", ErrorCodeNames[(uint8_t)res]));
    }
    Ticks::Finish("Loading time");


    std::cout << std::endl << MFT::Format("{:<{}}: {:L} bytes", "Volume root dir size", 21, rootDirSize) << std::endl;
    std::cout << MFT::Format("{:<{}}: {:L}", "Total Items Count", 21, FFileList.TotalCount()) << std::endl;

    FFileList.PrintLevelsStat();

   // SaveToFile("ListMFTFile_SearchReader.log");

    Ticks::PrintTime();
}

void TMFTSearchReader::SaveToFile(const std::string& fileName)
{
    std::cout << "Converting to plain array... " << std::endl;

    Ticks::Start("Converting time");
    THArray<string_t> arr;
    arr.SetCapacity(FFileList.TotalCount() + 1); // 1 is just in case
    FFileList.ToArray(arr);
    Ticks::Finish("Converting time");

    std::cout << "Sorting... " << std::endl;

    Ticks::Start("Sorting time");
    std::sort(/*std::execution::par,*/ arr.begin(), arr.end());
    Ticks::Finish("Sorting time");

    //std::string filename = "ListMFTFile_SearchReader.log";
    LogEngine::TFileStream ff(fileName);

    string_t fendl;
    ADD_ENDL(fendl);

    ff << MFT::Format(U("Total Items Count: {:L}"), arr.Count()) << fendl;

    std::cout << "Saving list of files to '" << fileName << "'..." << std::endl;

    Ticks::Start("Saving time");
    for (auto& item : arr)
    {
        ff << item << fendl;
    }
    Ticks::Finish("Saving time");

}


// reads list of files in already sorted order
TErrorCode TMFTSearchReaderV2::ReadDirectoryV2(MFT_REF parentMftRecID, uint32_t dirLevel)
{
    if (dirLevel > 30) throw std::runtime_error("dirLevel > 30 !!!!!!!");

    GET_LOGGER;

    uint8_t* mftRecBuf = (uint8_t*)alloca(getVolData().BytesPerMFTRec);
    MFT_FILE_RECORD* mftRec = (MFT_FILE_RECORD*)mftRecBuf;

    auto res = FLoader.LoadMFTRecord(parentMftRecID, mftRecBuf);
    if (res != TErrorCode::Success)
    {
        logger.ErrorFmt("LoadMFTRecord finished with error: {}.", ErrorCodeNames[(uint8_t)res]);
        return res;
    }

    //DIR_NODE node;
    TFileList fileList;
    // GetFileListFromMFTRec uses FillAttrCollection to read file attributes
    res = GetFileListFromMFTRec(mftRec, fileList); // writes error to log file in case of error
    if (res != TErrorCode::Success)
        return res;

    for (auto& item : fileList)
    {
        //if (!item.NtfsInternal()) // do not add hidden metafiles into file list
        if (!FLoader.IsMetaFile(item.MFTRecID.sId.low)) 
        {
            if (dirLevel == 0) std::cout << wtos(item.ciName) << std::endl;
            //if (dirLevel == 1) std::cout << "      " << item.ciName.c_str() << std::endl;

            FDirList.AddValue(item);

            if (item.IsDir())
            {
                if (!item.IsReparse())
                {
                    if (TErrorCode::Success != ReadDirectoryV2(item.MFTRecID, dirLevel + 1))
                        logger.ErrorFmt("ReadDirectoryV2 finished with error for MFT rec: {}", item.MFTRecID.toHexString());
                }
            }
        }
    }

    return TErrorCode::Success;
}

/*static bool compare(const FILE_NAME& a, const FILE_NAME& b)
{
    if (IsDir(a.Attr) && !IsDir(b.Attr)) return true; // folders on top during sorting
    if (!IsDir(a.Attr) && IsDir(b.Attr)) return false;
    return a.ciName < b.ciName;
}*/

void TMFTSearchReaderV2::ReadDirsV2()
{
    //TFileList dirList;
    FDirList.Clear();
    FDirList.SetCapacity(1'000'000);

    MFT_REF startId{};
    startId.Id = MFT_ROOT_REC_ID;
    auto res = ReadDirectoryV2(startId, 0);
    UNREFERENCED_PARAMETER(res);
    assert(res == TErrorCode::Success);

    auto dirCount = std::count_if(FDirList.begin(), FDirList.end(), [](IFILE_NAME& a) { return a.IsDir(); });

    std::cout << FDirList.Count() << " - total" << std::endl;
    std::cout << FDirList.Count() - dirCount << " - files" << std::endl; // only files
    std::cout << dirCount << " - dirs" << std::endl; // only dirs

    /* std::string filename = "ListMFTFile_sortedV2.log";
     LogEngine::TFileStream ff(filename);

     string_t endl;
     BUILD_ENDL(endl);

     ff << toStringSepW(dirList.Count()) + L" - total" << endl;
     ff << toStringSepW(dirList.Count() - dirCount) + L" - files" << endl; // only files
     ff << toStringSepW(dirCount) + L" - dirs" << endl; // only dirs

     std::cout << "Sorting... " << std::endl;
     std::sort(dirList.begin(), dirList.end());

     std::cout << "Saving list of files to " << filename << std::endl;

     for (auto& item : dirList)
     {
         ff << item.ciName;
         if (item.IsDir()) ff << L'\\';
         ff << endl;
     }*/

    FDirList.ClearMem();
}


