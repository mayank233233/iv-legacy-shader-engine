#include "HarnessTypes.h"
#include <new>
#include <exception>
#include <stdlib.h>
#include <sstream>

namespace {
const uint32_t kAllocationSignature = 0x484D4554u; // "HMET"

struct AllocationHeader {
    size_t requestedBytes;
    uint32_t signature;
    uint32_t reserved;
    uint32_t alignmentPadding;
};
static_assert((sizeof(AllocationHeader) % 8) == 0,
              "Allocation header must preserve x86 fundamental alignment");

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
}

void TrackCppHeapAllocate(size_t requestedBytes) noexcept {
    const LONG64 requested = static_cast<LONG64>(requestedBytes);
    const LONG64 current = InterlockedExchangeAdd64(
        &g_currentRequestedBytes, requested) + requested;
    InterlockedIncrement64(&g_currentAllocationCount);
    InterlockedExchangeAdd64(&g_totalRequestedBytes, requested);
    InterlockedIncrement64(&g_totalAllocationCount);
    UpdatePeak(current);
}

void TrackCppHeapFree(size_t requestedBytes) noexcept {
    const LONG64 requested = static_cast<LONG64>(requestedBytes);
    InterlockedExchangeAdd64(&g_currentRequestedBytes, -requested);
    InterlockedDecrement64(&g_currentAllocationCount);
}

void TrackCppHeapAllocationFailure() noexcept {
    InterlockedIncrement64(&g_allocationFailures);
}

void* AllocateCppContainerBlock(size_t requestedBytes) noexcept {
    const size_t actualBytes = requestedBytes ? requestedBytes : 1;
    void* memory = malloc(actualBytes);
    if (!memory) {
        TrackCppHeapAllocationFailure();
        return NULL;
    }
    TrackCppHeapAllocate(requestedBytes);
    return memory;
}

void FreeCppContainerBlock(void* pointer, size_t requestedBytes) noexcept {
    if (!pointer) return;
    TrackCppHeapFree(requestedBytes);
    free(pointer);
}

