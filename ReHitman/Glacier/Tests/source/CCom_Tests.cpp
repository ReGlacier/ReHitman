#include <gtest/gtest.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CCOMType.h>
#include <Glacier/Com/CCOMTypeCast.h>
#include <Glacier/Com/CCOMFormat.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>

using namespace Glacier;

namespace Glacier { extern CCOMTypeCast CCOMTypeTable[18]; }


class CComTest : public ::testing::Test
{
protected:
    CComTest()
    {
        memcpy(m_TypeTableBefore, CCOMTypeTable, sizeof(m_TypeTableBefore));
    }

    void SetUp() override
    {
        m_pCom = ZUniMemory::New<CCom>();
        ExpectTypeTableUnchanged();
    }

    void TearDown() override
    {
        ZUniMemory::Delete(m_pCom);
        m_pCom = nullptr;
        ExpectTypeTableUnchanged();
    }

    void ExpectTypeTableUnchanged() const
    {
        for (int i = 0; i < 18; ++i)
        {
            SCOPED_TRACE(i);
            const auto& before = m_TypeTableBefore[i];
            const auto& after = CCOMTypeTable[i];
            EXPECT_EQ(after.lLetters, before.lLetters);
            EXPECT_EQ(after.lTypeLen, before.lTypeLen);
            EXPECT_EQ(after.eComType, before.eComType);
            EXPECT_EQ(after.eLen, before.eLen);
            EXPECT_EQ(after.eCComFormat, before.eCComFormat);
        }
    }

    CCOMTypeCast m_TypeTableBefore[18];
    CCom* m_pCom = nullptr;
};

// ---------------------------------------------------------------------------
// Constructor / Initial State
// ---------------------------------------------------------------------------

TEST_F(CComTest, NativeTypeTableRetainsAll18Mappings)
{
    // Expected PC table from CSharedCom.cpp; this is read-only test data.
    const struct
    {
        const char* prefix;
        CCOMType type;
        int length;
        int format;
    } expected[] = {
        { "b",    CCOM_TYPE_BOOL,       4, CCOM_FORMAT_BOOL },
        { "c",    CCOM_TYPE_CHAR,       4, CCOM_FORMAT_CHAR },
        { "l",    CCOM_TYPE_INT32,      4, CCOM_FORMAT_int32 },
        { "f",    CCOM_TYPE_FLOAT,      4, CCOM_FORMAT_FLOAT },
        { "r",    CCOM_TYPE_REF,        4, CCOM_FORMAT_int32 },
        { "p",    CCOM_TYPE_PTR,        4, CCOM_FORMAT_CHAR | CCOM_FORMAT_int32 | CCOM_FORMAT_FLOAT | CCOM_FORMAT_CLASS },
        { "v3",   CCOM_TYPE_V3,        12, CCOM_FORMAT_FLOAT },
        { "fv3",  CCOM_TYPE_FV3,       12, CCOM_FORMAT_FLOAT },
        { "m33",  CCOM_TYPE_M33,       36, CCOM_FORMAT_FLOAT },
        { "fm33", CCOM_TYPE_FM33,      36, CCOM_FORMAT_FLOAT },
        { "str",  CCOM_TYPE_STRING,     0, CCOM_FORMAT_CHAR },
        { "blk",  CCOM_TYPE_BLOCK,      0, CCOM_FORMAT_CHAR },
        { "file", CCOM_TYPE_FILE,       0, CCOM_FORMAT_CHAR },
        { "data", CCOM_TYPE_DATA,       0, CCOM_FORMAT_int32 },
        { "gref", CCOM_TYPE_GEOMREF,    4, CCOM_FORMAT_int32 },
        { "grft", CCOM_TYPE_GEOMREFTAB, 0, CCOM_FORMAT_int32 },
        { "zmsg", CCOM_TYPE_ZMSG,       2, CCOM_FORMAT_int32 },
        { "sref", CCOM_TYPE_AUDIOREF,   4, CCOM_FORMAT_int32 },
    };
    static_assert(sizeof(expected) / sizeof(expected[0]) == 18);

    for (int i = 0; i < 18; ++i)
    {
        SCOPED_TRACE(i);
        const auto& entry = expected[i];
        const auto& actual = CCOMTypeTable[i];
        const int prefixLength = static_cast<int>(strlen(entry.prefix));
        int letters = 0;
        for (int j = 0; j < 4; ++j)
        {
            const char letter = j < prefixLength ? entry.prefix[j] : ' ';
            letters |= static_cast<int>(letter) << (24 - j * 8);
        }

        EXPECT_EQ(actual.lLetters, letters);
        EXPECT_EQ(actual.lTypeLen, prefixLength);
        EXPECT_EQ(actual.eComType, entry.type);
        EXPECT_EQ(actual.eLen, entry.length);
        EXPECT_EQ(actual.eCComFormat, entry.format);
        EXPECT_EQ(m_pCom->GetTypeCast(entry.type), &CCOMTypeTable[i]);
        EXPECT_EQ(m_pCom->GetTypeCast(entry.prefix), &CCOMTypeTable[i]);
    }

    EXPECT_EQ(m_pCom->GetTypeCast("sName"), nullptr);
    EXPECT_EQ(m_pCom->GetTypeCast("iScore"), nullptr);
}

