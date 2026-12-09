
#include "gtest/gtest.h"
#include "Readers.h"
#include "TestUtils.h"
#include "strutils/include/Ticks.h"

class MFTParserBaseTests : public ::testing::Test
{
protected:
    static void SetUpTestCase()
    {
        LogEngine::Logger& logger = LogEngine::GetFileLoggerST(MFT::LOGGER_NAME, MFT_TESTS_LOG_FILE);
        logger.SetLogLevel(LogEngine::llInfo);
        logger.Debug("MFTReaderBaseTests START");
    }
    static void TearDownTestCase()
    {
        LogEngine::Logger& logger = LogEngine::GetLogger(MFT::LOGGER_NAME);
        logger.Debug("MFTReaderBaseTests FINISH");
        LogEngine::ShutdownLoggers();
    }
    /*
    static void SetUpTestSuite()  // Called one time BEFORE all TEST_F tests of this fixture
    {       
        LogEngine::Logger& logger = LogEngine::GetFileLoggerST(MFT_LOGGER_NAME, "LogMFTReaderTests.log");
        logger.SetLogLevel(LogEngine::Levels::llDebug);
    }

    static void TearDownTestSuite() // Called one time AFTER all TEST_F tests of this fixture
    {
        LogEngine::ShutdownLoggers();
    }*/
};

