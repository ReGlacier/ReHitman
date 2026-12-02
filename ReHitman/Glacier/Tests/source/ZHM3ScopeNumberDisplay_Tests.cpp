#include <BloodMoney/Engine/ZHM3ScopeNumberDisplay.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementRaw.h>

#include <Tests/EngineFixture.h>

#include <cstring>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3ScopeNumberDisplay;

    class ScopeNumberDisplayTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 4096, 256, 256);
            auto* rootBase = ZGeomBuffer::Instance().AllocGeom("ROOT", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            EngineData().m_pRoot = Root;
            Display = static_cast<ZHM3ScopeNumberDisplay*>(Root->CreateGeom(
                "ScopeNumbers", ZHM3ScopeNumberDisplay::m_TypeId, false));
            ASSERT_NE(Display, nullptr);
            Display->m_pDigits = Digits;
            Display->m_lDigitCount = 4;
        }

        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            if (Root)
                Root->Delete();
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        void ExpectDigit(uint32_t index, int32_t digit)
        {
            EXPECT_EQ(Digits[index].uv[0], digit * 0.1f);
            EXPECT_EQ(Digits[index].uv[6], digit * 0.1f);
            EXPECT_EQ(Digits[index].uv[2], (digit + 1) * 0.1f);
            EXPECT_EQ(Digits[index].uv[4], (digit + 1) * 0.1f);
        }

        ZROOM* Root = nullptr;
        ZHM3ScopeNumberDisplay* Display = nullptr;
        SSpriteArrayElementRaw Digits[4] = {};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    class RecordingScopeDrawBuffer final : public ZDrawBuffer
    {
    public:
        int GetSizeX() const override { return 640; }
        int GetSizeY() const override { return 480; }
        float ViewAspectXY() const override { return 640.0f / 480.0f; }
        ZRenderEntry* DrawBonesArray(uint32_t, const SBonesArray*) override
        {
            ADD_FAILURE() << "Scope numbers must submit a sprite array";
            return nullptr;
        }
        ZRenderEntry* DrawSpriteArray(uint32_t prim, const SSpriteArray* sprites,
            const float* matrix, const float* position, uint8_t priority, bool local, uint32_t drawMask) override
        {
            ++Calls;
            Prim = prim;
            Sprites = sprites;
            std::memcpy(Matrix, matrix, sizeof(Matrix));
            std::memcpy(Position, position, sizeof(Position));
            Priority = priority;
            Local = local;
            DrawMask = drawMask;
            return nullptr;
        }

        uint32_t Calls = 0;
        uint32_t Prim = 0;
        const SSpriteArray* Sprites = nullptr;
        float Matrix[9] = {};
        float Position[3] = {};
        uint8_t Priority = 0;
        bool Local = true;
        uint32_t DrawMask = 1;
    };
}

TEST_F(ScopeNumberDisplayTest, RegistersPcClassAndEmptyPropertyChain)
{
    EXPECT_EQ(sizeof(ZHM3ScopeNumberDisplay), 0x5Cu);
    EXPECT_EQ(ZHM3ScopeNumberDisplay::m_TypeId, 0x100461u);
    EXPECT_NE(ZGEOM::GetFactory().Find(ZHM3ScopeNumberDisplay::m_TypeId), nullptr);
    EXPECT_EQ(&Display->GetProperties(), &ZHM3ScopeNumberDisplay::Info);
    EXPECT_EQ(ZHM3ScopeNumberDisplay::Info.First, nullptr);
    EXPECT_EQ(ZHM3ScopeNumberDisplay::Info.Super, &ZGROUP::Info);
    EXPECT_EQ(ZHM3ScopeNumberDisplay::Info.Name, nullptr);
    EXPECT_EQ(Display->GetOldClassInfo(), ZHM3ScopeNumberDisplay::m_OldClassInfo);
    uint32_t id = 0;
    uint32_t mask = 0;
    Display->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, ZHM3ScopeNumberDisplay::m_Id);
    EXPECT_EQ(mask, ZHM3ScopeNumberDisplay::m_Mask);
    EXPECT_EQ(Display->GetObjectId(), id);
}

