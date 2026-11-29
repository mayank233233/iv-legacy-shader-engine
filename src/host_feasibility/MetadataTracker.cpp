#include "HarnessTypes.h"
#include <new>
#include <exception>
#include <stdlib.h>
#include <sstream>

namespace {
const uint32_t kAllocationSignature = 0x484D4554u; // "HMET"

struct __declspec(align(8)) AllocationHeader {
    size_t requestedBytes;
    uint32_t signature;
    uint32_t reserved;
};

__declspec(align(8)) volatile LONG64 g_currentRequestedBytes = 0;
__declspec(align(8)) volatile LONG64 g_peakRequestedBytes = 0;
__declspec(align(8)) volatile LONG64 g_currentAllocationCount = 0;
__declspec(align(8)) volatile LONG64 g_totalRequestedBytes = 0;
__declspec(align(8)) volatile LONG64 g_totalAllocationCount = 0;
__declspec(align(8)) volatile LONG64 g_allocationFailures = 0;

void UpdatePeak(LONG64 current) {
    LONG64 observed = InterlockedCompareExchange64(&g_peakRequestedBytes, 0, 0);
    while (current > observed) {
        const LONG64 prior = InterlockedCompareExchange64(
            &g_peakRequestedBytes, current, observed);
        if (prior == observed) break;
        observed = prior;
    }
}

void* AllocateTracked(size_t requestedBytes) {
    if (requestedBytes > static_cast<size_t>(-1) - sizeof(AllocationHeader)) {
        InterlockedIncrement64(&g_allocationFailures);
        return NULL;
    }
    const size_t payloadBytes = requestedBytes ? requestedBytes : 1;
    AllocationHeader* header = static_cast<AllocationHeader*>(
        malloc(sizeof(AllocationHeader) + payloadBytes));
    if (!header) {
        InterlockedIncrement64(&g_allocationFailures);
        return NULL;
    }

    header->requestedBytes = requestedBytes;
    header->signature = kAllocationSignature;
    header->reserved = 0;

    const LONG64 requested = static_cast<LONG64>(requestedBytes);
    const LONG64 current = InterlockedExchangeAdd64(
        &g_currentRequestedBytes, requested) + requested;
    InterlockedIncrement64(&g_currentAllocationCount);
    InterlockedExchangeAdd64(&g_totalRequestedBytes, requested);
    InterlockedIncrement64(&g_totalAllocationCount);
    UpdatePeak(current);
    return static_cast<void*>(header + 1);
}

void FreeTracked(void* pointer) noexcept {
    if (!pointer) return;
    AllocationHeader* header = static_cast<AllocationHeader*>(pointer) - 1;
    if (header->signature != kAllocationSignature) {
        OutputDebugStringA("HostFeasibility: unexpected pointer passed to tracked C++ delete.\n");
        std::terminate();
    }
    const LONG64 requested = static_cast<LONG64>(header->requestedBytes);
    header->signature = 0;
    InterlockedExchangeAdd64(&g_currentRequestedBytes, -requested);
    InterlockedDecrement64(&g_currentAllocationCount);
    free(header);
}
}

void* __cdecl operator new(size_t size) {
    void* result = AllocateTracked(size);
    if (result) return result;
    throw std::bad_alloc();
}

void* __cdecl operator new[](size_t size) {
    void* result = AllocateTracked(size);
    if (result) return result;
    throw std::bad_alloc();
}

void* __cdecl operator new(size_t size, const std::nothrow_t&) noexcept {
    return AllocateTracked(size);
}

void* __cdecl operator new[](size_t size, const std::nothrow_t&) noexcept {
    return AllocateTracked(size);
}

void __cdecl operator delete(void* pointer) noexcept { FreeTracked(pointer); }
void __cdecl operator delete[](void* pointer) noexcept { FreeTracked(pointer); }
void __cdecl operator delete(void* pointer, size_t) noexcept { FreeTracked(pointer); }
void __cdecl operator delete[](void* pointer, size_t) noexcept { FreeTracked(pointer); }
void __cdecl operator delete(void* pointer, const std::nothrow_t&) noexcept { FreeTracked(pointer); }
void __cdecl operator delete[](void* pointer, const std::nothrow_t&) noexcept { FreeTracked(pointer); }

