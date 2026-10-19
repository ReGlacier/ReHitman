#include <Glacier/ZSTL/ZPoolAllocRefTab.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <array>

using namespace Glacier;

namespace
{
    class ScopedPoolRegistry
    {
    public:
        ScopedPoolRegistry() : m_Count(ZPoolAllocator::s_iNumPoolAllocators)
        {
            std::copy_n(ZPoolAllocator::s_PoolAllocators, ZPoolAllocator::MAX_ALLOCATORS_NR, m_Allocators.begin());
        }

        ~ScopedPoolRegistry()
        {
            // Pool destruction clears its slot but does not reclaim the registry count.
            std::copy(m_Allocators.begin(), m_Allocators.end(), ZPoolAllocator::s_PoolAllocators);
            ZPoolAllocator::s_iNumPoolAllocators = m_Count;
        }

        ScopedPoolRegistry(const ScopedPoolRegistry&) = delete;
        ScopedPoolRegistry& operator=(const ScopedPoolRegistry&) = delete;

    private:
        decltype(ZPoolAllocator::s_iNumPoolAllocators) m_Count;
        std::array<ZPoolAllocator*, ZPoolAllocator::MAX_ALLOCATORS_NR> m_Allocators{};
    };
}

TEST(ZPoolAllocator, ConstructCreatesSingleFreeBlock)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 1024> buffer{};

    ZPoolAllocator pool(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Test", false);

    EXPECT_EQ(pool.m_iAllocated, 0u);
    EXPECT_EQ(pool.m_iHighWaterMark, 0u);
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer, reinterpret_cast<char*>(buffer.data()));
    EXPECT_EQ(pool.m_pBlockDataBegin->size, buffer.size() - sizeof(ZPoolAllocator::ZBlockHeader));
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer + pool.m_pBlockDataBegin->size, reinterpret_cast<char*>(pool.m_pBlockDataBegin));
}

TEST(ZPoolAllocator, AllocConsumesBeginningOfFreeBlock)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 1024> buffer{};
    ZPoolAllocator pool(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Test", false);

    void* p = pool.Alloc(16);

    ASSERT_NE(p, nullptr);
    EXPECT_EQ(pool.m_iAllocated, 20u); // 16 + header
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer, reinterpret_cast<char*>(buffer.data()) + 20);
    EXPECT_EQ(pool.m_pBlockDataBegin->size, buffer.size() - sizeof(ZPoolAllocator::ZBlockHeader) - 20);
}

TEST(ZPoolAllocator, AllocFreeRestoresWholePool)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 1024> buffer{};
    ZPoolAllocator pool(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Test", false);

    void* p = pool.Alloc(64);
    ASSERT_NE(p, nullptr);

    pool.Free(static_cast<char*>(p));

    EXPECT_EQ(pool.m_iAllocated, 0u);
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer, reinterpret_cast<char*>(buffer.data()));
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer + pool.m_pBlockDataBegin->size, reinterpret_cast<char*>(pool.m_pBlockDataBegin));
}

TEST(ZPoolAllocator, MultipleAllocationsAdvancePointer)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 1024> buffer{};
    ZPoolAllocator pool(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Test", false);

    void* p1 = pool.Alloc(16);
    void* p2 = pool.Alloc(32);
    void* p3 = pool.Alloc(64);

    ASSERT_NE(p1, nullptr);
    ASSERT_NE(p2, nullptr);
    ASSERT_NE(p3, nullptr);

    EXPECT_LT(p1, p2);
    EXPECT_LT(p2, p3);

    EXPECT_EQ(pool.m_iAllocated, (16 + 4) + (32 + 4) + (64 + 4));
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer + pool.m_pBlockDataBegin->size, reinterpret_cast<char*>(pool.m_pBlockDataBegin));
}

TEST(ZPoolAllocator, AllocationIsAlignedToFourBytes)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 1024> buffer{};
    ZPoolAllocator pool(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Test", false);

    auto* p1 = static_cast<char*>(pool.Alloc(1));
    auto* p2 = static_cast<char*>(pool.Alloc(2));
    auto* p3 = static_cast<char*>(pool.Alloc(3));

    ASSERT_NE(p1, nullptr);
    ASSERT_NE(p2, nullptr);
    ASSERT_NE(p3, nullptr);

    auto* h1 = reinterpret_cast<ZPoolAllocator::ZAllocHeader*>(p1) - 1;
    auto* h2 = reinterpret_cast<ZPoolAllocator::ZAllocHeader*>(p2) - 1;
    auto* h3 = reinterpret_cast<ZPoolAllocator::ZAllocHeader*>(p3) - 1;

    EXPECT_EQ(h1->size, 4u);
    EXPECT_EQ(h2->size, 4u);
    EXPECT_EQ(h3->size, 4u);
}

TEST(ZPoolAllocator, AllocTooLargeReturnsNull)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 128> buffer{};
    ZPoolAllocator pool(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Test", false);

    EXPECT_EQ(pool.Alloc(1024), nullptr);
}

TEST(ZPoolAllocator, ScopedRegistryRestoresCountAndPreservesExistingPool)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 1024> existingBuffer{};
    ZPoolAllocator existing(reinterpret_cast<char*>(existingBuffer.data()), existingBuffer.size(), "Existing", false);
    const auto count = ZPoolAllocator::s_iNumPoolAllocators;
    std::array<ZPoolAllocator*, ZPoolAllocator::MAX_ALLOCATORS_NR> allocators{};
    std::copy_n(ZPoolAllocator::s_PoolAllocators, allocators.size(), allocators.begin());

    for (size_t i = 0; i <= ZPoolAllocator::MAX_ALLOCATORS_NR; ++i)
    {
        SCOPED_TRACE(i);
        {
            ScopedPoolRegistry temporaryRegistry;
            {
                std::array<uint8_t, 1024> buffer{};
                ZPoolAllocator temporary(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Temporary", false);
                EXPECT_EQ(ZPoolAllocator::s_iNumPoolAllocators, count + 1);
                EXPECT_EQ(ZPoolAllocator::s_PoolAllocators[count], &temporary);
                EXPECT_EQ(ZPoolAllocator::s_PoolAllocators[count - 1], &existing);
            }
            EXPECT_EQ(ZPoolAllocator::s_iNumPoolAllocators, count + 1);
            EXPECT_EQ(ZPoolAllocator::s_PoolAllocators[count], nullptr);
        }
        EXPECT_EQ(ZPoolAllocator::s_iNumPoolAllocators, count);
        for (size_t slot = 0; slot < allocators.size(); ++slot)
            EXPECT_EQ(ZPoolAllocator::s_PoolAllocators[slot], allocators[slot]) << "slot " << slot;
    }

    void* allocation = existing.Alloc(16);
    ASSERT_NE(allocation, nullptr);
    existing.Free(allocation);
    EXPECT_EQ(existing.m_iAllocated, 0u);
}

TEST(ZPoolAllocator, ResetRestoresInitialState)
{
    ScopedPoolRegistry registry;
    std::array<uint8_t, 1024> buffer{};
    ZPoolAllocator pool(reinterpret_cast<char*>(buffer.data()), buffer.size(), "Test", false);

    ASSERT_NE(pool.Alloc(32), nullptr);
    ASSERT_NE(pool.Alloc(64), nullptr);

    pool.Reset(nullptr, 0, false);

    EXPECT_EQ(pool.m_iAllocated, 0u);
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer, reinterpret_cast<char*>(buffer.data()));
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer + pool.m_pBlockDataBegin->size, reinterpret_cast<char*>(pool.m_pBlockDataBegin));
}