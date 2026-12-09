/*
STANDARD_INFO attr always present in each base MFT record, it always goes first, only one such attribute allowed.

ATTR_LIST if present put between STANDARD_INFO and FILENAME. Can be resident or non-resident.
when resident then it is a number of ATTR_LIST_ENTRY structures (32bytes long each) inside current MFT record. 
Each ATTR_LIST_ENTRY structure has reference to another MFT record (index? or child?) where actual attribute is located. Several ATTR_LIST_ENTRY may 
refer to one child MFT record that contain several actual attributes.
When all ATTR_LIST_ENTRY structures cannot fir into single base MFT record then non-resident ATTR_LIST is created.
Non-resident ATTR_LIST_ENTRY is just a reference to one or several LCNs where list of ATTR_LIST_ENTRY structures is stored. Each such ATTR_LIST_ENTRY
structure contains reference to child MFT record where actual attribute can be found.

FILENAME - one MFT record can contain 1 or more such attributes. Usually MFT record contains 2 FILENAME attributes. One of them is for DOS 8.3 name, 
another one either POSIX or UNICODE type for modern file name. When 1 such attribute, it has UNICODE_AND_DOS name type. If more than two - these are hard 
links to several files that all refer to the same data. They have different ParentDir values but data for these files is stores in a single place.  

INDEX_ROOT always present in each record that contains directory, may contain zero elements, in this case all elements will be stored in ALLOCATION attribute.
ALLOCATION attribute is present in directory MFT record only if there are several (more than two?) files in the dir. INDEX_ROOT is also present together with ALLOC.
There can be several ALLOC attributes in one MFT record.

BITMAP present in directory MFT record only when ALLOCATION is present. BITMAP attr can be 0 in some cases (which cases?).
BITMAP sometimes contains zero bits inside a sequence of 1 bits (why? - some LCNs are avoided in the list?)

MFT records can contain EA and/or EA_INFO attributes (what is this for in windows?)

Some attrs may not present in MFT Rec. e.g. BITMAP is not created for empty directories while INDEX_ROOT exists

*/

#pragma once

#include <guiddef.h>
#include <cstdint>
#include <format>
#include "MFT.h"

// mask to remove sequence number of MFT_REF
//#define MFT_REF_MASK 0x0000FFFFFFFFFFFF

// volume root MFT rec ID. This is ID of '.' (or c:\) directory
constexpr uint32_t MFT_ROOT_REC_ID = 5;

// max file name length, this is because length is stored as uint8_t in ATTR_FILE_NAME structure
#define MAX_FILE_NAME 255

// structure fields alignment set to 1 byte.
// by default alignment is 16 bytes but here we need 1
#pragma pack(push, 1)

typedef uint32_t MFTRecIndex;

/* MFT record number structure. */
struct MFT_REF 
{
    union 
    {
        struct
        {
            MFTRecIndex low; // The low part of the file number.
            uint16_t high;	 // The high part of the file number.
            uint16_t seq;	 /* The sequence number of MFT record.If the filesystem is consistent, this number must match
                                the sequence number of the FILE record referenced by the FILE record number.*/
        } sId;

        uint64_t Id;
    };

    std::string toString() const
    {
        return MFT::Format("s:{:L}, h:{:L} l:{:L}", sId.seq, sId.high, sId.low);
    }

    std::string toHexString() const
    {
        return MFT::Format("s:{:#x} h:{:#x} l:{:#x} ({:L})", sId.seq, sId.high, sId.low, sId.low);
    }

    string_t toHexTString() const
    {
        return MFT::Format(U("s:{:#x} h:{:#x} l:{:#x} ({:L})"), sId.seq, sId.high, sId.low, sId.low);
    }

    static std::string toHexString(MFTRecIndex indexMFTRec)
    {
        return MFT::Format("{0:#x} ({0:L})", indexMFTRec);
    }

    static string_t toHexTString(MFTRecIndex indexMFTRec)
    {
        return MFT::Format(U("{0:#x} ({0:L})"), indexMFTRec);
    }

    operator std::string() const 
    {
        return toString();
    }
};

static_assert(sizeof(MFT_REF) == 0x08);

/**
 * enum MFT_RECORD_FLAGS -
 *
 * These are the so far known MFT_RECORD_* flags (16-bit) which contain
 * information about the mft record in which they are present.
 *
 * MFT_RECORD_IS_4 exists on all $Extend sub-files.
 * It seems that it marks it is a metadata file with MFT record >24, however,
 * it is unknown if it is limited to metadata files only.
 *
 * MFT_RECORD_IS_VIEW_INDEX exists on every metafile with a non directory
 * index, that means an INDEX_ROOT and an INDEX_ALLOCATION with a name other
 * than "$I30". It is unknown if it is limited to metadata files only.
 */