bool CaptureCppHeapSnapshot(CppHeapSnapshot& snapshot) {
    const LONG64 currentBytes = InterlockedCompareExchange64(&g_currentRequestedBytes, 0, 0);
    const LONG64 peakBytes = InterlockedCompareExchange64(&g_peakRequestedBytes, 0, 0);
    const LONG64 currentCount = InterlockedCompareExchange64(&g_currentAllocationCount, 0, 0);
    const LONG64 totalBytes = InterlockedCompareExchange64(&g_totalRequestedBytes, 0, 0);
    const LONG64 totalCount = InterlockedCompareExchange64(&g_totalAllocationCount, 0, 0);
    const LONG64 failures = InterlockedCompareExchange64(&g_allocationFailures, 0, 0);

    if (currentBytes < 0 || peakBytes < 0 || currentCount < 0 ||
        totalBytes < 0 || totalCount < 0 || failures < 0) {
        snapshot.known = false;
        return false;
    }

    snapshot.known = true;
    snapshot.current_requested_bytes = static_cast<uint64_t>(currentBytes);
    snapshot.peak_requested_bytes = static_cast<uint64_t>(peakBytes);
    snapshot.current_allocation_count = static_cast<uint64_t>(currentCount);
    snapshot.total_requested_bytes = static_cast<uint64_t>(totalBytes);
    snapshot.total_allocation_count = static_cast<uint64_t>(totalCount);
    snapshot.allocation_failures = static_cast<uint64_t>(failures);
    return true;
}

bool RunCppMetadataAccountingTest(std::vector<TestResult>& results) {
    BeginTestTiming();
    const size_t kTestAllocationBytes = 8192;
    CppHeapSnapshot before, afterAllocate, afterFree;
    const bool beforeKnown = CaptureCppHeapSnapshot(before);

    BYTE* block = beforeKnown ? new (std::nothrow) BYTE[kTestAllocationBytes] : NULL;
    if (block) {
        volatile BYTE* touch = block;
        touch[0] = 0x5a;
        touch[kTestAllocationBytes - 1] = 0xa5;
    }
    const bool allocationObserved = block != NULL &&
        CaptureCppHeapSnapshot(afterAllocate) &&
        afterAllocate.current_requested_bytes == before.current_requested_bytes + kTestAllocationBytes &&
        afterAllocate.current_allocation_count == before.current_allocation_count + 1 &&
        afterAllocate.total_requested_bytes == before.total_requested_bytes + kTestAllocationBytes &&
        afterAllocate.total_allocation_count == before.total_allocation_count + 1 &&
        afterAllocate.peak_requested_bytes >= afterAllocate.current_requested_bytes;

    delete[] block;
    const bool afterKnown = CaptureCppHeapSnapshot(afterFree);
    const bool cleanupRestored = beforeKnown && afterKnown &&
        afterFree.current_requested_bytes == before.current_requested_bytes &&
        afterFree.current_allocation_count == before.current_allocation_count;
    const bool totalsAdvanced = allocationObserved &&
        afterFree.total_requested_bytes == before.total_requested_bytes + kTestAllocationBytes &&
        afterFree.total_allocation_count == before.total_allocation_count + 1 &&
        afterFree.allocation_failures == before.allocation_failures;

    TestResult result;
    result.id = "MEM-03";
    result.name = "C++ heap allocation tracking self-test";
    if (!beforeKnown || !afterKnown) {
        result.status = TestStatus::Fail;
    } else if (!block && afterFree.allocation_failures > before.allocation_failures) {
        result.status = TestStatus::Skip;
    } else {
        result.status = allocationObserved && cleanupRestored && totalsAdvanced
            ? TestStatus::Pass : TestStatus::Fail;
    }

    std::ostringstream detail;
    detail << "requested_test_bytes=" << kTestAllocationBytes
           << "; allocation_observed=" << (allocationObserved ? "yes" : "no")
           << "; cleanup_restored_current_bytes_and_count=" << (cleanupRestored ? "yes" : "no")
           << "; cumulative_totals_advanced_exactly=" << (totalsAdvanced ? "yes" : "no")
           << "; before_current_bytes=" << before.current_requested_bytes
           << "; after_allocate_current_bytes=" << afterAllocate.current_requested_bytes
           << "; after_free_current_bytes=" << afterFree.current_requested_bytes
           << "; before_current_allocations=" << before.current_allocation_count
           << "; after_free_current_allocations=" << afterFree.current_allocation_count
           << "; allocation_failures=" << afterFree.allocation_failures
           << "; tracking_scope=global C++ new/new[] requested bytes; excludes malloc, HeapAlloc, VirtualAlloc, and report allocations made after the final snapshot";
    result.detail = detail.str();
    result.win32_error = result.status == TestStatus::Fail ? ERROR_INVALID_DATA : ERROR_SUCCESS;
    FinishTestTiming(result);
    results.push_back(result);
    return result.status != TestStatus::Fail;
}