TEST_F(CComTest, ConstructorInitializesMembers)
{
    EXPECT_NE(m_pCom->m_pMemory, nullptr);
    EXPECT_EQ(m_pCom->m_pMemory, m_pCom->m_Memory);
    EXPECT_EQ(m_pCom->m_ComDat.Count(), 0);
    EXPECT_EQ(m_pCom->m_OffsetAlloc.GetNrFreeLinks(), 1u);
}

// ---------------------------------------------------------------------------
// AddValOfType + GetpVal (low-level insert/retrieve)
// ---------------------------------------------------------------------------

TEST_F(CComTest, AddValOfType_StoresValue)
{
    const char* name = "testScore";
    int nameLen = static_cast<int>(strlen(name)) + 1;
    int value = 12345;

    CCOMTypeCast* pType = m_pCom->GetTypeCast(CCOM_TYPE_INT32);
    ASSERT_NE(pType, nullptr);

    m_pCom->AddValOfType(name, nameLen, pType, sizeof(value), reinterpret_cast<const char*>(&value));

    ComValueInfo* pInfo = m_pCom->GetpVal(name, 0);
    ASSERT_NE(pInfo, nullptr);
    EXPECT_EQ(pInfo->lNameLen, nameLen);
    EXPECT_EQ(pInfo->lDataLen, static_cast<int>(sizeof(value)));
    EXPECT_EQ(pInfo->lType, pType);

    const char* pStoredName = reinterpret_cast<const char*>(pInfo + 1);
    EXPECT_STREQ(pStoredName, name);

    const int* pStoredData = reinterpret_cast<const int*>(pStoredName + nameLen);
    EXPECT_EQ(*pStoredData, value);
}

TEST_F(CComTest, AddValOfType_OverwritesExistingByName)
{
    const char* name = "ammoCount";
    int nameLen = static_cast<int>(strlen(name)) + 1;
    int firstVal = 30;
    int secondVal = 99;

    CCOMTypeCast* pType = m_pCom->GetTypeCast(CCOM_TYPE_INT32);

    m_pCom->AddValOfType(name, nameLen, pType, sizeof(firstVal), reinterpret_cast<const char*>(&firstVal));
    m_pCom->AddValOfType(name, nameLen, pType, sizeof(secondVal), reinterpret_cast<const char*>(&secondVal));

    ComValueInfo* pInfo = m_pCom->GetpVal(name, 0);
    ASSERT_NE(pInfo, nullptr);

    const char* pData = reinterpret_cast<const char*>(pInfo + 1) + pInfo->lNameLen;
    EXPECT_EQ(*reinterpret_cast<const int*>(pData), secondVal);
}