enum MFT_RECORD_FLAGS : uint16_t
{
    MFT_FLAG_IN_USE = 0x0001,        //MY: IN_USE used for files AND for special "child" records when some attributes do not fit into base record
    MFT_FLAG_IS_DIRECTORY = 0x0002,  //MY: for directories flag value is set to 0x03 (IN_USE | IS_DIRECTORY)
    MFT_FLAG_IS_4 = 0x0004,          // it is called RECORD_FLAG_SYSTEM in another source
    MFT_FLAG_IS_VIEW_INDEX = 0x0008, // it is called RECORD_FLAG_UNKNOWN in another source
    MFT_FLAG_SPACE_FILLER = 0xFFFF,  //Just to make flags 16-bit. Do we really need it since we have uint16_t in enum definition?
};

static_assert(sizeof(MFT_RECORD_FLAGS) == 2);

/**
 * enum NTFS_SIGNATURE
 *
 * Magic identifiers present at the beginning of all ntfs record containing
 * records (like mft records for example).
 */
enum class NTFS_SIGNATURE: uint32_t 
{
    /* Found in $MFT/$DATA. */
    magic_FILE = 0x454c4946, // MFT entry 'FILE' 
    magic_INDX = 0x58444e49, // Index buffer 'INDX'
    magic_HOLE = 0x454c4f48, // ? (NTFS 3.0+?) 'HOLE'

    /* Found in $LogFile/$DATA. */
    magic_RSTR = 0x52545352, // Restart page. 
    magic_RCRD = 0x44524352, // Log record page. 
    
    // Found in $LogFile/$DATA. (May be found in $MFT/$DATA, also?) 
    magic_CHKD = 0x444b4843, // Modified by chkdsk. 

    /* Found in all ntfs record containing records. */
    magic_BAAD = 0x44414142, // Failed multi sector transfer was detected.

    /* Found in $LogFile/$DATA when a page is full or 0xff bytes and is thus not initialized.  
       User has to initialize the page before using it. */
    magic_empty =0xffffffff, // Record is empty and has to be initialized before it can be used.

    magic_zero = 0x00000000, // for testing purposes
};

static_assert(sizeof(NTFS_SIGNATURE) == 4);


// Generic magic comparison macros. Finally found a use for the ## preprocessor operator! (-8
#define ntfs_is_magic(x, m)	 ( (uint32_t)(x) == (uint32_t)NTFS_SIGNATURE::magic_##m )
#define ntfs_is_magicp(p, m) ( *(uint32_t*)(p) == (uint32_t)NTFS_SIGNATURE::magic_##m )

// Specialised magic comparison macros for the NTFS_RECORD_TYPES defined above.
#define ntfs_is_file_rec(x)	 ( ntfs_is_magic (x, FILE) )
#define ntfs_is_file_recp(p) ( ntfs_is_magicp(p, FILE) )
#define ntfs_is_indx_rec(x)	 ( ntfs_is_magic (x, INDX) )
#define ntfs_is_indx_recp(p) ( ntfs_is_magicp(p, INDX) )


// Used in both MFT_FILE_RECORD and in INDEX_BUFFER ($INDEX_ALLOCATION) attribute
struct NTFS_RECORD_HEADER 
{
    // Record magic number, equals 'FILE'/'INDX'/'RSTR'/'RCRD'.
    uint8_t  Signature[4];   // 0x00: enum NTFS_SIGNATURE signature;
    uint16_t FixupOffset;	 // 0x04: Offset to the Update Sequence Array (usa) from the start of the ntfs record.
    uint16_t FixupCnt;	     // 0x06: Number of 2bytes sized entries in the usa including the Update Sequence Number(usn), 
                             // thus the number of fixups is the FixupCnt minus 1.
    uint64_t LogFileSeqNum;  // 0x08: Log file sequence number,
};

static_assert(sizeof(NTFS_RECORD_HEADER) == 0x10);

/* Attributes are stored in ascending order in the file record and
attribute list.The sorting is done by first sorting according to
attribute type code, then attribute name, and lastly attribute value.
NTFS guarantees that if two attributes of the same type code and
name exist on a file then they must have different values, and the
values must be resident. */
struct MFT_FILE_RECORD
{
    NTFS_RECORD_HEADER RecHeader;
    uint16_t SeqNum;           /* 0x10: Number of times this mft record has been reused. NOTE: The increment(skipping zero)
                                        is done when the file is deleted. NOTE: If this is zero it is left zero. */
    uint16_t HardLinksCnt;     /* 0x12: Number of hard links, i.e. the number of directory entries referencing this record.
                                        NOTE: Only used in mft base records. NOTE: When deleting a directory entry we check the link_count 
                                        and if it is 1 we delete the file. Otherwise we delete the FILE_NAME_ATTR being referenced by the
                                        directory entry from the mft record and decrement the link_count. */
    uint16_t FirstAttrOffset;  // 0x14: Offset to the first attribute.
    uint16_t Flags;            // 0x16: See MFT_RECORD_FLAGS enum.
    uint32_t FileRecSize;      // 0x18: The size of used part.
    uint32_t AllocFileRecSize; // 0x1C: Total record size.
    MFT_REF  ParentFileRec;    // 0x20: Parent MFT record.
    uint16_t NextAttrID;       // 0x28: The ID that will be assigned to the next attribute added to this mft record. Incremented each time after it is used. Every time the mft record is reused this number is set to zero.
    uint16_t Align;            // 0x2A: High part of MFT record?
    MFTRecIndex IndexMFTRec;   // 0x2C: Current MFT record number. this is 32bit, yes...    
    /*When (re)using the mft record, we place the update sequence array at this
        * offset, i.e.before we start with the attributes.This also makes sense,
        * otherwise we could run into problems with the update sequence array
        * containing in itself the last two bytes of a sector which would mean that
        * multi sector transfer protection wouldn't work. As you can't protect data
        * by overwriting it since you then can't get it back...
        * When reading we obviously use the data from the ntfs record header.
        */
  //  uint16_t FixUpNum;        // 0x30
};

