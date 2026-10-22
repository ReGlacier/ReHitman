#include <Tests/EngineFixture.h>

#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZEngineGeomControl.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZOMNILIGHT.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Runtime/ZGEOMCLASSINFO.h>
#include <Glacier/ZSTL/ZOffsetAlloc.h>
#include <Glacier/ZUniMemory.h>

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace
{
    using namespace Glacier;

    class GeomLifetimeTest : public Tests::EngineFixture
    {
    protected:
        struct Allocation
        {
            ZGEOM* Geom = nullptr;
            ZBaseGeom* Base = nullptr;
            ZREF Ref = 0;
            uint32_t Offset = 0;
            uint32_t Size = 0;
            uint32_t Id = 0;
        };

        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousChangeDetection = ZEngineGeomControl::GetInstance().GetChangeDetection();
            EngineFixture::SetUp();
            ZEngineGeomControl::GetInstance().SetChangeDetection(false);
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * Allocations.size(), 512, 256, 256);
        }

        void TearDown() override
        {
            auto* memory = Buffer().m_BaseGeomMemoryManager;
            // All test objects are independently owned, primitive-free and unparented.
            // Cleanup exercises the same production Delete/destructor path as the tests.
            while (memory->Count())
            {
                auto* base = *memory->Begin();
                base->GetGeom()->Delete();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEngineGeomControl::GetInstance().SetChangeDetection(PreviousChangeDetection);
        }

        ZGeomBuffer& Buffer() { return *EngineData().m_pGeomBuffer; }
        ZOffsetAlloc& ExtraAllocator() { return *Buffer().m_pExtraGeomElems->m_pOffsetAlloc; }

        template <typename T>
        ZGEOM* Create()
        {
            auto* base = Buffer().AllocGeom("lifetime test geom", T::m_TypeId, nullptr);
            if (!base)
                return nullptr;
            auto* geom = base->GetGeom();
            for (auto& allocation : Allocations)
            {
                if (!allocation.Geom)
                {
                    allocation = {geom, base, geom->GetRef(), OffsetOf(geom),
                        (geom->GetOldClassInfo()->m_lSize + 3u) & ~3u, geom->GetObjectId()};
                    return geom;
                }
            }
            ADD_FAILURE() << "Lifetime test allocation ledger exhausted";
            geom->Delete();
            return nullptr;
        }

        uint32_t OffsetOf(const ZGEOM* geom)
        {
            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(geom)
                - reinterpret_cast<uintptr_t>(Buffer().m_pExtraGeomElems->m_pStart));
        }

        static bool Overlap(uint32_t first, uint32_t firstSize, uint32_t second, uint32_t secondSize)
        {
            return static_cast<uint64_t>(first) < static_cast<uint64_t>(second) + secondSize
                && static_cast<uint64_t>(second) < static_cast<uint64_t>(first) + firstSize;
        }

        testing::AssertionResult PoolIsConsistent()
        {
            const uint32_t capacity = Buffer().m_pExtraGeomElems->GetSize();
            auto& allocator = ExtraAllocator();
            uint32_t liveCount = 0;
            uint64_t liveBytes = 0;
            for (size_t i = 0; i < Allocations.size(); ++i)
            {
                const auto& live = Allocations[i];
                if (!live.Geom)
                    continue;
                ++liveCount;
                liveBytes += live.Size;
                if (!live.Size || static_cast<uint64_t>(live.Offset) + live.Size > capacity)
                    return testing::AssertionFailure() << "Live extra range exceeds its pool";
                for (size_t j = i + 1; j < Allocations.size(); ++j)
                {
                    const auto& other = Allocations[j];
                    if (other.Geom && Overlap(live.Offset, live.Size, other.Offset, other.Size))
                        return testing::AssertionFailure() << "Simultaneously live geometry ranges overlap";
                }
                for (int j = 0; j < allocator.m_lNrLinks; ++j)
                {
                    const auto& free = allocator.m_pLinks[j];
                    if (Overlap(live.Offset, live.Size, free.m_lOffset, free.m_lSize))
                        return testing::AssertionFailure() << "A free interval covers live geometry";
                }
            }
            for (int i = 0; i < allocator.m_lNrLinks; ++i)
            {
                const auto& free = allocator.m_pLinks[i];
                if (!free.m_lSize || static_cast<uint64_t>(free.m_lOffset) + free.m_lSize > capacity)
                    return testing::AssertionFailure() << "Free interval exceeds its pool";
                for (int j = i + 1; j < allocator.m_lNrLinks; ++j)
                {
                    const auto& other = allocator.m_pLinks[j];
                    if (Overlap(free.m_lOffset, free.m_lSize, other.m_lOffset, other.m_lSize))
                        return testing::AssertionFailure() << "Free intervals overlap (duplicate free)";
                }
            }
            if (liveBytes + allocator.GetFreeTotal() != capacity)
                return testing::AssertionFailure() << "Live and free bytes do not partition the extra pool";
            if (Buffer().m_BaseGeomMemoryManager->Count() != liveCount)
                return testing::AssertionFailure() << "Base pool count disagrees with live allocations";

            // Check headers only after establishing that their recorded spans are disjoint.
            for (const auto& live : Allocations)
            {
                if (!live.Geom)
                    continue;
                if (live.Base->GetGeom() != live.Geom || live.Geom->BaseGeom() != live.Base
                    || Buffer().GeomRefToPtr(live.Ref) != live.Geom
                    || live.Geom->GetObjectId() != live.Id
                    || ((live.Geom->GetOldClassInfo()->m_lSize + 3u) & ~3u) != live.Size)
                    return testing::AssertionFailure() << "Live geometry identity/header changed";
            }
            return testing::AssertionSuccess();
        }

        testing::AssertionResult Destroy(ZGEOM*& geom)
        {
            for (auto& allocation : Allocations)
            {
                if (allocation.Geom != geom || !geom)
                    continue;
                const uint32_t size = allocation.Size;
                const ZREF ref = allocation.Ref;
                const int freeBefore = ExtraAllocator().GetFreeTotal();
                EXPECT_EQ(geom->BaseGeom()->m_lControl & 0x80000000u, 0u);
                allocation = {};
                geom->Delete();
                geom = nullptr;
                if (ExtraAllocator().GetFreeTotal() != freeBefore + static_cast<int>(size))
                    return testing::AssertionFailure() << "Delete did not return exactly " << size << " extra bytes";
                if (Buffer().GeomRefToBasePtr(ref) != nullptr)
                    return testing::AssertionFailure() << "Delete left the old base ref alive";
                return PoolIsConsistent();
            }
            return testing::AssertionFailure() << "Delete target is not a tracked live geometry";
        }

        std::array<Allocation, 16> Allocations{};

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousChangeDetection = false;
    };
}