TEST_F(CComTest, GetpVal_ReturnsNullForMissingKey)
{
    EXPECT_EQ(m_pCom->GetpVal("missing", 0), nullptr);
}

TEST_F(CComTest, GetpVal_ReturnsNullForNullName)
{
    EXPECT_EQ(m_pCom->GetpVal(nullptr, 0), nullptr);
}

// ---------------------------------------------------------------------------
// Exists
// ---------------------------------------------------------------------------

TEST_F(CComTest, Exists_ReturnsTrueForExistingKey)
{
    const char* name = "flag";
    int nameLen = static_cast<int>(strlen(name)) + 1;
    uint32_t val = 1;

    CCOMTypeCast* pType = m_pCom->GetTypeCast(CCOM_TYPE_BOOL);
    m_pCom->AddValOfType(name, nameLen, pType, sizeof(val), reinterpret_cast<const char*>(&val));

    EXPECT_TRUE(m_pCom->Exists(name, 0));
}

TEST_F(CComTest, Exists_ReturnsFalseForMissingKey)
{
    EXPECT_FALSE(m_pCom->Exists("noSuchKey", 0));
}

TEST_F(CComTest, Exists_ReturnsFalseForNullName)
{
    EXPECT_FALSE(m_pCom->Exists(nullptr, 0));
}

// ---------------------------------------------------------------------------
// RemoveVal
// ---------------------------------------------------------------------------

TEST_F(CComTest, RemoveVal_RemovesAndReturnsTrue)
{
    const char* name = "gravity";
    int nameLen = static_cast<int>(strlen(name)) + 1;
    float val = 9.8f;

    CCOMTypeCast* pType = m_pCom->GetTypeCast(CCOM_TYPE_FLOAT);
    m_pCom->AddValOfType(name, nameLen, pType, sizeof(val), reinterpret_cast<const char*>(&val));

    EXPECT_TRUE(m_pCom->Exists(name, 0));
    EXPECT_TRUE(m_pCom->RemoveVal(name, 0));
    EXPECT_FALSE(m_pCom->Exists(name, 0));
    EXPECT_EQ(m_pCom->GetpVal(name, 0), nullptr);
}

TEST_F(CComTest, RemoveVal_ReturnsFalseForMissingKey)
{
    EXPECT_FALSE(m_pCom->RemoveVal("ghost", 0));
}

TEST_F(CComTest, RemoveVal_ReturnsFalseForNullName)
{
    EXPECT_FALSE(m_pCom->RemoveVal(nullptr, 0));
}

TEST_F(CComTest, RemoveVal_HandlesZeroLengthName)
{
    const char* name = "data";
    int nameLen = static_cast<int>(strlen(name)) + 1;

    CCOMTypeCast* pType = m_pCom->GetTypeCast(CCOM_TYPE_INT32);
    int val = 42;
    m_pCom->AddValOfType(name, nameLen, pType, sizeof(val), reinterpret_cast<const char*>(&val));

    EXPECT_TRUE(m_pCom->RemoveVal(name, 0));
    EXPECT_FALSE(m_pCom->Exists(name, 0));
}

// ---------------------------------------------------------------------------
// Clear
// ---------------------------------------------------------------------------

TEST_F(CComTest, Clear_RemovesAllEntries)
{
    CCOMTypeCast* pType = m_pCom->GetTypeCast(CCOM_TYPE_INT32);
    int val = 1;
    m_pCom->AddValOfType("a", 2, pType, sizeof(val), reinterpret_cast<const char*>(&val));
    m_pCom->AddValOfType("b", 2, pType, sizeof(val), reinterpret_cast<const char*>(&val));
    m_pCom->AddValOfType("c", 2, pType, sizeof(val), reinterpret_cast<const char*>(&val));

    EXPECT_EQ(m_pCom->m_ComDat.Count(), 3);

    m_pCom->Clear();

    EXPECT_EQ(m_pCom->m_ComDat.Count(), 0);
    EXPECT_FALSE(m_pCom->Exists("a", 0));
    EXPECT_FALSE(m_pCom->Exists("b", 0));
    EXPECT_FALSE(m_pCom->Exists("c", 0));
    EXPECT_EQ(m_pCom->m_pMemory, m_pCom->m_Memory);
    EXPECT_EQ(m_pCom->m_OffsetAlloc.GetNrFreeLinks(), 1u);
}

