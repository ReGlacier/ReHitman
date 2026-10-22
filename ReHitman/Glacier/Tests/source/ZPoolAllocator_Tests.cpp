#include <Glacier/ZSTL/ZPoolAllocRefTab.h>
#include <Glacier/ZSTL/ZPoolAllocLinkSortRefTab.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <array>
#include <cstring>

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

    class ItemTablePoolWorkload
    {
        ScopedPoolRegistry Registry;
        alignas(4) std::array<char, 0x18000> Storage{};

    public:
        ItemTablePoolWorkload() : Pool(Storage.data(), Storage.size(), "Item table capacity", false) {}

        ~ItemTablePoolWorkload()
        {
            for (size_t item = 0; item < 226; ++item)
                ReleaseItem(item);
        }

        void AllocateItem(size_t item)
        {
            for (size_t i = item * 2; i < item * 2 + 2; ++i)
            {
                Sorted[i] = Pool.Alloc<ZPoolAllocLinkSortRefTab>(&Pool, 8, 0);
                Plain[i] = Pool.Alloc<ZPoolAllocRefTab>(&Pool, 8, 0);
            }
        }

        void ReleaseItem(size_t item)
        {
            for (size_t i = item * 2; i < item * 2 + 2; ++i)
            {
                Release(Sorted[i]);
                Release(Plain[i]);
            }
        }

        template <typename T>
        void Release(T*& table)
        {
            if (!table)
                return;
            table->Clear();
            table->~T();
            Pool.Free(table);
            table = nullptr;
        }

        ZPoolAllocator Pool;
        std::array<ZPoolAllocLinkSortRefTab*, 452> Sorted{};
        std::array<ZPoolAllocRefTab*, 452> Plain{};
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

TEST(ZPoolAllocator, CanAllocateItemSequenceDoesNotMutateNativeBufferAccountingOrRegistry)
{
    ScopedPoolRegistry registry;
    alignas(4) char storage[256]{};
    ZPoolAllocator pool(storage, sizeof(storage), "Admission", false);
    void* live = pool.Alloc(16);
    ASSERT_NE(live, nullptr);
    std::memset(live, 0x5A, 16);
    char snapshot[sizeof(storage)];
    std::memcpy(snapshot, storage, sizeof(storage));
    const unsigned int sizes[] = {sizeof(ZPoolAllocLinkSortRefTab), sizeof(ZPoolAllocLinkSortRefTab),
        sizeof(ZPoolAllocRefTab), sizeof(ZPoolAllocRefTab)};
    const unsigned int allocated = pool.m_iAllocated;
    const unsigned int highWater = pool.m_iHighWaterMark;
    const auto* headers = pool.m_pBlockDataBegin;
    const auto count = ZPoolAllocator::s_iNumPoolAllocators;
    const auto* registered = ZPoolAllocator::s_PoolAllocators[count - 1];
    EXPECT_TRUE(pool.CanAllocate(sizes, 4));
    EXPECT_TRUE(pool.CanAllocate(nullptr, 0));
    EXPECT_FALSE(pool.CanAllocate(nullptr, 1));
    const unsigned int overflow[] = {0xFFFFFFFFu};
    EXPECT_FALSE(pool.CanAllocate(overflow, 1));
    EXPECT_EQ(std::memcmp(snapshot, storage, sizeof(storage)), 0);
    EXPECT_EQ(pool.m_iAllocated, allocated);
    EXPECT_EQ(pool.m_iHighWaterMark, highWater);
    EXPECT_EQ(pool.m_pBlockDataBegin, headers);
    EXPECT_EQ(ZPoolAllocator::s_iNumPoolAllocators, count);
    EXPECT_EQ(ZPoolAllocator::s_PoolAllocators[count - 1], registered);

    void* objects[4]{};
    for (size_t i = 0; i < 4; ++i)
    {
        objects[i] = pool.Alloc(sizes[i]);
        ASSERT_NE(objects[i], nullptr);
    }
    for (size_t i = 4; i > 0; --i)
        pool.Free(objects[i - 1]);
    EXPECT_EQ(pool.m_iAllocated, allocated);
    pool.Free(live);
    EXPECT_EQ(pool.m_iAllocated, 0u);
}

TEST(ZPoolAllocator, CanAllocateRejectsFragmentedItemSequenceDespiteEnoughTotalFreeBytes)
{
    ScopedPoolRegistry registry;
    alignas(4) char storage[768]{};
    ZPoolAllocator pool(storage, sizeof(storage), "Fragmented admission", false);
    void* slots[10]{};
    for (auto& slot : slots)
    {
        slot = pool.Alloc(32);
        ASSERT_NE(slot, nullptr);
    }
    void* tail = pool.Alloc(pool.m_pBlockDataBegin->size - 48u - sizeof(ZPoolAllocator::ZAllocHeader));
    ASSERT_NE(tail, nullptr);
    for (size_t i = 0; i < 10; i += 2)
    {
        pool.Free(slots[i]);
        slots[i] = nullptr;
    }
    unsigned int freeBytes = 0;
    unsigned int largest = 0;
    const auto* end = reinterpret_cast<const ZPoolAllocator::ZBlockHeader*>(storage + sizeof(storage));
    for (auto* block = pool.m_pBlockDataBegin; block < end; ++block)
    {
        freeBytes += block->size;
        if (block->size > largest)
            largest = block->size;
    }
    ASSERT_GT(freeBytes, 176u);
    ASSERT_LT(largest, 52u);
    char snapshot[sizeof(storage)];
    std::memcpy(snapshot, storage, sizeof(storage));
    const unsigned int sizes[] = {sizeof(ZPoolAllocLinkSortRefTab), sizeof(ZPoolAllocLinkSortRefTab),
        sizeof(ZPoolAllocRefTab), sizeof(ZPoolAllocRefTab)};
    EXPECT_FALSE(pool.CanAllocate(sizes, 4));
    EXPECT_EQ(std::memcmp(snapshot, storage, sizeof(storage)), 0);
    for (size_t i = 10; i > 0; --i)
        if (slots[i - 1])
            pool.Free(slots[i - 1]);
    pool.Free(tail);
    EXPECT_EQ(pool.m_iAllocated, 0u);
}

TEST(ZPoolAllocator, CanAllocateMatchesExactFitHeaderCompactionAndOrderedReuse)
{
    ScopedPoolRegistry registry;
    alignas(4) char storage[512]{};
    ZPoolAllocator pool(storage, sizeof(storage), "Compacting admission", false);
    void* small = pool.Alloc(32);
    void* firstGuard = pool.Alloc(16);
    void* large = pool.Alloc(48);
    void* secondGuard = pool.Alloc(16);
    ASSERT_NE(small, nullptr);
    ASSERT_NE(firstGuard, nullptr);
    ASSERT_NE(large, nullptr);
    ASSERT_NE(secondGuard, nullptr);
    void* tail = pool.Alloc(pool.m_pBlockDataBegin->size - 48u - sizeof(ZPoolAllocator::ZAllocHeader));
    ASSERT_NE(tail, nullptr);
    pool.Free(small);
    pool.Free(large);
    char snapshot[sizeof(storage)];
    std::memcpy(snapshot, storage, sizeof(storage));
    const unsigned int sizes[] = {48, 32};
    EXPECT_TRUE(pool.CanAllocate(sizes, 2));
    EXPECT_EQ(std::memcmp(snapshot, storage, sizeof(storage)), 0);
    void* reusedLarge = pool.Alloc(sizes[0]);
    void* reusedSmall = pool.Alloc(sizes[1]);
    ASSERT_EQ(reusedLarge, large);
    ASSERT_EQ(reusedSmall, small);
    pool.Free(reusedSmall);
    pool.Free(reusedLarge);
    pool.Free(secondGuard);
    pool.Free(firstGuard);
    pool.Free(tail);
    EXPECT_EQ(pool.m_iAllocated, 0u);
}

TEST(ZPoolAllocator, ExhaustionReturnsNullWithoutMutatingStateAndFreeAllowsRetry)
{
    ScopedPoolRegistry registry;
    alignas(4) std::array<char, 128> storage{};
    ZPoolAllocator pool(storage.data(), storage.size(), "Exact capacity", false);
    // PC reserves eight bytes for the terminal free-block header and four per allocation.
    void* allocation = pool.Alloc(116);
    ASSERT_NE(allocation, nullptr);
    EXPECT_EQ(allocation, storage.data() + 4);
    ASSERT_EQ(pool.m_iAllocated, 120u);
    ASSERT_EQ(pool.m_pBlockDataBegin->size, 0u);
    const auto* headers = pool.m_pBlockDataBegin;
    const auto terminal = *headers;

    EXPECT_EQ(pool.Alloc(48), nullptr);
    EXPECT_EQ(pool.m_iAllocated, 120u);
    EXPECT_EQ(pool.m_iHighWaterMark, 120u);
    EXPECT_EQ(pool.m_pBlockDataBegin, headers);
    EXPECT_EQ(headers->pointer, terminal.pointer);
    EXPECT_EQ(headers->size, terminal.size);

    pool.Free(allocation);
    EXPECT_EQ(pool.m_iAllocated, 0u);
    void* retry = pool.Alloc(48);
    ASSERT_NE(retry, nullptr);
    EXPECT_EQ(retry, storage.data() + 4);
    pool.Free(retry);
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer, storage.data());
    EXPECT_EQ(pool.m_pBlockDataBegin->size, storage.size() - sizeof(ZPoolAllocator::ZBlockHeader));
}