TEST_F(GeomLifetimeTest, SmallDeletionReturnsItsExtraRangeExactlyOnce)
{
    auto* left = Create<ZSTDOBJ>();
    auto* victim = Create<ZSTDOBJ>();
    auto* right = Create<ZSTDOBJ>();
    ASSERT_NE(left, nullptr);
    ASSERT_NE(victim, nullptr);
    ASSERT_NE(right, nullptr);
    ASSERT_EQ(victim->GetOldClassInfo()->m_lSize, 0x10u);
    ASSERT_TRUE(PoolIsConsistent());

    const uint32_t victimOffset = OffsetOf(victim);
    ASSERT_TRUE(Destroy(victim));
    uint32_t matchingFreeRanges = 0;
    for (int i = 0; i < ExtraAllocator().m_lNrLinks; ++i)
    {
        const auto& free = ExtraAllocator().m_pLinks[i];
        if (free.m_lOffset == victimOffset && free.m_lSize == 0x10u)
            ++matchingFreeRanges;
    }
    EXPECT_EQ(matchingFreeRanges, 1u);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 2u);
}

TEST_F(GeomLifetimeTest, LightDeletionReturnsFullRangeWithoutFreeingBasePrefixAgain)
{
    auto* left = Create<ZSTDOBJ>();
    auto* light = Create<ZOMNILIGHT>();
    auto* right = Create<ZSTDOBJ>();
    ASSERT_NE(left, nullptr);
    ASSERT_NE(light, nullptr);
    ASSERT_NE(right, nullptr);
    ASSERT_EQ(light->GetOldClassInfo()->m_lSize, 0x20u);
    ASSERT_TRUE(PoolIsConsistent());

    const uint32_t lightOffset = OffsetOf(light);
    ASSERT_TRUE(Destroy(light));
    uint32_t matchingFreeRanges = 0;
    for (int i = 0; i < ExtraAllocator().m_lNrLinks; ++i)
    {
        const auto& free = ExtraAllocator().m_pLinks[i];
        if (free.m_lOffset == lightOffset && free.m_lSize == 0x20u)
            ++matchingFreeRanges;
    }
    EXPECT_EQ(matchingFreeRanges, 1u);
}