// ---------------------------------------------------------------------------
// Alloc + Free
// ---------------------------------------------------------------------------

TEST_F(CComTest, Alloc_ReturnsValidPointer)
{
    void* pData = m_pCom->Alloc(64);
    EXPECT_NE(pData, nullptr);

    uintptr_t offset = reinterpret_cast<uintptr_t>(pData) - reinterpret_cast<uintptr_t>(m_pCom->m_pMemory);
    EXPECT_GE(offset, 4u);
    EXPECT_LT(offset, 0x4000u);
}

TEST_F(CComTest, Alloc_AlignedTo4Bytes)
{
    void* p1 = m_pCom->Alloc(1);
    void* p2 = m_pCom->Alloc(1);
    void* p3 = m_pCom->Alloc(3);

    uintptr_t addr1 = reinterpret_cast<uintptr_t>(p1);
    uintptr_t addr2 = reinterpret_cast<uintptr_t>(p2);
    uintptr_t addr3 = reinterpret_cast<uintptr_t>(p3);

    EXPECT_EQ(addr1 % 4, 0u);
    EXPECT_EQ(addr2 % 4, 0u);
    EXPECT_EQ(addr3 % 4, 0u);
}

TEST_F(CComTest, Free_ReleasesMemoryForReuse)
{
    void* p1 = m_pCom->Alloc(100);
    ASSERT_NE(p1, nullptr);

    m_pCom->Free(p1);

    void* p2 = m_pCom->Alloc(100);
    EXPECT_EQ(p1, p2);
}

TEST_F(CComTest, Free_HandlesNullPointer)
{
    EXPECT_NO_FATAL_FAILURE(m_pCom->Free(nullptr));
}

// ---------------------------------------------------------------------------
// CopyAll
// ---------------------------------------------------------------------------

TEST_F(CComTest, CopyAll_CopiesEntriesFromSource)
{
    CCom source;

    CCOMTypeCast* pTypeInt = source.GetTypeCast(CCOM_TYPE_INT32);
    int valInt = 777;
    source.AddValOfType("sourceInt", 10, pTypeInt, sizeof(valInt), reinterpret_cast<const char*>(&valInt));

    CCOMTypeCast* pTypeFloat = source.GetTypeCast(CCOM_TYPE_FLOAT);
    float valFloat = 3.14f;
    source.AddValOfType("sourceFloat", 12, pTypeFloat, sizeof(valFloat), reinterpret_cast<const char*>(&valFloat));

    m_pCom->CopyAll(&source);

    ComValueInfo* pInfoInt = m_pCom->GetpVal("sourceInt", 0);
    ASSERT_NE(pInfoInt, nullptr);
    const char* pDataInt = reinterpret_cast<const char*>(pInfoInt + 1) + pInfoInt->lNameLen;
    EXPECT_EQ(*reinterpret_cast<const int*>(pDataInt), 777);

    ComValueInfo* pInfoFloat = m_pCom->GetpVal("sourceFloat", 0);
    ASSERT_NE(pInfoFloat, nullptr);
    const char* pDataFloat = reinterpret_cast<const char*>(pInfoFloat + 1) + pInfoFloat->lNameLen;
    EXPECT_FLOAT_EQ(*reinterpret_cast<const float*>(pDataFloat), 3.14f);
}

TEST_F(CComTest, CopyAll_HandlesNullSource)
{
    m_pCom->CopyAll(nullptr);
    EXPECT_EQ(m_pCom->m_ComDat.Count(), 0);
}

TEST_F(CComTest, CopyAll_EmptySourceDoesNothing)
{
    CCom source;
    CCom dst;
    dst.CopyAll(&source);
    EXPECT_EQ(dst.m_ComDat.Count(), 0);
}

