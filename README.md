# MFTReader tool
This project is an attempt to create application that reads NTFS system directly.
"Directly" means that application reads raw data (MFT records) of NTFS filesystem, parses it and gets required data from there.

There is no much information in Internet and in Microsoft documentation about NTFS filesystem structure. Microsoft does not disclose this information.
There are however a number of articles in Internet describing NTFS filesystem structure with different level of details.
MFTReader application is based on this information.

What MFTReader app can do:
- read single file/folder information by path. Show all NTFS attributes, their fields and some more.
- read single file/folder information by MFT Record ID. Show all NTFS attributes, their fields and some more.
- read entire NTFS filesystem (all files and folders, their attributes, without file data) and build statistic. That cannot built with using other methods.

Statistic that is built by MFTReader app includes:
- number of hard links for file
- number of file names assigned to the file/folder (you will discover many interesting things here!)
- number and names of data streams assigned to file/folder (very interesting too)
- number of NTFS attributes that file/folder has (do not mix with file DOS file attributes, NTFS attributes is a different thing)
- number of files having Logger Utility Stream attribute
- statistic of files having either resident or non-resident NTFS attributes
- number of reparse points for the file/folder
- file that has the largest number of file names
- file that the largest number of attributes (of any type)
- file that has the largest number of data streams
- folders that has the largest number of files in it
- other info.

MFTReader works only with NTFS file systems and does not work with other filesystem types.


## How to use this tool
### Command line parameters
MFTReader has 3 commands (`-r, -p, -s`), each command can have one or two parameters.
Only one command can be specified at a time. For example, you cannot specify both -r and -s commands in single call.

```
Usage: MFTReader -command <arg1>...<argN>

Commands:
-r, --record <req arg> <arg> Display information about MFT record. First argument is MFT record ID, 
                             second argument - volume name (if omitted default volume c:\ is used).
-p, --path   <arg>           Display information about file/directory by specified path.
-s, --stat   <arg>           Collect and show interesting volume statistics.

```


### Read file information by path
Type in console the following command.

```bash
MFTReaderConsole.exe -p c:\windows\notepad.exe
```
You will get the output similar to below.

Also you can specify only file name or relative path as an argument of -p command.
In this case application will build full path using current application directory.

```bash
cd c:\windows\
MFTReaderConsole.exe -p notepad.exe
```

Alternate paths - you will be surprised how many files have alternate names (hard links).

MFT Rec ID - shown in both dec and hex format. You can use this id later to request information about this file.

MFT Changed - datetime when this attribute (not file) has changed. This date hasn't shown any where in Windows Explorer.

You may notice that some information is duplicated e.g. datetime fields present in both STANDARD_INFO and FILENAME attributes.
This is how NTFS filesystem works. It has some data duplication for better speed.

