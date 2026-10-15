#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Tests/EngineFixture.h>
#include <Glacier/ZSTL/ZOffsetAlloc.h>
#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstring>

using namespace Glacier;

namespace
{
    static_assert(sizeof(ZGeomBuffer) == 0x3C);
    static_assert(sizeof(SPackedGeomsHeader) == 0x48);
    static_assert(sizeof(SGeomResourcesHeader) == 0xC);
    static_assert(sizeof(SGeomResources) == 0x8);

}

TEST(ZGeomBuffer, ConstructorInitializesCoreBuffers)
{
    ZGeomBuffer buffer(sizeof(ZBaseGeom) * 4, 256, 256, 128);

    EXPECT_EQ(buffer.m_MaxNumberOfBaseGeoms, 4u);
    EXPECT_EQ(buffer.m_lMaxTotalNrBaseGeoms, 4u);
    ASSERT_NE(buffer.m_BaseGeomMemoryManager, nullptr);
    ASSERT_NE(buffer.m_pExtraGeomElems, nullptr);
    ASSERT_NE(buffer.m_pBaseGeomLists, nullptr);
    ASSERT_NE(buffer.m_pEventBuffer, nullptr);
    ASSERT_NE(buffer.m_pRoomListsBuffer, nullptr);
    ASSERT_NE(buffer.m_pFreeRoomLists, nullptr);
    EXPECT_FALSE(buffer.GeomCreationLocked());
}

TEST(ZGeomBuffer, AllocAndFreeRoomListUseFreeListIndices)
{
    ZGeomBuffer buffer(sizeof(ZBaseGeom) * 2, 128, 128, 128);

    ZBaseGeomRoomList* first = buffer.AllocRoomList();
    ZBaseGeomRoomList* second = buffer.AllocRoomList();

    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(buffer.GetRoomListNr(first), 1u);
    EXPECT_EQ(buffer.GetRoomListNr(second), 2u);
    EXPECT_EQ(buffer.GetRoomList(1), first);
    EXPECT_EQ(buffer.GetRoomList(2), second);
    EXPECT_EQ(buffer.m_lNrRoomLists, 2u);

    buffer.FreeRoomList(second);
    EXPECT_EQ(buffer.m_lNrRoomLists, 1u);

    ZBaseGeomRoomList* reused = buffer.AllocRoomList();
    EXPECT_EQ(reused, second);
}

TEST(ZGeomBuffer, BaseGeomRefsRoundTripAndFree)
{
    ZGeomBuffer buffer(sizeof(ZBaseGeom) * 2, 128, 128, 128);

    ZBaseGeom* base = buffer.AllocBaseGeom();
    ASSERT_NE(base, nullptr);

    ZREF ref = buffer.GeomPtrToRef(base);
    EXPECT_NE(ref, 0u);
    EXPECT_EQ(buffer.GeomRefToBasePtr(ref), base);
    EXPECT_EQ(buffer.BaseGeomBufferPtr(), buffer.m_BaseGeomMemoryManager->GetBufferPtr());

    buffer.FreeBaseGeom(base);
    EXPECT_EQ(buffer.m_BaseGeomMemoryManager->Count(), 0u);
}

TEST(ZGeomBuffer, AllocExtraGeomUsesExtraGeomBufferAndZeroesMemory)
{
    ZGeomBuffer buffer(sizeof(ZBaseGeom) * 2, 128, 128, 128);

    uint32_t freeBefore = buffer.m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal();
    ZGEOM* geom = buffer.AllocExtraGeom(sizeof(ZGEOM));

    ASSERT_NE(geom, nullptr);
    EXPECT_EQ(geom->m_baseGeom, nullptr);
    EXPECT_LT(buffer.m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal(), freeBefore);
}

TEST(ZGeomBuffer, InitResourceGeomsCopiesPackedArrays)
{
    struct PackedData
    {
        SPackedGeomsHeader Header{};
        uint32_t HeaderCount{};
        SGeomResourcesHeader Headers[2]{};
        uint32_t ResourceCount{};
        SGeomResources Resources[2]{};
    } packed;

    packed.Header.m_lGeomResourcesHeadersOffset = offsetof(PackedData, HeaderCount);
    packed.Header.m_lGeomResourcesOffset = offsetof(PackedData, ResourceCount);
    packed.HeaderCount = 2;
    packed.Headers[0] = { 1, 10, 2 };
    packed.Headers[1] = { 2, 20, 3 };
    packed.ResourceCount = 2;
    packed.Resources[0] = { 7, 11 };
    packed.Resources[1] = { 8, 12 };

    ZGeomBuffer buffer(sizeof(ZBaseGeom) * 2, 128, 128, 128);

    buffer.InitResourceGeoms(&packed.Header);

    ASSERT_NE(buffer.m_pGeomResourcesHeaders, nullptr);
    ASSERT_NE(buffer.m_pGeomResources, nullptr);
    EXPECT_EQ(buffer.m_lNrGeomResourcesHeaders, 2u);
    EXPECT_EQ(buffer.m_lNrResources, 2u);
    EXPECT_EQ(buffer.m_pGeomResourcesHeaders[1].m_lGeomResourcesStart, 20u);
    EXPECT_EQ(buffer.m_pGeomResources[1].m_lGeomType, 8u);
}

