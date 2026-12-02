#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZPICOBJ.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>


namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZPICOBJ) == 0x30);
    static_assert(sizeof(uintptr_t) == sizeof(uint32_t));

    class PixelProbe final : public ZPICOBJ
    {
    public:
        PixelProbe(const char* name, ZBaseGeom* base) : ZPICOBJ(name, base) {}

        int ReadPixel(const float* position, int* auxiliary) override
        {
            ++Calls;
            Position = position;
            Auxiliary = auxiliary;
            return 0x12345678;
        }

        unsigned Calls = 0;
        ZVector3 Position{};
        int* Auxiliary = nullptr;
    };

    class ZPICOBJTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 4, 8192, 4096, 8192);
        }

        void TearDown() override
        {
            if (Picture)
            {
                auto* base = Picture->BaseGeom();
                base->m_pParent = nullptr;
                base->m_lControl |= 0x80000000u;
                Picture->m_prtMemPic = nullptr; // These tests lend stack-backed memory pictures.
                ZUniMemory::Delete(Picture);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            if (Root)
                Root->~ZBaseGeom();
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }

        template <typename T = ZPICOBJ>
        T* MakePicture()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* picture = ZUniMemory::New<T>("native picture", base);
            Picture = picture;
            return picture;
        }

        static uint32_t Address(void* data)
        {
            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));
        }

        ZPICOBJ* Picture = nullptr;
        ZBaseGeom* Root = nullptr;

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
    };

    TEST_F(ZPICOBJTest, ConstructorForwardsBaseAndSetsPCDefaults)
    {
        auto* picture = MakePicture();
        EXPECT_EQ(picture->BaseGeom()->m_pExtraGeom, picture);
        EXPECT_STREQ(picture->BaseGeom()->Name(), "native picture");
        EXPECT_EQ(picture->m_vScale, ZVector3(1.f, 1.f, 1.f));
        EXPECT_FLOAT_EQ(picture->m_fOverrideSize.x, 0.f);
        EXPECT_FLOAT_EQ(picture->m_fOverrideSize.y, 0.f);
        EXPECT_FALSE(picture->m_bKeepInRam);
        EXPECT_TRUE(picture->m_bCreateTexture);
        EXPECT_FALSE(picture->m_bNibbleEnabled);
        EXPECT_EQ(picture->m_lNrColors, 0xFFFFFF);
        EXPECT_EQ(picture->m_prtMemPic, nullptr);
    }

    TEST_F(ZPICOBJTest, NativeReadPixelReturnsZeroWithoutTouchingArguments)
    {
        auto* picture = MakePicture();
        int auxiliary[]{123, 456};
        EXPECT_EQ(picture->ReadPixel(nullptr, auxiliary), 0);
        EXPECT_EQ(auxiliary[0], 123);
        EXPECT_EQ(auxiliary[1], 456);
        EXPECT_EQ(picture->ReadPixel(nullptr, nullptr), 0);
    }

    TEST_F(ZPICOBJTest, ReadGlobalPixelTransformsNormalizesAndDispatchesReadPixel)
    {
        auto* picture = MakePicture<PixelProbe>();
        Root = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
        auto* base = picture->BaseGeom();
        base->m_pParent = Root;
        base->m_vPos = ZVector3(10.f, 20.f, 30.f);
        base->m_vSize = ZVector3(2.f, 4.f, 8.f);
        const float world[]{11.f, 18.f, 35.f};
        int auxiliary[2]{};
        EXPECT_EQ(picture->ReadGlobalPixel(world, auxiliary), 0x12345678);
        EXPECT_EQ(picture->Calls, 1u);
        EXPECT_FLOAT_EQ(picture->Position.x, 0.75f);
        EXPECT_FLOAT_EQ(picture->Position.y, 0.25f);
        EXPECT_FLOAT_EQ(picture->Position.z, 5.f);
        EXPECT_EQ(picture->Auxiliary, auxiliary);
        EXPECT_FLOAT_EQ(world[0], 11.f);
        EXPECT_FLOAT_EQ(world[1], 18.f);
        EXPECT_FLOAT_EQ(world[2], 35.f);
        EXPECT_EQ(picture->ReadGlobalPixel(world, nullptr), 0x12345678);
        EXPECT_EQ(picture->Calls, 2u);
        EXPECT_EQ(picture->Auxiliary, nullptr);
    }

    TEST_F(ZPICOBJTest, SetDrawScaleCopiesAllThreeComponents)
    {
        auto* picture = MakePicture();
        float scale[]{2.f, -3.f, 0.5f};
        picture->SetDrawScale(scale);
        scale[0] = 99.f;
        EXPECT_EQ(picture->m_vScale, ZVector3(2.f, -3.f, 0.5f));
    }

    TEST_F(ZPICOBJTest, InterpolateColorTruncatesEachChannelWithoutClamping)
    {
        auto* picture = MakePicture();
        EXPECT_EQ(picture->InterpolateColor32(0x10203040, 0xE0C0A080, 0.f), 0x10203040u);
        EXPECT_EQ(picture->InterpolateColor32(0x10203040, 0xE0C0A080, 1.f), 0xE0C0A080u);
        EXPECT_EQ(picture->InterpolateColor32(0x10203040, 0xE0C0A080, 0.25f), 0x44484C50u);
        EXPECT_EQ(picture->InterpolateColor32(0x10203040, 0xE0C0A080, 0.5f), 0x78706860u);
        EXPECT_EQ(picture->InterpolateColor32(0x01010101, 0, 0.5f), 0u);
        EXPECT_EQ(picture->InterpolateColor32(0xFF, 0, 2.f), 0xFFFFFF01u);
    }

    TEST_F(ZPICOBJTest, ReadIndex4ReadsByteIndicesWithRowStride)
    {
        auto* picture = MakePicture();
        uint8_t pixels[]{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
        uint8_t a, b, c, d;
        picture->ReadIndex4(pixels, 1, 1, 4, &a, &b, &c, &d);
        EXPECT_EQ(a, 6);
        EXPECT_EQ(b, 7);
        EXPECT_EQ(c, 10);
        EXPECT_EQ(d, 11);
    }

    TEST_F(ZPICOBJTest, ReadIndex4UsesHighNibbleFirstAndCrossesBytesForOddX)
    {
        auto* picture = MakePicture();
        picture->m_bNibbleEnabled = true;
        uint8_t pixels[]{0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
        uint8_t a, b, c, d;
        picture->ReadIndex4(pixels, 0, 0, 4, &a, &b, &c, &d);
        EXPECT_EQ(a, 1);
        EXPECT_EQ(b, 2);
        EXPECT_EQ(c, 5);
        EXPECT_EQ(d, 6);
        picture->ReadIndex4(pixels, 1, 1, 4, &a, &b, &c, &d);
        EXPECT_EQ(a, 6);
        EXPECT_EQ(b, 7);
        EXPECT_EQ(c, 10);
        EXPECT_EQ(d, 11);
    }

    TEST_F(ZPICOBJTest, TrueColorMemoryPictureInterpolatesAndPreservesNativeLastCellAdjustment)
    {
        auto* picture = MakePicture();
        struct
        {
            int16_t Width = 2, Height = 2;
            uint32_t Pixels[4]{0x00102030, 0x40506070, 0x8090A0B0, 0xC0D0E0F0};
        } image;
        REFTAB memory(2, 0);
        memory.Add(0);
        memory.Add(Address(&image));
        picture->m_prtMemPic = &memory;
        picture->m_lNrColors = 256;
        const float middle[]{0.25f, 0.25f};
        EXPECT_EQ(static_cast<uint32_t>(picture->GetSysMemPixInterpolated(middle, 0, nullptr)), 0x60708090u);
        const float lastCell[]{0.75f, 0.75f};
        EXPECT_EQ(static_cast<uint32_t>(picture->GetSysMemPixInterpolated(lastCell, 0, nullptr)), 0x60708090u);
        const float lastCellOrigin[]{0.5f, 0.5f};
        EXPECT_EQ(static_cast<uint32_t>(picture->GetSysMemPixInterpolated(lastCellOrigin, 0, nullptr)), 0x00102030u);
        const float outside[][2]{{1.f, 0.f}, {0.f, 1.f}, {-0.5f, 0.f}, {0.f, -0.5f}};
        for (const auto& position : outside)
        {
            int auxiliary[]{123, 456};
            EXPECT_EQ(picture->GetSysMemPixInterpolated(position, 0, auxiliary), 0);
            EXPECT_EQ(auxiliary[0], 123);
            EXPECT_EQ(auxiliary[1], 456);
        }
    }

    TEST_F(ZPICOBJTest, MemoryPictureUsesMipLevelPlusOneAcrossReftabBlocks)
    {
        auto* picture = MakePicture();
        struct Image
        {
            int16_t Width = 2, Height = 2;
            uint32_t Pixels[4]{};
        } first, second;
        second.Pixels[0] = 0x12345678;
        REFTAB memory(2, 0);
        memory.Add(0);
        memory.Add(Address(&first));
        memory.Add(Address(&second));
        picture->m_prtMemPic = &memory;
        const float origin[]{0.f, 0.f};
        EXPECT_EQ(picture->GetSysMemPixInterpolated(origin, 0, nullptr), 0);
        EXPECT_EQ(picture->GetSysMemPixInterpolated(origin, 1, nullptr), 0x12345678);
    }

    TEST_F(ZPICOBJTest, IndexedMemoryPicturesUseNativePaletteAndAuxiliaryLookup)
    {
        auto* picture = MakePicture();
        uint32_t palette[76]{};
        for (unsigned i = 0; i < 76; ++i)
            palette[i] = 0x01010101u * i;
        struct
        {
            int16_t Width = 2, Height = 2;
            uint8_t Pixels[4]{0, 4, 8, 12};
        } bytes;
        struct
        {
            int16_t Width = 2, Height = 2;
            uint8_t Pixels[2]{0x04, 0x8C};
        } nibbles;
        REFTAB memory(2, 0);
        memory.Add(Address(palette));
        memory.Add(Address(&bytes));
        memory.Add(Address(&nibbles));
        picture->m_prtMemPic = &memory;
        const float middle[]{0.25f, 0.25f};
        for (int mip = 0; mip < 2; ++mip)
        {
            picture->m_bNibbleEnabled = mip != 0;
            picture->m_lNrColors = mip ? 15 : 255;
            int auxiliary[2]{};
            EXPECT_EQ(picture->GetSysMemPixInterpolated(middle, mip, auxiliary), 0x06060606);
            EXPECT_EQ(auxiliary[0], 0x06060606);
            EXPECT_EQ(auxiliary[1], 0x0D0D0D0D);
            EXPECT_EQ(picture->GetSysMemPixInterpolated(middle, mip, nullptr), 0x06060606);
        }
    }
}