```
MFTReader shows useful information about your NTFS file system.

Info about file  : c:\windows\notepad.exe
MFT Record       : 853 523
Alternate paths  : c:\Windows\notepad.exe
                   c:\Windows\WinSxS\amd64_microsoft-windows-notepad_31bf3856ad364e35_10.0.26100.8737
                   _none_0abe6ba8201cb866\notepad.exe
                   c:\Windows\System32\notepad.exe


+-------------------------------------------------------+
|           MFT Record ID: 0xd0613 (#853523)            |
+-------------------------------------------------------+

  MFT Rec Signature     :'FILE'
  MFT Rec Type          :'IN USE'
  MFT Rec ID            : 0xd0613 (853'523)
  MFT Rec Sequence      : 9
  MFT Log Seq Number    : 278 274 101 483
  MFT Parent Rec ID     : s:0x0 h:0x0 l:0x0 (0) BASE
  MFT Hard Links Count  : 3
  MFT Next Attr ID      : 16
  MFT Rec Size          : 776
  MFT Allocated Size    : 1'024

  #1 -------- Attribute STANDARD_INFO (0x10) --------
  Attr location:        0xd0613 (853'523)
  Residence:            RESIDENT
  Type:                 STANDARD_INFO 0x10
  Attr ID:              0
  Flags:                0
  Indexed:              0
  Created:              27-Jul-26 10:54:05 AM
  Modified:             27-Jul-26 10:54:05 AM
  MFT Changed:          28-Jul-26 10:15:50 PM
  Last Access:          04-Sep-26 10:42:00 PM
  DOS Attrib:           0x40020 ----A----------L-
  Version Number:       0
  Max Version num:      0
  Class Id:             0
  Owner Id:             0
  USN:                  0x9a2d33e90
  Security ID:          9'002
  Quota Charged:        0

  #2 ---------- Attribute FILENAME (0x30) -----------
  Attr location:        0xd0613 (853'523)
  Residence:            RESIDENT
  Type:                 FILENAME 0x30
  Attr ID:              13
  Flags:                0
  Indexed:              1
  File Name:            'notepad.exe'
  Name Type:            'POSIX' 0x0
  DOS Attrib:           0x40020 ----A----------L-
  Parent Rec ID:        s:0x2 h:0x0 l:0xe527 (58'663)
  Created:              27-Jul-26 10:54:05 AM
  Modified:             27-Jul-26 10:54:05 AM
  MFT Changed:          28-Jul-26 10:15:18 PM
  Last Access:          28-Jul-26 9:49:03 PM

  #3 ---------- Attribute FILENAME (0x30) -----------
  Attr location:        0xd0613 (853'523)
  Residence:            RESIDENT
  Type:                 FILENAME 0x30
  Attr ID:              11
  Flags:                0
  Indexed:              1
  File Name:            'notepad.exe'
  Name Type:            'UNICODE_AND_DOS' 0x3
  DOS Attrib:           0x40020 ----A----------L-
  Parent Rec ID:        s:0x3 h:0x0 l:0xf675b (1'009'499)
  Created:              27-Jul-26 10:54:05 AM
  Modified:             27-Jul-26 10:54:05 AM
  MFT Changed:          28-Jul-26 9:49:03 PM
  Last Access:          28-Jul-26 9:48:51 PM

  #4 ---------- Attribute FILENAME (0x30) -----------
  Attr location:        0xd0613 (853'523)
  Residence:            RESIDENT
  Type:                 FILENAME 0x30
  Attr ID:              15
  Flags:                0
  Indexed:              1
  File Name:            'notepad.exe'
  Name Type:            'POSIX' 0x0
  DOS Attrib:           0x40020 ----A----------L-
  Parent Rec ID:        s:0x2 h:0x0 l:0xfbf5 (64'501)
  Created:              27-Jul-26 10:54:05 AM
  Modified:             27-Jul-26 10:54:05 AM
  MFT Changed:          28-Jul-26 10:15:22 PM
  Last Access:          28-Jul-26 9:49:03 PM

  #5 ------------ Attribute DATA (0x80) -------------
  Attr location:        0xd0613 (853'523)
  Residence:            NON - RESIDENT
  Type:                 DATA 0x80
  Attr ID:              4
  Flags:                0
  StartVCN:             0
  LastVCN:              87
  RealSize:             360'448 bytes
  StreamSize:           360'448 bytes
  Allocated Size:       360'448 bytes
  Data Runs Count:      1
  Total Clusters Used:  88

  Data Runs List:
  #0 | VCN:  0 | LCN:  10'042'328 | Len: 88

  #6 ------- Attribute EA_INFORMATION (0xd0) --------
  Attr location:        0xd0613 (853'523)
  Residence:            RESIDENT
  Type:                 EA_INFORMATION 0xd0
  Attr ID:              6
  Flags:                0
  Indexed:              0

  #7 ------------- Attribute EA (0xe0) --------------
  Attr location:        0xd0613 (853'523)
  Residence:            NON - RESIDENT
  Type:                 EA 0xe0
  Attr ID:              14
  Flags:                0
  StartVCN:             0
  LastVCN:              0
  RealSize:             432 bytes
  StreamSize:           432 bytes
  Allocated Size:       4'096 bytes

  #8 ----- Attribute LOGGED_UTIL_STREAM (0x100) -----
  Attr location:        0xd0613 (853'523)
  Residence:            RESIDENT
  Type:                 LOGGED_UTIL_STREAM 0x100
  Attr ID:              12
  Attr Name:            '$TXF_DATA'
  Flags:                0
  Indexed:              0

+-------------------------------------------------------+
|        END of MFT Record ID: 0xd0613 (#853523)        |
+-------------------------------------------------------+

```

### Read file information by MFT record ID

MFT record ID can be specified either in decimal or hexadecimal numeral system.

```bash
MFTReaderConsole.exe -r 53523
MFTReaderConsole.exe -r 53523 d:\
MFTReaderConsole.exe -r 0xd0613
```

Your laptop can have several NTFS volumes. By default application looks MFT record on drive C:.
If you would like to look for MFT record on another disk you can specify disk name as a second argument of `-r` command.


### Collect and show files/directories statistic for entire volume

to collect statistic about entire disk use `-s` command.
You also can explicitly tell which disk you would like to analyse. Specify disk letter as a parameter of `-s` command. 
If you don't specify disk, c:\ will be use by default.

```bash
MFTReaderConsole.exe -s
MFTReaderConsole.exe -s d:
```