static_assert(sizeof(MFT_FILE_RECORD) == 0x30);

#define ATTR_TYPE_CNT 18  // includes ATTR_ZERO but does NOT include ATTR_END and ATTR_FIRST_USER_DEFINED_ATTRIBUTE
#define ALL_ATTRS_FILTER 0xFFFFFFFF

enum ATTR_TYPE : uint32_t
{
    ATTR_ZERO        = 0x00,
    ATTR_STD_INFO    = 0x10, // resident only
    ATTR_LIST_ATTR   = 0x20, // both resident and non-resident
    ATTR_FILENAME    = 0x30, // resident only
    ATTR_ID          = 0x40, // ATTR_VOLUME_VERSION on Nt4
    ATTR_SECURE      = 0x50,
    ATTR_LABEL       = 0x60,
    ATTR_VOL_INFO    = 0x70,
    ATTR_DATA        = 0x80, // both resident and non-resident
    ATTR_ROOT        = 0x90, // resident only
    ATTR_ALLOC       = 0xA0, // non-resident only
    ATTR_BITMAP      = 0xB0, // both resident and non-resident
    ATTR_REPARSE     = 0xC0, // ATTR_SYMLINK on Nt4. both resident and non-resident ??
    ATTR_EA_INFO     = 0xD0, // both resident and non-resident???
    ATTR_EA          = 0xE0, // both resident and non-resident 
    ATTR_PROPERTYSET = 0xF0,
    ATTR_LOGGED_UTILITY_STREAM = 0x100, // both resident and non-resident
    ATTR_FIRST_USER_DEFINED_ATTRIBUTE = 0x1000,
    ATTR_END         = 0xFFFFFFFF
};

static_assert(sizeof(enum ATTR_TYPE) == 4);

const bool SingleAttributes[ATTR_TYPE_CNT]{ true,true,true,false,true,true,true,true,false,true,false,false,true,true,true,true,false };

// offsets in this structure shown from beginning of MFT_ATTR_HEADER structure 
struct MFT_ATTR_RESIDENT
{
    uint32_t DataSize;      //0x10: Byte size of attribute value. 
    uint16_t DataOffset;    //0x14: Byte offset of the attribute value from the start of the attribute record.
                            //     When creating, align to 8 - byte boundary if we have a name present as this might
                            //     not have a length of a multiple of 8 - bytes.
    uint8_t  IndexedFlag;   //0x16: Attribute is referenced in an index (has implications for deleting and modifying the attribute)
    uint8_t  Align;         //0x17: Reserved/alignment to 8-byte boundary.
}; // 0x08

static_assert(sizeof(MFT_ATTR_RESIDENT) == 0x08);

struct MFT_ATTR_NONRESIDENT
{
    uint64_t StartVCN;          // 0x10: Starting VCN of this segment.
    uint64_t LastVCN;           // 0x18: End VCN of this segment.
    uint16_t DataRunsOffset;    // 0x20: Offset to packed runs.

//  Unit of Compression size for this stream, expressed as a log of the cluster size.
//	0 means file is not compressed
//	1, 2, 3, and 4 are potentially legal values if the stream is compressed, 
//  however the implementation may only choose to use 4, or possibly 3.  
//  Note that 4 means cluster size time 16.	
//  If convenient the implementation may wish to accept a reasonable range of legal 
//  values here (1-5?), even if the implementation only generates a smaller set of values itself.
    uint8_t CompressionUnitSize; // 0x22: The compression unit for the attribute expressed as the logarithm to the base two of the number 
                                 // of clusters in a compression unit. If CompressionUnitSize is zero, the attribute is not compressed.
    uint8_t reserved1[5];		 // 0x23: Reserved
    uint64_t AllocatedSize;      // 0x28: Byte size of disk space allocated to hold the attribute value. Always is a multiple of the cluster size.
                                 // When a file is compressed, this field is a multiple of the compression block size (2 ^ compression_unit) and it represents 
                                 // the logically allocated space rather than the actual on disk usage. For this use the CompressedSize below.
    uint64_t RealSize;           // 0x30: Byte size of the attribute value. Can be larger than AllocatedSize if attribute value is compressed or sparse.
    uint64_t StreamSize;         // 0x38: Byte size of initialized portion of the attribute value. Usually equals RealSize.see SetEndOfFile WINAPI function.
    uint64_t CompressedSize;     // 0x40: Byte size of the attribute value after compression. Only present when compressed. 
                                 // Always is a multiple of the cluster size. Represents the actual amount of disk space being used on the disk.
                                 // (present only for the first segment (0 == vcn) of compressed attribute)

}; // (0x30 or 0x38 if compressed) or 0x40 or 0x48 if counted with MFT_ATTR_HEADER