// ---------------------------------------------------------------------------
// SetVal / GetVal (via CSharedCom interface with CCOMTypeTable)
// ---------------------------------------------------------------------------

TEST_F(CComTest, SetVal_Int)
{
    m_pCom->SetVal("iHealth", 100);
    EXPECT_TRUE(m_pCom->Exists("iHealth", 0));

    int val = 0;
    ASSERT_NE(m_pCom->GetVal("iHealth", &val), 0);
    EXPECT_EQ(val, 100);
}

TEST_F(CComTest, SetVal_Float)
{
    m_pCom->SetVal("fSpeed", 2.5f);
    EXPECT_TRUE(m_pCom->Exists("fSpeed", 0));

    float val = 0.0f;
    ASSERT_NE(m_pCom->GetVal("fSpeed", &val), 0);
    EXPECT_FLOAT_EQ(val, 2.5f);
}

TEST_F(CComTest, SetVal_Bool)
{
    m_pCom->SetVal("bAlive", true);
    EXPECT_TRUE(m_pCom->Exists("bAlive", 0));

    bool val = false;
    ASSERT_EQ(m_pCom->GetVal("bAlive", &val), 4);
    EXPECT_TRUE(val);
}

TEST_F(CComTest, ScalarSettersDoNotRequireTypePrefixes)
{
    m_pCom->SetVal("3dBackgroundCamExists", true);
    m_pCom->SetVal("Health", 47);
    m_pCom->SetVal("Speed", 2.5f);
    m_pCom->SetVal("Grade", 'A');

    bool cameraExists = false;
    int health = 0;
    float speed = 0.0f;
    char grade = 0;

    EXPECT_EQ(m_pCom->GetVal("3dBackgroundCamExists", &cameraExists), 4);
    EXPECT_NE(m_pCom->GetVal("Health", &health), 0);
    EXPECT_NE(m_pCom->GetVal("Speed", &speed), 0);
    EXPECT_EQ(m_pCom->GetVal("Grade", &grade), 4);
    EXPECT_TRUE(cameraExists);
    EXPECT_EQ(health, 47);
    EXPECT_FLOAT_EQ(speed, 2.5f);
    EXPECT_EQ(grade, 'A');
}

TEST_F(CComTest, SetVal_String)
{
    m_pCom->SetVal("strName", "Agent47");
    EXPECT_TRUE(m_pCom->Exists("strName", 0));

    const char* val = m_pCom->GetVal("strName");
    ASSERT_NE(val, nullptr);
    EXPECT_STREQ(val, "Agent47");
}

TEST_F(CComTest, SetVal_IntWithExplicitType)
{
    m_pCom->SetVal("iPoints", 999, CCOM_TYPE_INT32);
    int val = 0;
    ASSERT_NE(m_pCom->GetVal("iPoints", &val), 0);
    EXPECT_EQ(val, 999);
}

TEST_F(CComTest, SetVal_FloatWithExplicitType)
{
    m_pCom->SetVal("fRatio", 0.75f, CCOM_TYPE_FLOAT);
    float val = 0.0f;
    ASSERT_NE(m_pCom->GetVal("fRatio", &val), 0);
    EXPECT_FLOAT_EQ(val, 0.75f);
}

// ---------------------------------------------------------------------------
// operator[] / Get (via CComRead)
// ---------------------------------------------------------------------------

TEST_F(CComTest, OperatorBracket_ReadsInt)
{
    m_pCom->SetVal("iAmmo", 42);
    int ammo = (*m_pCom)["iAmmo"];
    EXPECT_EQ(ammo, 42);
}

TEST_F(CComTest, OperatorBracket_ReadsFloat)
{
    m_pCom->SetVal("fTime", 12.5f);
    float t = (*m_pCom)["fTime"];
    EXPECT_FLOAT_EQ(t, 12.5f);
}