TEST(ZGeomBuffer, LockAndUnlockGeomCreation)
{
    ZGeomBuffer buffer(sizeof(ZBaseGeom) * 2, 128, 128, 128);

    buffer.LockGeomCreation();
    EXPECT_TRUE(buffer.GeomCreationLocked());

    buffer.UnlockGeomCreation();
    EXPECT_FALSE(buffer.GeomCreationLocked());
}

TEST(ZGeomBuffer, EmptyExtraPoolReturnsNull)
{
    ZGeomBuffer buffer(sizeof(ZBaseGeom) * 2, 0, 128, 128);
    EXPECT_EQ(buffer.AllocExtraGeom(sizeof(ZGEOM)), nullptr);
}

namespace
{
    class GeomAllocationTest : public Tests::EngineFixture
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
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 4, 512, 256, 256);
        }

        void TearDown() override
        {
            auto* memory = Buffer().m_BaseGeomMemoryManager;
            while (memory->Count())
            {
                auto* base = *memory->Begin();
                if (auto* geom = base->GetGeom())
                    geom->Delete();
                else
                    base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        ZGeomBuffer& Buffer() { return *EngineData().m_pGeomBuffer; }

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST_F(GeomAllocationTest, BaseExhaustionDoesNotCallFactoryAndRetrySucceeds)
{
    ZBaseGeom* first = nullptr;
    for (uint32_t i = 0; i < Buffer().m_BaseGeomMemoryManager->GetCapacity(); ++i)
    {
        auto* base = Buffer().AllocGeom("group", ZGROUP::m_TypeId, nullptr);
        ASSERT_NE(base, nullptr);
        if (!first)
            first = base;
    }
    const int freeExtra = Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal();
    EXPECT_EQ(Buffer().AllocGeom("no base", ZGROUP::m_TypeId, nullptr), nullptr);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 4u);
    EXPECT_EQ(Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal(), freeExtra);

    first->GetGeom()->Delete();
    EXPECT_NE(Buffer().AllocGeom("retry", ZGROUP::m_TypeId, nullptr), nullptr);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 4u);
}

TEST_F(GeomAllocationTest, ExtraExhaustionReleasesNewBaseAndRetrySucceeds)
{
    auto* extra = Buffer().m_pExtraGeomElems;
    const uint32_t size = extra->m_pOffsetAlloc->GetLargestFreeBlock();
    auto* reserved = Buffer().AllocExtraGeom(size);
    ASSERT_NE(reserved, nullptr);
    EXPECT_EQ(Buffer().AllocGeom("no extra", ZGROUP::m_TypeId, nullptr), nullptr);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 0u);
    EXPECT_EQ(extra->m_pOffsetAlloc->GetFreeTotal(), 0);

    extra->Remove(reserved, size);
    EXPECT_NE(Buffer().AllocGeom("retry", ZGROUP::m_TypeId, nullptr), nullptr);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 1u);
}

TEST_F(GeomAllocationTest, FailedFactoryKeepsCallerBaseAndCanRetryIt)
{
    auto* base = znew_placement<ZBaseGeom>(Buffer().AllocBaseGeom());
    base->SetName("caller-owned name");
    const ZREF ref = Buffer().GeomPtrToRef(base);
    EXPECT_EQ(Buffer().AllocGeom("unknown class", 0xFFFFFFFFu, base), nullptr);
    EXPECT_EQ(Buffer().GeomRefToBasePtr(ref), base);
    EXPECT_EQ(base->GetGeom(), nullptr);
    EXPECT_STREQ(base->Name(), "caller-owned name");
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 1u);
    EXPECT_EQ(Buffer().AllocGeom("retry", ZGROUP::m_TypeId, base), base);
}

TEST_F(GeomAllocationTest, FailedFactoryReleasesOnlyItsOwnConstructedBase)
{
    const int freeExtra = Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal();
    EXPECT_EQ(Buffer().AllocGeom("unknown class", 0xFFFFFFFFu, nullptr), nullptr);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 0u);
    EXPECT_EQ(Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal(), freeExtra);
    EXPECT_NE(Buffer().AllocGeom("retry", ZGROUP::m_TypeId, nullptr), nullptr);
}

TEST_F(GeomAllocationTest, ExtraPreflightUsesAlignedLargestBlockNotTotalFreeSpace)
{
    auto* extra = Buffer().m_pExtraGeomElems;
    auto* first = Buffer().AllocExtraGeom(128);
    auto* second = Buffer().AllocExtraGeom(128);
    auto* third = Buffer().AllocExtraGeom(128);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(third, nullptr);
    extra->Remove(first, 128);
    EXPECT_EQ(extra->m_pOffsetAlloc->GetFreeTotal(), 256);
    EXPECT_EQ(extra->m_pOffsetAlloc->GetLargestFreeBlock(), 128u);
    EXPECT_EQ(Buffer().AllocExtraGeom(129), nullptr);
    EXPECT_EQ(Buffer().AllocExtraGeom(0xFFFFFFFFu), nullptr);
    EXPECT_EQ(extra->m_pOffsetAlloc->GetFreeTotal(), 256);
    extra->Remove(second, 128);
    extra->Remove(third, 128);
    EXPECT_EQ(extra->m_pOffsetAlloc->GetFreeTotal(), 512);
}