namespace {
void* AllocateTracked(size_t requestedBytes) {
    if (requestedBytes > static_cast<size_t>(-1) - sizeof(AllocationHeader)) {
        TrackCppHeapAllocationFailure();
        return NULL;
    }
    const size_t payloadBytes = requestedBytes ? requestedBytes : 1;
    AllocationHeader* header = static_cast<AllocationHeader*>(
        malloc(sizeof(AllocationHeader) + payloadBytes));
    if (!header) {
        TrackCppHeapAllocationFailure();
        return NULL;
    }

    header->requestedBytes = requestedBytes;
    header->signature = kAllocationSignature;
    header->reserved = 0;
    header->alignmentPadding = 0;
    TrackCppHeapAllocate(requestedBytes);
    return static_cast<void*>(header + 1);
}

void FreeTracked(void* pointer) noexcept {
    if (!pointer) return;
    AllocationHeader* header = static_cast<AllocationHeader*>(pointer) - 1;
    if (header->signature != kAllocationSignature) {
        OutputDebugStringA("HostFeasibility: unexpected pointer passed to tracked C++ delete.\n");
        std::terminate();
    }
    const size_t requested = header->requestedBytes;
    header->signature = 0;
    TrackCppHeapFree(requested);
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

bool RunCppScalarNewTest(TrackedVector<TestResult>& results) {
    BeginTestTiming();
    CppHeapSnapshot before, afterAllocate, afterFree;
    const bool beforeKnown = CaptureCppHeapSnapshot(before);
    uint64_t* value = NULL;
    bool allocationAttempted = false;
    try {
        if (beforeKnown) {
            allocationAttempted = true;
            value = new uint64_t(0x0123456789ABCDEFull);
        }
    } catch (const std::bad_alloc&) {
        allocationAttempted = true;
    }

    const bool aligned = value != NULL &&
        (reinterpret_cast<uintptr_t>(value) % __alignof(uint64_t)) == 0;
    const bool allocationObserved = value != NULL &&
        CaptureCppHeapSnapshot(afterAllocate) &&
        afterAllocate.current_requested_bytes == before.current_requested_bytes + sizeof(uint64_t) &&
        afterAllocate.current_allocation_count == before.current_allocation_count + 1 &&
        afterAllocate.total_requested_bytes == before.total_requested_bytes + sizeof(uint64_t) &&
        afterAllocate.total_allocation_count == before.total_allocation_count + 1;
    if (value) {
        volatile uint64_t readback = *value;
        (void)readback;
    }
    delete value;
    const bool afterKnown = CaptureCppHeapSnapshot(afterFree);
    const bool cleanupRestored = beforeKnown && afterKnown &&
        afterFree.current_requested_bytes == before.current_requested_bytes &&
        afterFree.current_allocation_count == before.current_allocation_count;
    const bool totalsExact = allocationObserved &&
        afterFree.total_requested_bytes == before.total_requested_bytes + sizeof(uint64_t) &&
        afterFree.total_allocation_count == before.total_allocation_count + 1 &&
        afterFree.allocation_failures == before.allocation_failures;

    TestResult result;
    result.id = "MEM-04";
    result.name = "Throwing scalar new and fundamental alignment";
    if (!beforeKnown || !afterKnown) {
        result.status = TestStatus::Fail;
    } else if (!value && afterFree.allocation_failures > before.allocation_failures) {
        result.status = TestStatus::Skip;
    } else {
        result.status = allocationAttempted && allocationObserved &&
                        aligned && cleanupRestored && totalsExact
            ? TestStatus::Pass : TestStatus::Fail;
    }

    TrackedOStringStream detail;
    detail << "requested_bytes=" << sizeof(uint64_t)
           << "; allocation_attempted=" << (allocationAttempted ? "yes" : "no")
           << "; allocation_observed=" << (allocationObserved ? "yes" : "no")
           << "; pointer_aligned_to_8_bytes=" << (aligned ? "yes" : "no")
           << "; cleanup_restored=" << (cleanupRestored ? "yes" : "no")
           << "; cumulative_totals_advanced_exactly=" << (totalsExact ? "yes" : "no")
           << "; before_current_bytes=" << before.current_requested_bytes
           << "; after_allocate_current_bytes=" << afterAllocate.current_requested_bytes
           << "; after_free_current_bytes=" << afterFree.current_requested_bytes
           << "; before_current_allocations=" << before.current_allocation_count
           << "; after_free_current_allocations=" << afterFree.current_allocation_count
           << "; allocation_failures=" << afterFree.allocation_failures
           << "; tracking_path=global throwing operator new(size_t)";
    result.detail = detail.str();
    result.win32_error = result.status == TestStatus::Fail ? ERROR_INVALID_DATA : ERROR_SUCCESS;
    FinishTestTiming(result);
    results.push_back(result);
    return result.status != TestStatus::Fail;
}

bool RunCppMetadataAccountingTest(TrackedVector<TestResult>& results) {
    BeginTestTiming();
    const size_t kArrayBytes = 8192;
    const size_t kVectorElements = 4096;
    const size_t kStringCharacters = 4096;
    char streamPayload[4096];
    memset(streamPayload, 'S', sizeof(streamPayload));

    CppHeapSnapshot before, afterArrayAllocate, afterArrayFree;
    CppHeapSnapshot beforeVector, afterVectorAllocate, afterVectorFree;
    CppHeapSnapshot beforeString, afterStringAllocate, afterStringFree;
    CppHeapSnapshot beforeStream, afterStreamAllocate, afterStreamFree;
    const bool beforeKnown = CaptureCppHeapSnapshot(before);

    BYTE* block = beforeKnown ? new (std::nothrow) BYTE[kArrayBytes] : NULL;
    if (block) {
        volatile BYTE* touch = block;
        touch[0] = 0x5a;
        touch[kArrayBytes - 1] = 0xa5;
    }
    const bool arrayObserved = block != NULL &&
        CaptureCppHeapSnapshot(afterArrayAllocate) &&
        afterArrayAllocate.current_requested_bytes == before.current_requested_bytes + kArrayBytes &&
        afterArrayAllocate.current_allocation_count == before.current_allocation_count + 1 &&
        afterArrayAllocate.total_requested_bytes == before.total_requested_bytes + kArrayBytes &&
        afterArrayAllocate.total_allocation_count == before.total_allocation_count + 1 &&
        afterArrayAllocate.peak_requested_bytes >= afterArrayAllocate.current_requested_bytes;
    delete[] block;
    const bool arrayFreeKnown = CaptureCppHeapSnapshot(afterArrayFree);
    const bool arrayCleanupRestored = beforeKnown && arrayFreeKnown &&
        afterArrayFree.current_requested_bytes == before.current_requested_bytes &&
        afterArrayFree.current_allocation_count == before.current_allocation_count;

    const bool vectorBeforeKnown = CaptureCppHeapSnapshot(beforeVector);
    uint64_t vectorCapacityBytes = 0;
    bool vectorObserved = false;
    bool vectorAttempted = false;
    try {
        TrackedVector<BYTE> storage;
        if (vectorBeforeKnown) {
            vectorAttempted = true;
            storage.reserve(kVectorElements);
            storage.resize(kVectorElements);
            if (!storage.empty()) {
                storage[0] = 0x3c;
                storage[storage.size() - 1] = 0xc3;
            }
            vectorCapacityBytes = static_cast<uint64_t>(storage.capacity()) * sizeof(BYTE);
            vectorObserved = CaptureCppHeapSnapshot(afterVectorAllocate) &&
                vectorCapacityBytes >= kVectorElements &&
                afterVectorAllocate.current_requested_bytes ==
                    beforeVector.current_requested_bytes + vectorCapacityBytes &&
                afterVectorAllocate.current_allocation_count ==
                    beforeVector.current_allocation_count + 1 &&
                afterVectorAllocate.total_requested_bytes ==
                    beforeVector.total_requested_bytes + vectorCapacityBytes &&
                afterVectorAllocate.total_allocation_count ==
                    beforeVector.total_allocation_count + 1 &&
                afterVectorAllocate.peak_requested_bytes >= afterVectorAllocate.current_requested_bytes;
        }
    } catch (const std::bad_alloc&) {
        vectorAttempted = true;
    }
    const bool vectorFreeKnown = CaptureCppHeapSnapshot(afterVectorFree);
    const bool vectorCleanupRestored = vectorBeforeKnown && vectorFreeKnown &&
        afterVectorFree.current_requested_bytes == beforeVector.current_requested_bytes &&
        afterVectorFree.current_allocation_count == beforeVector.current_allocation_count;

    const bool stringBeforeKnown = CaptureCppHeapSnapshot(beforeString);
    uint64_t stringAllocationBytes = 0;
    bool stringObserved = false;
    bool stringAttempted = false;
    try {
        TrackedString value;
        if (stringBeforeKnown) {
            stringAttempted = true;
            value.assign(kStringCharacters, 'T');
            stringAllocationBytes = static_cast<uint64_t>(value.capacity()) + 1;
            stringObserved = CaptureCppHeapSnapshot(afterStringAllocate) &&
                stringAllocationBytes >= kStringCharacters &&
                afterStringAllocate.current_requested_bytes ==
                    beforeString.current_requested_bytes + stringAllocationBytes &&
                afterStringAllocate.current_allocation_count ==
                    beforeString.current_allocation_count + 1 &&
                afterStringAllocate.total_requested_bytes ==
                    beforeString.total_requested_bytes + stringAllocationBytes &&
                afterStringAllocate.total_allocation_count ==
                    beforeString.total_allocation_count + 1;
        }
    } catch (const std::bad_alloc&) {
        stringAttempted = true;
    }
    const bool stringFreeKnown = CaptureCppHeapSnapshot(afterStringFree);
    const bool stringCleanupRestored = stringBeforeKnown && stringFreeKnown &&
        afterStringFree.current_requested_bytes == beforeString.current_requested_bytes &&
        afterStringFree.current_allocation_count == beforeString.current_allocation_count;

    const bool streamBeforeKnown = CaptureCppHeapSnapshot(beforeStream);
    bool streamAttempted = false;
    bool streamObserved = false;
    uint64_t streamAllocationBytes = 0;
    uint64_t streamAllocationCount = 0;
    try {
        if (streamBeforeKnown) {
            streamAttempted = true;
            TrackedOStringStream stream;
            stream.write(streamPayload, sizeof(streamPayload));
            stream << "!"; // Force the stream's formatted-output path as well.
            streamObserved = CaptureCppHeapSnapshot(afterStreamAllocate) &&
                afterStreamAllocate.current_requested_bytes > beforeStream.current_requested_bytes &&
                afterStreamAllocate.current_allocation_count > beforeStream.current_allocation_count &&
                afterStreamAllocate.peak_requested_bytes >= afterStreamAllocate.current_requested_bytes;
            if (streamObserved) {
                streamAllocationBytes = afterStreamAllocate.total_requested_bytes -
                                         beforeStream.total_requested_bytes;
                streamAllocationCount = afterStreamAllocate.total_allocation_count -
                                        beforeStream.total_allocation_count;
            }
        }
    } catch (const std::bad_alloc&) {
        streamAttempted = true;
    }
    const bool streamFreeKnown = CaptureCppHeapSnapshot(afterStreamFree);
    const bool streamCleanupRestored = streamBeforeKnown && streamFreeKnown &&
        afterStreamFree.current_requested_bytes == beforeStream.current_requested_bytes &&
        afterStreamFree.current_allocation_count == beforeStream.current_allocation_count;

    const bool cumulativeTotalsExact = arrayObserved && vectorObserved && stringObserved &&
        streamObserved && streamAllocationBytes > 0 && streamAllocationCount > 0 &&
        afterArrayFree.total_requested_bytes == before.total_requested_bytes + kArrayBytes &&
        afterArrayFree.total_allocation_count == before.total_allocation_count + 1 &&
        afterVectorFree.total_requested_bytes ==
            afterArrayFree.total_requested_bytes + vectorCapacityBytes &&
        afterVectorFree.total_allocation_count == afterArrayFree.total_allocation_count + 1 &&
        afterStringFree.total_requested_bytes ==
            afterVectorFree.total_requested_bytes + stringAllocationBytes &&
        afterStringFree.total_allocation_count == afterVectorFree.total_allocation_count + 1 &&
        afterStreamFree.total_requested_bytes ==
            afterStringFree.total_requested_bytes + streamAllocationBytes &&
        afterStreamFree.total_allocation_count ==
            afterStringFree.total_allocation_count + streamAllocationCount &&
        afterStreamFree.allocation_failures == before.allocation_failures;

    TestResult result;
    result.id = "MEM-03";
    result.name = "C++ heap and STL allocation tracking self-test";
    const bool snapshotsKnown = beforeKnown && arrayFreeKnown && vectorBeforeKnown &&
        vectorFreeKnown && stringBeforeKnown && stringFreeKnown &&
        streamBeforeKnown && streamFreeKnown;
    const bool anyAllocationFailed =
        afterStreamFree.allocation_failures > before.allocation_failures;
    if (!snapshotsKnown) {
        result.status = TestStatus::Fail;
    } else if (anyAllocationFailed &&
               (!block || !vectorObserved || !stringObserved || !streamObserved)) {
        result.status = TestStatus::Skip;
    } else {
        result.status = arrayObserved && arrayCleanupRestored && vectorObserved &&
                        vectorCleanupRestored && stringObserved && stringCleanupRestored &&
                        streamObserved && streamCleanupRestored && cumulativeTotalsExact
            ? TestStatus::Pass : TestStatus::Fail;
    }

    TrackedOStringStream detail;
    detail << "array_new_bytes=" << kArrayBytes
           << "; array_allocation_observed=" << (arrayObserved ? "yes" : "no")
           << "; array_cleanup_restored=" << (arrayCleanupRestored ? "yes" : "no")
           << "; vector_elements=" << kVectorElements
           << "; vector_allocation_attempted=" << (vectorAttempted ? "yes" : "no")
           << "; vector_capacity_bytes=" << vectorCapacityBytes
           << "; vector_allocation_observed=" << (vectorObserved ? "yes" : "no")
           << "; vector_cleanup_restored=" << (vectorCleanupRestored ? "yes" : "no")
           << "; string_characters=" << kStringCharacters
           << "; string_allocation_attempted=" << (stringAttempted ? "yes" : "no")
           << "; string_allocator_bytes=" << stringAllocationBytes
           << "; string_allocation_observed=" << (stringObserved ? "yes" : "no")
           << "; string_cleanup_restored=" << (stringCleanupRestored ? "yes" : "no")
           << "; stream_allocation_attempted=" << (streamAttempted ? "yes" : "no")
           << "; stream_allocator_bytes=" << streamAllocationBytes
           << "; stream_allocation_count=" << streamAllocationCount
           << "; stream_allocation_observed=" << (streamObserved ? "yes" : "no")
           << "; stream_cleanup_restored=" << (streamCleanupRestored ? "yes" : "no")
           << "; cumulative_totals_advanced_exactly=" << (cumulativeTotalsExact ? "yes" : "no")
           << "; before_current_bytes=" << before.current_requested_bytes
           << "; after_array_free_current_bytes=" << afterArrayFree.current_requested_bytes
           << "; after_vector_free_current_bytes=" << afterVectorFree.current_requested_bytes
           << "; after_string_free_current_bytes=" << afterStringFree.current_requested_bytes
           << "; after_stream_free_current_bytes=" << afterStreamFree.current_requested_bytes
           << "; before_current_allocations=" << before.current_allocation_count
           << "; after_stream_free_current_allocations=" << afterStreamFree.current_allocation_count
           << "; allocation_failures=" << afterStreamFree.allocation_failures
           << "; tracking_scope=global C++ new/new[] plus CppTrackingAllocator used by harness vector/string/stream types; excludes raw malloc, HeapAlloc, VirtualAlloc, and report file buffers";
    result.detail = detail.str();
    result.win32_error = result.status == TestStatus::Fail ? ERROR_INVALID_DATA : ERROR_SUCCESS;
    FinishTestTiming(result);
    results.push_back(result);
    return result.status != TestStatus::Fail;
}