static_assert(sizeof(MFT_ATTR_NONRESIDENT) == 0x38);

// Possible values of MFT_ATTR_HEADER.Flags:
#define ATTR_FLAG_COMPRESSED	  0x0001
#define ATTR_FLAG_COMPRESSED_MASK 0x00FF
#define ATTR_FLAG_ENCRYPTED	      0x4000
#define ATTR_FLAG_SPARSED	      0x8000

#define ATTR_FLAG_RESIDENT	      0x00
#define ATTR_FLAG_NONRESIDENT     0x01

struct MFT_ATTR_HEADER
{
    ATTR_TYPE AttrType;
    uint32_t AttrSize;       //0x04: Byte size of the resident part of the attribute (aligned to 8 - byte boundary). Used to get to the next attribute.
    uint8_t  NonResidentFlag;//0x08: Specifies, when true, that the attribute value is nonresident
    uint8_t  AttrNameSize;   //0x09: The size, in characters, of the name (if any) of the attribute.
    uint16_t AttrNameOffset; //0x0A: The offset, in bytes, from the start of the structure to the attribute name. The attribute name is stored as a Unicode string.
    uint16_t Flags;          //0x0C: see ATTR_FLAG_XXX defines above
    uint16_t AttrID;         //0x0E: The ID of this attribute record. This number is unique within this mft record (see MFT_FILE_RECORD/NextAttrId above )

    union
    {
        MFT_ATTR_RESIDENT res;
        MFT_ATTR_NONRESIDENT nonres;
    };
};

typedef MFT_ATTR_HEADER* PMFT_ATTR_HEADER;

static_assert(sizeof(MFT_ATTR_HEADER) == 0x48);

enum class FILE_ATTR_FLAGS : uint32_t
{
    READONLY      = 0x00000001,
    HIDDEN        = 0x00000002,
    SYSTEM        = 0x00000004,
    DIRECTORY_DOS = 0x00000010, // Note, DIRECTORY_DOS is not considered valid in NT. It is reserved for the DOS SUBDIRECTORY flag.
    ARCHIVE       = 0x00000020,
    DEVICE        = 0x00000040,
    TEMPORARY     = 0x00000100,
    SPARSE_FILE   = 0x00000200,
    REPARSE_POINT = 0x00000400,
    COMPRESSED    = 0x00000800,
    OFFLINE       = 0x00001000,
    NOT_CONTENT_INDEXED = 0x00002000,
    ENCRYPTED     = 0x00004000,
    VALID_FLAGS   = 0x00007fb7,   // VALID_FLAGS masks out the old DOS VolId and the DEVICE and preserves everything else. 
                                  // This mask is used to obtain all flags that are valid for reading.
    VALID_SET_FLAGS = 0x000031a7, // VALID_SET_FLAGS masks out the old DOS VolId, the DEVICE, DIRECTORY, SPARSE_FILE, REPARSE_POINT, COMPRESSED and ENCRYPTED
                                  // and preserves the rest. This mask is used to obtain all flags that are valid for setting.

    DIRECTORY     = 0x10000000,   // Better name of this attr is I30_INDEX_PRESENT
                                  // This is a copy of the MFT_RECORD_IS_DIRECTORY bit from the mft record, telling us whether this is a directory or not, 
                                  // i.e.whether it has an index root attribute named "$I30" or not.
                                  // This flag is only present in the FILE_NAME attribute (in the file_attributes field).
                                  // Does not present in STD_INFO attr

    VIEW_INDEX_PRESENT = 0x20000000, // VIEW_INDEX_PRESENT - Does have a non-directory index?
                                     // This is a copy of the MFT_RECORD_IS_VIEW_INDEX bit from the mft record, telling us whether this file has a view index present
                                     // E.g. object id index, quota index, one of the security indexes and the reparse points index.
                                     // This flag is only present in the $STANDARD_INFORMATION and $FILE_NAME attributes.

};

static_assert(sizeof(enum FILE_ATTR_FLAGS) == 4);

/*
 * NOTE on times in NTFS: All times are in MS standard time format, i.e. they
 * are the number of 100-nanosecond intervals since 1st January 1601, 00:00:00
 * universal coordinated time (UTC). (In Linux time starts 1st January 1970,
 * 00:00:00 UTC and is stored as the number of 1-second intervals since then.)
 */

