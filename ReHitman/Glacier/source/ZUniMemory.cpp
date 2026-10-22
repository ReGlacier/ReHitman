#include <Glacier/ZUniMemory.h>
#include <Glacier/System/ZSysMem.h>
#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>


namespace
{
    // Startup allocations can outlive the creation of ZSysMem. Keep their CRT
    // ownership outside engine layouts and never inspect an unknown pointer's header.
    struct alignas(std::max_align_t) FallbackAllocation
    {
        FallbackAllocation* Next;
    };

    constexpr size_t FALLBACK_BUCKET_COUNT = 256;
    FallbackAllocation* g_fallbackAllocations[FALLBACK_BUCKET_COUNT] {};
    SRWLOCK g_fallbackLock = SRWLOCK_INIT;

    size_t FallbackBucket(void* ptr)
    {
        return (reinterpret_cast<uintptr_t>(ptr) >> 4) % FALLBACK_BUCKET_COUNT;
    }

    bool FreeFallbackAllocation(void* ptr)
    {
        AcquireSRWLockExclusive(&g_fallbackLock);
        auto** link = &g_fallbackAllocations[FallbackBucket(ptr)];
        while (*link && static_cast<void*>(*link + 1) != ptr)
            link = &(*link)->Next;

        FallbackAllocation* allocation = *link;
        if (allocation)
            *link = allocation->Next;
        ReleaseSRWLockExclusive(&g_fallbackLock);

        if (!allocation)
            return false;

        std::free(allocation);
        return true;
    }
}


void* ZUniMemory::Allocate(int bytes)
{
    return Allocate(bytes, Glacier::EAllocType::DEFAULT_MEM);
}

void* ZUniMemory::Allocate(int bytes, Glacier::EAllocType eAllocType)
{
    // In the game env the whole engine funnels through ZSysMem (there is no global
    // operator new/delete override), so prefer it whenever it is up and running.
    if (Glacier::ISysMem::Exists())
        return Glacier::ISysMem::Instance().New(eAllocType, bytes);

    // Also used before game startup, not just in tests. Preserve the CRT owner
    // even if ISysMem::Exists() changes before Free.
    if (bytes < 0)
        return nullptr;

    auto* allocation = static_cast<FallbackAllocation*>(
        std::malloc(sizeof(FallbackAllocation) + static_cast<size_t>(bytes)));
    if (!allocation)
        return nullptr;

    void* ptr = allocation + 1;
    std::memset(ptr, 0x0, bytes);

    AcquireSRWLockExclusive(&g_fallbackLock);
    auto& head = g_fallbackAllocations[FallbackBucket(ptr)];
    allocation->Next = head;
    head = allocation;
    ReleaseSRWLockExclusive(&g_fallbackLock);

    return ptr;
}

void ZUniMemory::Free(void* ptr)
{
    if (ptr == nullptr)
        return;

    if (FreeFallbackAllocation(ptr))
        return;

    if (Glacier::ISysMem::Exists())
    {
        Glacier::ISysMem::Instance().Delete(ptr);
        return;
    }

    std::free(ptr);
}