TEST_F(GeomLifetimeTest, RepeatedDeleteAndReallocationKeepSimultaneousLiveRangesDisjoint)
{
    std::array<ZGEOM*, 6> geoms{};
    for (auto& geom : geoms)
    {
        geom = Create<ZSTDOBJ>();
        ASSERT_NE(geom, nullptr);
        ASSERT_TRUE(PoolIsConsistent());
    }
    for (size_t cycle = 0; cycle < 32; ++cycle)
    {
        SCOPED_TRACE(cycle);
        auto& geom = geoms[cycle % geoms.size()];
        ASSERT_TRUE(Destroy(geom));
        geom = cycle % 2 == 0 ? Create<ZOMNILIGHT>() : Create<ZSTDOBJ>();
        ASSERT_NE(geom, nullptr);
        ASSERT_TRUE(PoolIsConsistent());
    }
    for (auto& geom : geoms)
        ASSERT_TRUE(Destroy(geom));
    EXPECT_EQ(ExtraAllocator().GetFreeTotal(), 512);
    EXPECT_EQ(ExtraAllocator().GetNrFreeLinks(), 1u);
}

TEST_F(GeomLifetimeTest, LargerLightReusesTwoFreedSmallRangesWithoutOverlayingLiveNeighbors)
{
    auto* left = Create<ZSTDOBJ>();
    auto* first = Create<ZSTDOBJ>();
    auto* second = Create<ZSTDOBJ>();
    auto* right = Create<ZSTDOBJ>();
    ASSERT_NE(left, nullptr);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(right, nullptr);
    ASSERT_TRUE(PoolIsConsistent());
    const uint32_t holeOffset = OffsetOf(first);
    ASSERT_EQ(OffsetOf(second), holeOffset + 0x10u);
    ASSERT_TRUE(Destroy(first));
    ASSERT_TRUE(Destroy(second));

    auto* light = Create<ZOMNILIGHT>();
    ASSERT_NE(light, nullptr);
    EXPECT_EQ(OffsetOf(light), holeOffset);
    static_cast<ZOMNILIGHT*>(light)->SetLightCon(
        ZLIGHT::ZL_EFFECTS_LIGHT | ZLIGHT::ZL_ATTRIBUTE_CHANGED, 0);
    ASSERT_TRUE(PoolIsConsistent());

    ASSERT_TRUE(Destroy(light));
    first = Create<ZSTDOBJ>();
    ASSERT_NE(first, nullptr);
    ASSERT_TRUE(PoolIsConsistent());
    second = Create<ZSTDOBJ>();
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(OffsetOf(first), holeOffset);
    EXPECT_EQ(OffsetOf(second), holeOffset + 0x10u);
    ASSERT_TRUE(PoolIsConsistent());
}