// ATTR_STD_INFO Attribute
// Always resident.
// Always first attribute in MFT record
// Present in all base file records.
// There is conflicting information about the meaning of each of the time fields but the meaning as defined below has been verified to be
// correct by practical experimentation on Windows NT4 SP6a and is hence assumed to be the one and only correct interpretation.
struct ATTR_STD_INFO5
{
    uint64_t CreateTime;	  // 0x00: File creation file.
    uint64_t ModifyTime;	  // 0x08: File modification time.
    uint64_t ModifyAttrTime;  // 0x10: Last time any attribute of this MFT record was modified.
    uint64_t LastAccessTime;  // 0x18: File last access time.
    uint32_t FileAttrib;      // 0x20: Standard DOS attributes & more. //FILE_ATTRIBUTE FileAttrib; 
    uint32_t max_ver_num;	  // 0x24: Maximum allowed versions for file. Zero if version numbering is disabled.
    uint32_t VersionNum;	  // 0x28:: This file's version (if any). Set to zero if max_ver_num is zero.
    uint32_t class_id;	      // 0x2C: Class Id from bidirectional Class Id index.
    uint32_t owner_id;	      // 0x30: Owner_id of the user owning the file. Translate via $Q index in FILE_Extend/$Quota to the quota control entry for 
                              // the user owning the file. Zero if quotas are disabled
    uint32_t security_id;	  // 0x34: Security_id for the file. Translate via $SII index and $SDS data stream in FILE_Secure to the security descriptor.
    uint64_t quota_charged;   // 0x38: Byte size of the charge to the quota for all streams of the file. Note: Is zero if quotas are disabled.
    uint64_t usn;		      // 0x40: Last Update Sequence Number of the file. This is a direct index into the file $UsnJrnl. If zero, the USN Journal is disabled.
}; // 0x48

static_assert(sizeof(ATTR_STD_INFO5) == 0x48);

// Attribute ATTR_LIST_ATTR structure (0x20)  - located between STD_INFO and FILE_NAME attributes
// can be resident and non-resident
struct ATTR_LIST_ENTRY 
{
    enum ATTR_TYPE AttrType; // 0x00: The type of attribute.
    uint16_t AttrSize;		 // 0x04: The size, in bytes, of the attribute list entry.
    uint8_t NameLen;		 // 0x06: The length of attribute name.
    uint8_t NameOffset;		 // 0x07: The offset to attribute name.
    uint64_t StartVCN;       // 0x08: Lowest VCN of this portion of the attribute value.This is usually 0. It is non-zero for the case where one attribute
                             // does not fit into one mft record and thus several mft records are allocated to hold this attribute. In the latter case, each mft
                             // record holds one extent of the attribute and there is one attribute list entry for each extent
    MFT_REF RecRef;	         // 0x10: The reference of the MFT record holding the MFT_ATTR_HEADER for this portion of the attribute value.
    uint16_t AttrId;		 // 0x18: If StartVCN = 0, the Id of the attribute being referenced; otherwise 0.
    uint16_t name[3];		 // 0x1A: Just to align. To get real name can use NameOffset.

}; // sizeof(0x20)

static_assert(sizeof(struct ATTR_LIST_ENTRY) == 0x20);

/* File name types (the field type in struct ATTR_FILE_NAME). */
#define FILE_NAME_POSIX   0   // It is case sensitive and allows all Unicode characters except for: '\0' and '/'.
#define FILE_NAME_UNICODE 1   // The standard WinNT/2k NTFS long filenames. Case insensitive. All Unicode chars except : '\0', '"', '*', '/', ':', '<', '>', '?', '\' and ' | '.  Trailing dots and spaces are allowed.
#define FILE_NAME_DOS	  2   // The standard DOS filenames (8.3 format). Uppercase only.
#define FILE_NAME_UNICODE_AND_DOS (FILE_NAME_DOS | FILE_NAME_UNICODE) // means that both the Win32 and the DOS filenames are identical and hence have been saved in this single filename record.

struct NTFS_DUP_INFO
{
    uint64_t CreateTime;	   // 0x00: File creation file.
    uint64_t ModifyTime;	   // 0x08: File modification time.
    uint64_t ModifyAttrTime;   // 0x10: Last time any attribute was modified.
    uint64_t LastAccessTime;   // 0x18: File last access time.
    uint64_t AllocSize;        // 0x20: Data attribute allocated size (for unnamed $DATA attribute), multiple of cluster size.
    uint64_t FileSize;	       // 0x28: Actual data attribute size <= AllocSize.
    uint32_t FileAttrib;       // 0x30: Standard DOS attributes & more.
    union {
        struct {
            uint16_t ea_size;	// 0x34: Size of the buffer needed to pack the extended attributes (EAs), if such are present.
            uint16_t reparse;	// 0x36: Used by Reparse reparse_tag.
        } ea;
        uint32_t reparse_tag;   // 0x34: Type of reparse point, present only in reparse points and only if there are no EAs.
    };
}; // 0x38
 
static_assert(sizeof(NTFS_DUP_INFO) == 0x38);

// Filename attribute structure (0x30). 
// resident only
struct ATTR_FILE_NAME
{
    MFT_REF ParentDir;   // 0x00: reference to MFT record for parent directory.
    NTFS_DUP_INFO dup;   // 0x08:
    uint8_t FileNameLen; // 0x40: File name length in words for unicode.
    uint8_t NameType;	 // 0x41: File name type: POSIX=0, UNICODE=1, DOS=2, BOTH=3
}; //0x42   

static_assert(sizeof(ATTR_FILE_NAME) == 0x42);

/**
 * ATTR_REPARSE_POINT - Attribute: Reparse point (0xC0).
 * NOTE: Can be resident or non-resident.
 */