TEST(ZPoolAllocator, PcItemTableWorkloadExhaustsOriginalCapacityAndRecoversAfterRelease)
{
    ItemTablePoolWorkload workload;
    auto& pool = workload.Pool;
    ASSERT_EQ(sizeof(ZPoolAllocLinkSortRefTab), 0x30u);
    ASSERT_EQ(sizeof(ZPoolAllocRefTab), 0x20u);
    EXPECT_EQ(pool.m_iSize, 0x18000u);
    for (size_t item = 0; item < 226; ++item)
        workload.AllocateItem(item);

    // PID27252: 172 sorted blocks retain deleted records and their pool-backed free stacks.
    for (size_t i = 0; i < 172; ++i)
    {
        auto* table = workload.Sorted[i];
        const uint32_t entries = i < 165 ? 2u : 4u;
        for (uint32_t ref = 1; ref <= entries; ++ref)
            table->AddSort(ref, static_cast<float>(ref), 0);
        while (table->Count())
            table->DelRefPtr(table->GetRefPtrNr(0));
        ASSERT_NE(table->FreeStack, nullptr);
        EXPECT_EQ(table->FreeStack->Count(), entries);
        EXPECT_EQ(table->Count(), 0);
    }
    // The other 344 data blocks belong to the two plain state tables of live items.
    for (size_t i = 0; i < 344; ++i)
    {
        workload.Plain[i]->Add(static_cast<uint32_t>(i + 1));
        if (i >= 330)
            workload.Plain[i]->Add(static_cast<uint32_t>(i + 1000));
    }

    // 452*52 + 624*36 + 516*52 + 172*148: payloads plus four-byte allocation headers.
    ASSERT_EQ(pool.m_iAllocated, 0x17FD0u);
    EXPECT_EQ(pool.m_iHighWaterMark, 0x17FD0u);
    const auto* headers = pool.m_pBlockDataBegin;
    const auto terminal = *headers;
    // With no preceding fragmentation this workload has one eight-byte free-block header,
    // rather than the dump's two headers; neither 40 nor 32 free bytes can satisfy 48+4.
    ASSERT_EQ(headers->size, 40u);
    EXPECT_EQ(pool.Alloc(static_cast<unsigned int>(sizeof(ZPoolAllocLinkSortRefTab))), nullptr);
    EXPECT_EQ(pool.m_iAllocated, 0x17FD0u);
    EXPECT_EQ(pool.m_iHighWaterMark, 0x17FD0u);
    EXPECT_EQ(pool.m_pBlockDataBegin, headers);
    EXPECT_EQ(headers->size, terminal.size);
    EXPECT_EQ(headers->pointer, terminal.pointer);

    // Release one empty item's four table objects, not any other live item's records.
    workload.ReleaseItem(225);
    EXPECT_EQ(pool.m_iAllocated, 0x17FD0u - 176u);
    workload.AllocateItem(225);
    EXPECT_EQ(pool.m_iAllocated, 0x17FD0u);
    const auto* endHeaders = reinterpret_cast<const ZPoolAllocator::ZBlockHeader*>(
        pool.m_pBuffer + pool.m_iSize);
    EXPECT_EQ(endHeaders - pool.m_pBlockDataBegin, 2);
    EXPECT_EQ(pool.m_pBlockDataBegin->size, 32u);
    EXPECT_EQ((endHeaders - 1)->size, 0u);
    EXPECT_EQ(pool.Alloc(static_cast<unsigned int>(sizeof(ZPoolAllocLinkSortRefTab))), nullptr);
    EXPECT_EQ(*workload.Plain[0]->GetRefPtrNr(0), 1u);
    EXPECT_EQ(workload.Sorted[0]->FreeStack->Count(), 2);

    for (size_t item = 0; item < 226; ++item)
        workload.ReleaseItem(item);
    EXPECT_EQ(pool.m_iAllocated, 0u);
    EXPECT_EQ(pool.m_iHighWaterMark, 0x17FD0u);
    EXPECT_EQ(pool.m_pBlockDataBegin->size, pool.m_iSize - sizeof(ZPoolAllocator::ZBlockHeader));
    EXPECT_EQ(pool.m_pBlockDataBegin->pointer + pool.m_pBlockDataBegin->size,
        reinterpret_cast<char*>(pool.m_pBlockDataBegin));
}