TEST_F(ScopeNumberDisplayTest, WritesTenthsThenWholeDigitsInReverseOrder)
{
    Display->SetNumber(123.75f);
    ExpectDigit(0, 7);
    ExpectDigit(1, 3);
    ExpectDigit(2, 2);
    ExpectDigit(3, 1);
    Display->SetNumber(0.0f);
    for (uint32_t index = 0; index < 4; ++index)
        ExpectDigit(index, 0);
}

TEST_F(ScopeNumberDisplayTest, TruncatesOverflowInsteadOfClamping)
{
    Display->SetNumber(12345.5f);
    ExpectDigit(0, 5);
    ExpectDigit(1, 5);
    ExpectDigit(2, 4);
    ExpectDigit(3, 3);
}

TEST_F(ScopeNumberDisplayTest, UsesPcSinglePrecisionAtlasStep)
{
    Display->SetNumber(999.5f);
    ExpectDigit(0, 5);
    for (uint32_t index = 1; index < 4; ++index)
    {
        ExpectDigit(index, 9);
        EXPECT_NE(Digits[index].uv[0], 0.9f);
    }
}

TEST_F(ScopeNumberDisplayTest, PreservesSignedRemaindersAndOtherSpriteFields)
{
    std::memset(Digits, 0x5A, sizeof(Digits));
    SSpriteArrayElementRaw expected[4];
    std::memcpy(expected, Digits, sizeof(Digits));
    const int32_t digits[] = {-5, -2, -1, 0};
    for (uint32_t index = 0; index < 4; ++index)
    {
        expected[index].uv[0] = expected[index].uv[6] = digits[index] * 0.1f;
        expected[index].uv[2] = expected[index].uv[4] = (digits[index] + 1) * 0.1f;
    }
    Display->SetNumber(-12.5f);
    EXPECT_EQ(std::memcmp(Digits, expected, sizeof(Digits)), 0);
}

TEST_F(ScopeNumberDisplayTest, ZeroDigitsDoesNotAccessSpriteStorage)
{
    Display->m_lDigitCount = 0;
    Display->m_pDigits = nullptr;
    Display->SetNumber(42.5f);
}

TEST_F(ScopeNumberDisplayTest, SubmitsIdentityTransformAtPcPriority)
{
    uint32_t prim = 0x12345678u;
    SSpriteArray sprites = {};
    Display->m_pPrims = &prim;
    Display->m_pSpriteArray = &sprites;
    RecordingScopeDrawBuffer drawBuffer;
    EXPECT_TRUE(Display->WantDrawBufferControl());
    EXPECT_TRUE(Display->DrawBufferViewUpdate(&drawBuffer, nullptr));
    EXPECT_EQ(drawBuffer.Calls, 1u);
    EXPECT_EQ(drawBuffer.Prim, prim);
    EXPECT_EQ(drawBuffer.Sprites, &sprites);
    static_assert(sizeof(ZMat3x3) == 9 * sizeof(float));
    // PC 0x436E00 stores identity in Z/Y/X axis order, not linear X/Y/Z order.
    const float identity[] = {0, 0, 1, 0, 1, 0, 1, 0, 0};
    for (uint32_t index = 0; index < 9; ++index)
        EXPECT_EQ(drawBuffer.Matrix[index], identity[index]) << "matrix element " << index;
    for (float coordinate : drawBuffer.Position)
        EXPECT_FLOAT_EQ(coordinate, 0.0f);
    EXPECT_EQ(drawBuffer.Priority, 8);
    EXPECT_FALSE(drawBuffer.Local);
    EXPECT_EQ(drawBuffer.DrawMask, 0u);
}