struct ATTR_REPARSE_POINT
{
    uint32_t ReparseTag;		 // 0x00: Reparse point type (inc. flags).
    uint16_t ReparseDataLength;  // 0x04: Byte size of reparse data. 
    uint16_t Reserved;		   	 // 0x06: Align to 8-byte boundary. 
    GUID Guid;	                 // 0x08: 

    //uint8_t  reparse_data[0];	   // Here GenericReparseBuffer is placed. Meaning depends on reparse_tag. 

}; //0x18

static_assert(sizeof(ATTR_REPARSE_POINT) == 0x18);

/*
*The reparse tags are a ULONG.The 32 bits are laid out as follows :
*
*3 3 2 2 2 2 2 2 2 2 2 2 1 1 1 1 1 1 1 1 1 1
* 1 0 9 8 7 6 5 4 3 2 1 0 9 8 7 6 5 4 3 2 1 0 9 8 7 6 5 4 3 2 1 0
* +-+-+-+-+---------------------- - +------------------------------ - +
*| M | R | N | R | Reserved bits | Reparse Tag Value |
*+-+-+-+-+---------------------- - +------------------------------ - +
*
*M is the Microsoft bit.When set to 1, it denotes a tag owned by Microsoft.
* All ISVs must use a tag with a 0 in this position.
* Note: If a Microsoft tag is used by non - Microsoft software, the
* behavior is not defined.
*
* R is reserved.Must be zero for non - Microsoft tags.
*
* N is name surrogate.When set to 1, the file represents another named
* entity in the system.
*
* The M and N bits are OR - able.
* The following macros check for the M and N bit values :

 * WINNT.H file contains various macros to work with reparse tags 
 * like IsReparseTagMicrosoft(_tag)	or IsReparseTagNameSurrogate(_tag) and others
 * 
 * In addition to above winnt.h contains defines for predefined tags used by Microsoft 
 * like IO_REPARSE_TAG_SYMBOLIC_LINK, IO_REPARSE_TAG_MICROSOFT, IO_REPARSE_TAG_MOUNT_POINT, IO_REPARSE_TAG_SYMLINK and others
 */


 /* Microsoft reparse buffer. (see DDK for details) */
struct REPARSE_DATA_BUFFER {
    uint32_t ReparseTag;		// 0x00:
    uint16_t ReparseDataLength;	// 0x04:
    uint16_t Reserved;

    union {
        /* If ReparseTag == 0xA0000003 (IO_REPARSE_TAG_MOUNT_POINT) */
        struct {
            uint16_t SubstituteNameOffset; // 0x08:
            uint16_t SubstituteNameLength; // 0x0A:
            uint16_t PrintNameOffset;      // 0x0C:
            uint16_t PrintNameLength;      // 0x0E:
            uint16_t PathBuffer[1];	       // 0x10: This is field is of variable size
        } MountPointReparseBuffer;

        /*
         * If ReparseTag == 0xA000000C (IO_REPARSE_TAG_SYMLINK)
         * https://msdn.microsoft.com/en-us/library/cc232006.aspx
         */
        struct {
            uint16_t SubstituteNameOffset; // 0x08:
            uint16_t SubstituteNameLength; // 0x0A:
            uint16_t PrintNameOffset;      // 0x0C:
            uint16_t PrintNameLength;      // 0x0E:
            // 0-absolute path 1- relative path, SYMLINK_FLAG_RELATIVE
            uint32_t Flags;		           // 0x10:
            uint16_t PathBuffer[1];	       // 0x14: This is field is of variable size
        } SymbolicLinkReparseBuffer;

        /* If ReparseTag == 0x80000017U */
        struct {
            uint32_t WofVersion;  // 0x08: == 1
            /*
             * 1 - WIM backing provider ("WIMBoot"),
             * 2 - System compressed file provider
             */
            uint32_t WofProvider;       // 0x0C:
            uint32_t ProviderVer;       // 0x10: == 1 WOF_FILE_PROVIDER_CURRENT_VERSION == 1
            uint32_t CompressionFormat; // 0x14: 0, 1, 2, 3. See WOF_COMPRESSION_XXX
        } CompressReparseBuffer;

        struct {
            uint8_t DataBuffer[1];      // 0x08:
        } GenericReparseBuffer;
    };
};

struct fsntfs_mount_point_reparse_data
{
    uint8_t substitute_name_offset[2]; // The substitute name offset. Consists of 2 bytes
    uint8_t substitute_name_size[2];   // The substitute name size. Consists of 2 bytes
    uint8_t print_name_offset[2];      // The print name offset. Consists of 2 bytes
    uint8_t print_name_size[2];        // The print name size. Consists of 2 bytes
};

/**
 * enum VOLUME_FLAGS - Possible flags for the volume (16-bit).
 */
typedef enum : uint16_t 
{
    VOLUME_DIRTY               = 0x0001,
    VOLUME_RESIZE_LOG_FILE     = 0x0002,
    VOLUME_UPGRADE_ON_MOUNT    = 0x0004,
    VOLUME_MOUNTED_ON_NT4      = 0x0008,
    VOLUME_DELETE_USN_UNDERWAY = 0x0010,
    VOLUME_REPAIR_OBJECT_ID    = 0x0020,
    VOLUME_CHKDSK_UNDERWAY     = 0x4000,
    VOLUME_MODIFIED_BY_CHKDSK  = 0x8000,
    VOLUME_FLAGS_MASK          = 0xc03f,
} VOLUME_FLAGS;