TEST_F(CComTest, OperatorBracket_ReadsBool)
{
    m_pCom->SetVal("bReady", true);
    bool ready = (*m_pCom)["bReady"];
    EXPECT_TRUE(ready);
}

TEST_F(CComTest, Get_ReadsString)
{
    m_pCom->SetVal("strMsg", "hello world");
    const char* msg = m_pCom->Get("strMsg");
    EXPECT_NE(msg, nullptr);
    EXPECT_STREQ(msg, "hello world");
}

TEST_F(CComTest, OperatorBracket_MissingKeyReturnsZero)
{
    int val = (*m_pCom)["nonExistent"];
    EXPECT_EQ(val, 0);
}

// ---------------------------------------------------------------------------
// PrintStatus (smoke test)
// ---------------------------------------------------------------------------

TEST_F(CComTest, PrintStatus_EmptyCom)
{
    EXPECT_NO_FATAL_FAILURE(m_pCom->PrintStatus());
}

TEST_F(CComTest, PrintStatus_WithEntries)
{
    m_pCom->SetVal("iScore", 500);
    m_pCom->SetVal("fDelta", 0.016f);
    m_pCom->SetVal("bDebug", false);
    EXPECT_NO_FATAL_FAILURE(m_pCom->PrintStatus());
}

// ---------------------------------------------------------------------------
// Stress / Multiple entries
// ---------------------------------------------------------------------------

TEST_F(CComTest, ManyEntries)
{
    const int kCount = 20;
    for (int i = 0; i < kCount; ++i)
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "iVal_%02d", i);
        m_pCom->SetVal(buf, i * 10);
    }

    for (int i = 0; i < kCount; ++i)
    {
        char buf[32];
        snprintf(buf, sizeof(buf), "iVal_%02d", i);
        int val = (*m_pCom)[buf];
        EXPECT_EQ(val, i * 10);
    }

    EXPECT_EQ(m_pCom->m_ComDat.Count(), kCount);
}

// ---------------------------------------------------------------------------
// GetDataLen
// ---------------------------------------------------------------------------

TEST_F(CComTest, GetDataLen_ReturnsCorrectSize)
{
    m_pCom->SetVal("iData", 12345);
    EXPECT_EQ(m_pCom->GetDataLen("iData"), static_cast<int>(sizeof(int)));

    m_pCom->SetVal("fData", 1.0f);
    EXPECT_EQ(m_pCom->GetDataLen("fData"), static_cast<int>(sizeof(float)));

    m_pCom->SetVal("strData", "test");
    EXPECT_EQ(m_pCom->GetDataLen("strData"), static_cast<int>(strlen("test") + 1));

    EXPECT_EQ(m_pCom->GetDataLen("missing"), 0);
}

// ---------------------------------------------------------------------------
// GetVal raw buffer
// ---------------------------------------------------------------------------

TEST_F(CComTest, GetVal_RawBuffer)
{
    const char* name = "raw";
    int nameLen = static_cast<int>(strlen(name)) + 1;
    const char* data = "raw_bytes";
    int dataLen = static_cast<int>(strlen(data));

    CCOMTypeCast* pType = m_pCom->GetTypeCast(CCOM_TYPE_BLOCK);
    m_pCom->AddValOfType(name, nameLen, pType, dataLen, data);

    char out[64] = {};
    int read = m_pCom->GetVal(out, name, 0);
    EXPECT_EQ(read, dataLen);
    EXPECT_EQ(memcmp(out, data, dataLen), 0);
}

// ---------------------------------------------------------------------------
// SetVal raw block
// ---------------------------------------------------------------------------

TEST_F(CComTest, SetVal_RawBlock)
{
    const char* name = "block";
    const char* data = "\x01\x02\x03\x04";
    m_pCom->SetVal(name, static_cast<int>(strlen(name)) + 1, data, 4);

    char out[16] = {};
    int read = m_pCom->GetVal(out, name, 0);
    EXPECT_EQ(read, 4);
    EXPECT_EQ(memcmp(out, data, 4), 0);
}