TEST_F(MFTParserBaseTests, NormalizeVolume_1)
{
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U(""))); // no default value here, empty string indicates an error.
    EXPECT_EQ(U("\\\\.\\C:"), IRecordsLoader::NormalizeVolume(U("C")));
    EXPECT_EQ(U("\\\\.\\c:"), IRecordsLoader::NormalizeVolume(U("c")));
    EXPECT_EQ(U("\\\\.\\C:"), IRecordsLoader::NormalizeVolume(U("C:")));
    EXPECT_EQ(U("\\\\.\\c:"), IRecordsLoader::NormalizeVolume(U("c:")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("cc:")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("1")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("5:")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("$")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("-")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U(":")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("*")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U(" ")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U(".")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("..")));

    EXPECT_EQ(U("\\\\.\\D:"), IRecordsLoader::NormalizeVolume(U("D")));
    EXPECT_EQ(U("\\\\.\\d:"), IRecordsLoader::NormalizeVolume(U("d")));
    EXPECT_EQ(U("\\\\.\\D:"), IRecordsLoader::NormalizeVolume(U("D:")));
    EXPECT_EQ(U("\\\\.\\d:"), IRecordsLoader::NormalizeVolume(U("d:")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("dd")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("dd:")));
    
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\cc")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\CC:")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\1")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\*")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\ ")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\ :")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\-")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\$:")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\:")));

    EXPECT_EQ(U("\\\\.\\e:"), IRecordsLoader::NormalizeVolume(U("\\\\.\\e")));
    EXPECT_EQ(U("\\\\.\\e:"), IRecordsLoader::NormalizeVolume(U("\\\\.\\e:")));
    EXPECT_EQ(U("\\\\.\\e:"), IRecordsLoader::NormalizeVolume(U("\\\\.\\e:\\")));
    EXPECT_EQ(U("\\\\.\\e:"), IRecordsLoader::NormalizeVolume(U("\\\\.\\e:filename1")));
    EXPECT_EQ(U("\\\\.\\x:"), IRecordsLoader::NormalizeVolume(U("\\\\.\\x:folder\\filename1")));
    EXPECT_EQ(U("\\\\.\\X:"), IRecordsLoader::NormalizeVolume(U("\\\\.\\X:filename1")));
    EXPECT_EQ(U("\\\\.\\e:"), IRecordsLoader::NormalizeVolume(U("\\\\.\\e:\\folder\\filename1")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\filename1")));
    EXPECT_EQ(U(""), IRecordsLoader::NormalizeVolume(U("\\\\.\\cc")));

    EXPECT_TRUE(true);
}

TEST_F(MFTParserBaseTests, AbsPath_1)
{
    string_t curr = convert_string<char_t>(std::filesystem::current_path().wstring());

    EXPECT_EQ(U(""), IRecordsLoader::AbsPath(U(""))); 
    EXPECT_EQ(U(" "), IRecordsLoader::AbsPath(U(" ")));
    EXPECT_EQ(U("  "), IRecordsLoader::AbsPath(U("  ")));
    EXPECT_EQ(U("C:\\"), IRecordsLoader::AbsPath(U("C")));
    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c")));
    EXPECT_EQ(U("f:\\"), IRecordsLoader::AbsPath(U("f")));
    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c:")));
    EXPECT_EQ(U("x:\\"), IRecordsLoader::AbsPath(U("x:")));
    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c:\\")));
    EXPECT_EQ(U("f:\\"), IRecordsLoader::AbsPath(U("f:\\")));
    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c:\\\\")));
    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c:\\\\\\")));
    EXPECT_EQ(U("f:\\folder"), IRecordsLoader::AbsPath(U("f:\\folder")));
    EXPECT_EQ(U("c:\\folder\\file"), IRecordsLoader::AbsPath(U("c:\\folder\\\\file")));

    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c:/")));
    EXPECT_EQ(U("f:\\"), IRecordsLoader::AbsPath(U("f:/")));
    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c://")));
    EXPECT_EQ(U("c:\\"), IRecordsLoader::AbsPath(U("c:///")));
    EXPECT_EQ(U("f:\\folder"), IRecordsLoader::AbsPath(U("f://folder")));
    EXPECT_EQ(U("c:\\folder\\file"), IRecordsLoader::AbsPath(U("c:/folder/file")));

    string_t val = curr + U("\\1");
    EXPECT_EQ(val, IRecordsLoader::AbsPath(U("1")));
    val = curr + U("\\:");
    EXPECT_EQ(val, IRecordsLoader::AbsPath(U(":")));
    val = curr + U("\\$");
    EXPECT_EQ(val, IRecordsLoader::AbsPath(U("$")));
    val = curr + U("\\^");
    EXPECT_EQ(val, IRecordsLoader::AbsPath(U("^")));
    val = curr;
    EXPECT_EQ(curr, IRecordsLoader::AbsPath(U(".")));
    val = curr;
    val = val.substr(0, val.find_last_of('\\')); // need to remove last dir from path
    EXPECT_EQ(val, IRecordsLoader::AbsPath(U("..")));
}

TEST_F(MFTParserBaseTests, Open_1)
{
    TWinAPIRecordsLoader ldr;
    ldr.Open(U("c:")); // generates an exception if not run as Admin
    ldr.Open(U("c"));
    ldr.Open(U("c:\\testfile"));
}

TEST_F(MFTParserBaseTests, Open_2)
{
    TWinAPIRecordsLoader ldr;

    EXPECT_THROW(ldr.Open(U("d:")), std::system_error); 
    EXPECT_THROW(ldr.Open(U("f")), std::system_error);

    EXPECT_THROW(ldr.Open(U(":")), std::runtime_error);
    EXPECT_THROW(ldr.Open(U("\\")), std::runtime_error); // first symbol should be alfa sym
    EXPECT_THROW(ldr.Open(U("/")), std::runtime_error);

    EXPECT_THROW(ldr.Open(U("::")), std::runtime_error);
    EXPECT_THROW(ldr.Open(U("\\\\")), std::runtime_error);
    EXPECT_THROW(ldr.Open(U("//")), std::runtime_error);

    EXPECT_THROW(ldr.Open(U("\\.\\")), std::runtime_error);
    EXPECT_THROW(ldr.Open(U("\\\\.\\")), std::runtime_error);
    EXPECT_THROW(ldr.Open(U("\\\\.\\\\")), std::runtime_error);

}

TEST_F(MFTParserBaseTests, OpenClose_1)
{
    TWinAPIRecordsLoader ldr;

    ldr.Close();

    ldr.Open(U("c:")); // generates an exception if not run as Admin
    ldr.Close();
    ldr.Close();

    ldr.Open(U("c"));
    ldr.Open(U("c:\testfile"));
    ldr.Close();

    ldr.Open(U("c"));
    EXPECT_THROW(ldr.Open(U("//")), std::runtime_error);
    ldr.Close();
}

// MFT IDs will be different for different disks, this test linked to one disk only
TEST_F(MFTParserBaseTests, MFTRecIdByPath_1)
{
    TWinAPIRecordsLoader ldr(U("c:")); // assume that all path are on C:
    TMFTBaseReader ps(ldr);

    THArray<std::pair<uint32_t, ci_string>> testData{
        {0, U("c:\\$MFT")},
        {MFT_ROOT_REC_ID, U("C")}, {MFT_ROOT_REC_ID, U("C:")}, { MFT_ROOT_REC_ID, U("C:\\")},
        {0, U("")}, {0, U("\\")}, {MFT_ROOT_REC_ID, U("C:\"")}, {0, U("\"")},
        {0, U("\\\\\\")}, {0, U("users")}, { 0, U("users\\default")},
        {0, U("d:")}, {0, U("d:\\windows")}, { 0, U("C:\\win")},
        {0, U("C:\\windows\\4444\\5555\\5.txt")}, {0, U("C:\\windows\\windows")},
        {0, U("C:\\ProgramFiles")},{0, U("C:\\Program  Files")},
        {58663, U("C:\\windows")}, {58663, U("c:\\WINDOWS")}, {58663, U("C:\\WindowS")},
        {MFT_ROOT_REC_ID, U("C:WindowS")}, {0, U("D:WindowS")},
        {104227, U("c:\\hiberfil.sys")}, {3239, U("c:\\pagefile.sys")},
        {57651, U("c:\\program files")}, {57651, U("c:\\Program Files")},
        {406846, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\")},
        {406846, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-bisect--helper.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-branch.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-column.exe")},
        {793004, U("c:\\Windows\\WinSxS\\amd64_amdgpio2.inf.resources_31bf3856ad364e35_10.0.26100.1_ru-ru_973ad9b5977fab1e\\")},
        {98425, U("c:\\Program Files\\Google\\Chrome\\Application")},
        {98426, U("c:\\Program Files\\Google\\Chrome\\Application\\SetupMetrics")},
    };

    for (auto p : testData)
    {
        auto expctValue = ps.MFTRecIdByPath(p.second);
        if (expctValue)
            EXPECT_EQ(p.first, expctValue.value());
        else
            EXPECT_EQ(p.first, 0ul);
            //EXPECT_TRUE(false) << "GetMFTRecIdByPath failed with error: " << ErrorCodeNames[(uint8_t)expctValue.error()];
    }
}


// MFT IDs will be different for different disks, this test linked to disk C: only
TEST_F(MFTParserBaseTests, PathByMFTRecId_1)
{
    TWinAPIRecordsLoader ldr(U("c:")); // assume that all path are on C:
    TMFTBaseReader ps(ldr);

    THArray<std::pair<uint32_t, ci_string>> testData
    {
        {MFT_ROOT_REC_ID, U("C:")},
        {0, U("c:\\$MFT")}, 
        {1, U("C:\\$MFTMirr")}, {2, U("C:\\$LogFile")},
        {58663, U("C:\\windows")},
        {104227, U("c:\\hiberfil.sys")}, {3239, U("c:\\pagefile.sys")},
        {57651, U("c:\\program files")}, {57651, U("c:\\Program Files")},
        {406846, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\bin\\git.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\bin\\git-receive-pack.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-bisect--helper.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-branch.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-column.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-am.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-add.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-log.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-annotate.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-apply.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-cherry.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-clean.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-clone.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-diff.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-help.exe")},
        {405697, U("c:\\Program Files\\Git\\mingw64\\libexec\\git-core\\git-version.exe")},
        {793004, U("c:\\Windows\\WinSxS\\amd64_amdgpio2.inf.resources_31bf3856ad364e35_10.0.26100.1_ru-ru_973ad9b5977fab1e")},
        {98425, U("c:\\Program Files\\Google\\Chrome\\Application")},
        {98426, U("c:\\Program Files\\Google\\Chrome\\Application\\SetupMetrics")},
        
    };

    for (auto p : testData)
    {
        THArray<std::wstring> paths;
        MFT_REF id{ p.first };
        paths.Clear();
        EXPECT_EQ(TErrorCode::Success, ps.PathByMFTRecID(id, paths));
        EXPECT_TRUE(EXPECT_ONE_OF(p.second, paths));
    }
}

static bool is_in(uint val, uint* arr, uint cnt)
{
    for (uint i = 0; i < cnt; i++)
        if (val == arr[i]) return true;

    return false;
}

TEST_F(MFTParserBaseTests, BitField_1)
{
    const uint32_t DWORDS = 10;
    const uint64_t BITS = DWORDS*64;

    TBitField bmp;
    bmp.SetData(DWORDS, false); // 10 dwords it is 640 bits in total

    uint arr[] = {4,6,100,55,639,199,9, 0,1,2,3, 512, 127,128,129, 600,599,601,602,603};
    
    for(uint val: arr)
        bmp.SetTrue(val);
    
    for (uint val : arr)
        ASSERT_EQ(true, bmp.Test(val));

    for (uint i = 0; i < BITS; i++)
        if (is_in(i, arr, sizeof(arr)/sizeof(arr[0])))
            ASSERT_EQ(true, bmp.Test(i));
        else
            ASSERT_EQ(false, bmp.Test(i));
}


#define ARRCNT 5

// copy one object two times and check that copied object frees successfully 
TEST_F(MFTParserBaseTests, testCopyBitmapAndITEM_INFO)
{
    static_assert(std::is_copy_constructible<TBitField>::value, "TBitField must be copy constructible");
    static_assert(std::is_copy_assignable<TBitField>::value, "TBitField must be copy assignable");

    THArray<ITEM_INFO>* arr = new THArray<ITEM_INFO>;

    uint64_t arr64_1[ARRCNT] = { 0x111111, 0x222222, 0x333333, 0x444444, 0x555555 };
    uint64_t arr64_2[ARRCNT] = { 0x666666, 0x777777, 0x888888, 0x999999, 0x000000 };
    uint64_t arr64_3[ARRCNT] = { 0x112233, 0x445566, 0x778899, 0x990011, 0x223344 };
    uint64_t arr64_4[ARRCNT] = { 0x123456, 0x789012, 0x345678, 0x901234, 0x567890 };
    uint64_t arr64_5[ARRCNT] = { 0x111222, 0x333444, 0x555666, 0x777888, 0x999000 };

    ITEM_INFO item1;
    item1.Node.Bitmap.SetData(arr64_1, ARRCNT);

    ITEM_INFO item2;
    item1.Node.Bitmap.SetData(arr64_2, ARRCNT);

    ITEM_INFO item3;
    item1.Node.Bitmap.SetData(arr64_3, ARRCNT);

    item1 = item3;

    arr->AddValue(item1);
    arr->AddValue(item2);
    arr->AddValue(item1);
    arr->AddValue(item3);

    EXPECT_EQ(arr->Count(), 4ul);

    delete arr;
}

// during memory reallocate in THArray<T> class objects are created and freed
// check that copies of ITEM_INFO class properly copied and freed aftewards
TEST_F(MFTParserBaseTests, testITEM_INFOReallocateInArray)
{
    static_assert(std::is_copy_constructible<TBitField>::value, "TBitField must be copy constructible");
    static_assert(std::is_copy_assignable<TBitField>::value, "TBitField must be copy assignable");

    THArray<ITEM_INFO> arr;

    uint64_t arr64_1[ARRCNT] = { 0x111111, 0x222222, 0x333333, 0x444444, 0x555555 };
    uint64_t arr64_2[ARRCNT] = { 0x666666, 0x777777, 0x888888, 0x999999, 0x000000 };
    uint64_t arr64_3[ARRCNT] = { 0x112233, 0x445566, 0x778899, 0x990011, 0x223344 };
    uint64_t arr64_4[ARRCNT] = { 0x123456, 0x789012, 0x345678, 0x901234, 0x567890 };
    uint64_t arr64_5[ARRCNT] = { 0x111222, 0x333444, 0x555666, 0x777888, 0x999000 };

    ITEM_INFO item1;
    item1.Node.Bitmap.SetData(arr64_1, ARRCNT);
    EXPECT_EQ(0, memcmp(item1.Node.Bitmap.GetData(), arr64_1, ARRCNT * sizeof(uint64_t)));

    ITEM_INFO item2;
    item2.Node.Bitmap.SetData(arr64_2, ARRCNT);
    EXPECT_EQ(0, memcmp(item2.Node.Bitmap.GetData(), arr64_2, ARRCNT * sizeof(uint64_t)));

    ITEM_INFO item3;
    item3.Node.Bitmap.SetData(arr64_3, ARRCNT);
    EXPECT_EQ(0, memcmp(item3.Node.Bitmap.GetData(), arr64_3, ARRCNT * sizeof(uint64_t)));

    ITEM_INFO item4;
    item4.Node.Bitmap.SetData(arr64_4, ARRCNT);
    EXPECT_EQ(0, memcmp(item4.Node.Bitmap.GetData(), arr64_4, ARRCNT * sizeof(uint64_t)));

    ITEM_INFO item5;
    item5.Node.Bitmap.SetData(arr64_5, ARRCNT);
    EXPECT_EQ(0, memcmp(item5.Node.Bitmap.GetData(), arr64_5, ARRCNT * sizeof(uint64_t)));

    arr.AddValue(item1);
    arr.AddValue(item2);
    arr.AddValue(item1);
    arr.AddValue(item3); 
    arr.AddValue(item4); //reallocate should happen here
    arr.AddValue(item5);

    EXPECT_EQ(arr.Count(), 6ul);
    EXPECT_EQ(0, memcmp(arr[0].Node.Bitmap.GetData(), arr64_1, ARRCNT * sizeof(uint64_t)));
    EXPECT_EQ(0, memcmp(arr[1].Node.Bitmap.GetData(), arr64_2, ARRCNT * sizeof(uint64_t)));
    EXPECT_EQ(0, memcmp(arr[2].Node.Bitmap.GetData(), arr64_1, ARRCNT * sizeof(uint64_t)));
    EXPECT_EQ(0, memcmp(arr[3].Node.Bitmap.GetData(), arr64_3, ARRCNT * sizeof(uint64_t)));
    EXPECT_EQ(0, memcmp(arr[4].Node.Bitmap.GetData(), arr64_4, ARRCNT * sizeof(uint64_t)));
    EXPECT_EQ(0, memcmp(arr[5].Node.Bitmap.GetData(), arr64_5, ARRCNT * sizeof(uint64_t)));
}

TEST_F(MFTParserBaseTests, testTick_1)
{
    EXPECT_FALSE(Ticks::IfExists("tick1"));
    EXPECT_FALSE(Ticks::IfExists(""));
    EXPECT_FALSE(Ticks::IfExists("t"));

    Ticks::Start("tick1");
    EXPECT_TRUE(Ticks::IfExists("tick1"));
    EXPECT_FALSE(Ticks::IfExists("tick2"));
    EXPECT_FALSE(Ticks::IfExists(""));

    Ticks::Clear();
    
    EXPECT_FALSE(Ticks::IfExists("tick1"));
    EXPECT_FALSE(Ticks::IfExists("tick2"));
    EXPECT_FALSE(Ticks::IfExists(""));

    Ticks::Finish("missing_tick");
    
    EXPECT_TRUE(Ticks::IfExists("missing_tick"));
    EXPECT_FALSE(Ticks::IfExists("tick2"));
    EXPECT_FALSE(Ticks::IfExists(""));

    auto t = Ticks::GetTick("missing_tick"); // missing tick
    t = Ticks::GetTick("tick1"); // missing tick
    t = Ticks::GetTick(""); // missing tick


}