/**
 * VOLUME_INFO - Attribute Volume information (0x70).
 *
 * Always resident.
 * Present only in $Volume.
 * Windows 2000 uses NTFS 3.0 while Windows NT4 service pack 6a uses NTFS 1.2. I haven't personally seen other values yet.
 */
struct VOLUME_INFO
{
    uint64_t Reserved; // 0x00:
    uint8_t MajorVer;  // 0x08: NTFS major version number (before .)
    uint8_t MinorVer;  // 0x09: NTFS minor version number (after .)
    uint16_t Flags;	   // 0x0A: Volume flags, see VOLUME_FLAGS enum
};

static_assert(sizeof(VOLUME_INFO) == 0x0C);

// Object ID (0x40). Resident only???? 
struct ATTR_OBJECT_ID
{
    GUID ObjId;	        // 0x00: Unique Id assigned to file.
    GUID BirthVolumeId; // 0x10: Birth Volume Id is the Object Id of the Volume on.
                        // which the Object Id was allocated. It never changes.
    GUID BirthObjectId; // 0x20: Birth Object Id is the first Object Id that was ever assigned to this MFT Record. 
                        // I.e. If the Object Id is changed for some reason, this field will reflect the
                        // original value of the Object Id.
    GUID DomainId;	    // 0x30: Domain Id is currently unused, but it is intended to be used in a network environment 
                        // where the local machine is part of a Windows 2000 Domain. 
                        // This may be used in a Windows 2000 Advanced Server managed domain.
}; // 0x40

static_assert(sizeof(ATTR_OBJECT_ID) == 0x40);

struct INDEX_HDR
{
    uint32_t DEOffset;   // 0x00: The offset from the start of this structure to the first NTFS_DE.
    uint32_t Used;       // 0x04: The size of this structure plus all entries (quad-word aligned).
    uint32_t Allocated;  // 0x08: The allocated size of for this structure plus all entries.
    uint8_t Flags;	     // 0x0C: 0x00 = Small directory, 0x01 = Large directory.
    uint8_t reserved[3]; // 0x0D:
    //
    // DEOffset + Used <= Allocated
    //
};

static_assert(sizeof(INDEX_HDR) == 0x10);

// The list of collation rules for sorting views / indexes / etc (32bit).
enum class COLLATION_RULE: uint32_t
{
    BINARY   = 0x00,      // Collate by binary compare where the first byte is most significant.
    FILENAME = 0x01,      // Collate Unicode strings by comparing their 16-bit coding units, primarily ignoring case using the volume's $UpCase table,
                          // but falling back to a case-sensitive comparison if the names are equal ignoring case.
    UINT  = 0x10,         // Sorting is done according to ascending le32 key values. E.g.used for $SII index in $Secure, which sorts by security_id(le32).
    SID   = 0x11,         // Sorting is done according to ascending SID values. E.g.used for $O index in $Extend / $Quota.
    SECURITY_HASH = 0x12, // Sorting is done first by ascending hash values and second by ascending security_id values.E.g.used for $SDH index in $Secure.
    // $O of ObjId and "$R" for Reparse
    UINTS = 0x13         // Sorting is done according to a sequence of ascending le32 key values.E.g.used for $O index in $Extend / $ObjId
};

static_assert(sizeof(COLLATION_RULE) == 4);

// resident only
struct ATTR_INDEX_ROOT
{
    enum ATTR_TYPE AttrType;  // 0x00: The type of attribute to index on. 0 if entry does not use an attribute
    enum COLLATION_RULE Rule; // 0x04: The rule.
    uint32_t IndexBlockSize;  // 0x08: The size of each index block in bytes (in the index allocation attribute). Usually 4096 bytes. 
    uint8_t IndexBlockClst;   // 0x0C: The number of clusters or sectors per index record. 
                              // Number of clusters per index block (in the index allocation attribute) when index_block_size is greater or
                              // equal to the cluster size and number of sectors per index block when the index_block_size is smaller 
                              // than the cluster size.
    uint8_t reserved[3];
    struct INDEX_HDR ihdr;    // 0x10:
}; // 0x10

static_assert(sizeof(ATTR_INDEX_ROOT) == 0x20);
static_assert(offsetof(ATTR_INDEX_ROOT, ihdr) == 0x10);


// Index entry defines ( the field flags in NtfsDirEntry ).
#define NTFS_IE_HAS_SUBNODES (1)
#define NTFS_IE_LAST		 (2)

// Directory entry structure. 
// another name is INDEX_ENTRY_HEADER that contains INDEX_ENTRY entries inside it.
struct NTFS_DE 
{
    union 
    {
        MFT_REF RecRef; // 0x00: MFT record number with this file.
        struct 
        {
            uint16_t data_off;  // 0x00:
            uint16_t data_size; // 0x02:
            uint32_t reserved;	// 0x04: Must be 0.
        } view;
    };
    uint16_t size;		// 0x08: The size of this entry.
    uint16_t key_size;	// 0x0A: The size of File name attr in bytes (sizeof(ATTR_FILE_NAME) + length of file name).
    uint16_t flags;		// 0x0C: Entry flags: NTFS_IE_***.
    uint16_t reserved;	// 0x0E:

