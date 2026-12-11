@set BASE=..\prj\

@set MFTReaderExe=%BASE%\MFTReader\x64\Release\MFTReader.exe
@set MFTReaderDLL=%BASE%\MFTReaderDLL\x64\Release\MFTReaderDLL64.dll
@set MFTReaderDLLBCB=%BASE%\MFTReaderDLLBCB\Win64x\Release\MFTReaderDLLBcb.dll
@set Readme=readme.txt

"c:\Program Files\WinRAR\winrar.exe" a -afzip -ep MFTReader.zip %MFTReaderExe% %MFTReaderDLL% %MFTReaderDLLBCB% %Readme%