    // Here any indexed attribute can be placed.
    // One of them is: ATTR_FILE_NAME 

    // The last 8 bytes of this structure can contain the VCN of subnode.
    // This field is presented only if (flags & NTFS_IE_HAS_SUBNODES)
}; // 0x10 or 0x18

static_assert(sizeof(NTFS_DE) == 0x10);

// This struct located in clusters as a part of $INDEX_ALLOCATION attribute
struct INDEX_BUFFER 
{
    NTFS_RECORD_HEADER RecHeader; // 0x00: 'INDX', FixupOffset, FixupCnt, LogFileSeqNum
    uint64_t vcn;   // 0x10: Virtual cluster number of the index buffer. vcn if index >= cluster or vsn id index < cluster
    INDEX_HDR ihdr; // 0x18:
}; // 0x28

static_assert(sizeof(INDEX_BUFFER) == 0x28);


//typedef uint64_t CLST;

struct DATA_RUN_ITEM 
{
    uint64_t len; // 0x00: Length in clusters.
    uint64_t vcn; // 0x08: Virtual cluster number.
    uint64_t lcn; // 0x10: Logical cluster number.

    bool operator==(const DATA_RUN_ITEM& other) const { return (len == other.len) && (vcn == other.vcn) && (lcn == other.lcn); }
};

static_assert(sizeof(DATA_RUN_ITEM) == 0x18);

/**
 * struct BITMAP_ATTR - Attribute: Bitmap (0xb0).
 *
 * Contains an array of bits (aka a bitfield).
 *
 * When used in conjunction with the index allocation attribute, each bit
 * corresponds to one index block within the index allocation attribute. Thus
 * the number of bits in the bitmap * index block size / cluster size is the
 * number of clusters in the index allocation attribute.
 * Can be resident and non-resident
 */
struct ATTR_BITMAP_ATTR 
{
    uint8_t bitmap[1];	// Array of bits. 
};

constexpr uint32_t DEFAULT_SECTOR_SIZE = 512;
constexpr char NTFS_LABEL[] = "NTFS    ";

struct MBR_PARTITION_ENTRY
{
    uint8_t  BootFlag;     // 0x00: 0x08 -  bootable partition, 0x00 - non-bootable
    uint8_t  StartCHS[3];  // 0x01: old and unused
    uint8_t  Type;         // 0x04: 0x07 - NTFS partition, 0x0C - FAT, 0x83 - Linux, etc.
    uint8_t  EndCHS[3];    // 0x05: old and unused
    uint32_t FirstLBA;     // 0x08: First sector of partition. Counted from beginning of physical disk
    uint32_t SectorCount;  // 0x0C: total number of sectors occupied by partition starting from FirstLBA.
}; //0x10

static_assert(sizeof(MBR_PARTITION_ENTRY) == 16);


struct NTFS_BOOT_SECTOR {
    uint8_t     Jump[3];           // 0x00: jump to boot code
    uint8_t     OemId[8];          // 0x03: Magic "NTFS    "
    uint16_t    BytesPerSector;    // 0x0B: Size of a sector in bytes. 
    uint8_t     SectorsPerCluster; // 0x0D:
    uint8_t     Reserved[7];
    uint8_t     MediaDescriptor;   // 0x15: 0xf8 = hard disk
    uint16_t    Reserved2;
    uint16_t    SectorsPerTrack;   // 0x18: Required to boot Windows.
    uint16_t    NumberOfHeads;     // 0x1A: Required to boot Windows.
    uint32_t    HiddenSectors;     // 0x1C:
    uint32_t    Unused1;           // zero, NTFS diskedit.exe states that this is actually :
    // u8 physical_drive;		// 0x80
    // u8 current_head;		// zero
    // u8 extended_boot_signature;	// 0x80
    //u8 unused;			// zero
    uint32_t    Unused2;
    uint64_t    TotalSectors;          // 0x28: Number of sectors in volume. Gives maximum volume size of 2 ^ 63 sectors.
                                       // Assuming standard sector size of 512 bytes, the maximum byte size is approx. 4.7x10 ^ 21 bytes. (-;
    uint64_t    MftStartLcn;           // 0x30: Cluster location of mft data
    uint64_t    MftMirrorStartLcn;     // 0x38: Cluster location of copy of mft.
    int8_t      ClustersPerFileRecord; // 0x40: Mft record size in clusters.
    uint8_t     Reserved3[3];
    int8_t      ClustersPerIndexBlock; // 0x44: Index block size in clusters
    uint8_t     Reserved4[3];
    uint64_t    VolumeSerialNumber;    // 0x48:
    uint32_t    Checksum;              // 0x50: Boot sector checksum
}; // 0x54

static_assert(sizeof(NTFS_BOOT_SECTOR) == 84);

#pragma pack(pop)
