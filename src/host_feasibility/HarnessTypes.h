#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <sstream>
#include <new>
#include <stdint.h>

void TrackCppHeapAllocate(size_t requestedBytes) noexcept;
void TrackCppHeapFree(size_t requestedBytes) noexcept;
void TrackCppHeapAllocationFailure() noexcept;
void* AllocateCppContainerBlock(size_t requestedBytes) noexcept;
void FreeCppContainerBlock(void* pointer, size_t requestedBytes) noexcept;

template <class T>
class CppTrackingAllocator {
public:
    typedef T value_type;
    CppTrackingAllocator() noexcept {}
    template <class U> CppTrackingAllocator(const CppTrackingAllocator<U>&) noexcept {}

    T* allocate(size_t count) {
        if (count > static_cast<size_t>(-1) / sizeof(T))
            throw std::bad_array_new_length();
        const size_t bytes = count * sizeof(T);
        void* memory = AllocateCppContainerBlock(bytes);
        if (!memory) throw std::bad_alloc();
        return static_cast<T*>(memory);
    }

    void deallocate(T* pointer, size_t count) noexcept {
        FreeCppContainerBlock(pointer, count * sizeof(T));
    }

    template <class U> struct rebind { typedef CppTrackingAllocator<U> other; };
};

template <class T, class U>
bool operator==(const CppTrackingAllocator<T>&, const CppTrackingAllocator<U>&) noexcept { return true; }
template <class T, class U>
bool operator!=(const CppTrackingAllocator<T>&, const CppTrackingAllocator<U>&) noexcept { return false; }

typedef std::basic_string<char, std::char_traits<char>, CppTrackingAllocator<char> > TrackedString;
typedef std::basic_ostringstream<char, std::char_traits<char>, CppTrackingAllocator<char> > TrackedOStringStream;
template <class T> using TrackedVector = std::vector<T, CppTrackingAllocator<T> >;

enum class TestStatus { Pass, Fail, Skip, NotRun, Aborted };

struct TestResult {
    TrackedString id;
    TrackedString name;
    TestStatus status;
    TrackedString detail;
    DWORD win32_error;
    TrackedString started_utc, ended_utc;
    uint64_t elapsed_ms;
    bool timing_known;
    bool ledger_known;
    uint64_t ledger_reserved_bytes, ledger_committed_bytes, ledger_touched_bytes;
    uint64_t ledger_touched_pages, ledger_outstanding_allocations;
    TestResult() : status(TestStatus::NotRun), win32_error(ERROR_SUCCESS),
        elapsed_ms(0), timing_known(false), ledger_known(false), ledger_reserved_bytes(0), ledger_committed_bytes(0),
        ledger_touched_bytes(0), ledger_touched_pages(0),
        ledger_outstanding_allocations(0) {}
};

struct CppHeapSnapshot {
    bool known;
    uint64_t current_requested_bytes;
    uint64_t peak_requested_bytes;
    uint64_t current_allocation_count;
    uint64_t total_requested_bytes;
    uint64_t total_allocation_count;
    uint64_t allocation_failures;
    CppHeapSnapshot() : known(false), current_requested_bytes(0), peak_requested_bytes(0),
        current_allocation_count(0), total_requested_bytes(0),
        total_allocation_count(0), allocation_failures(0) {}
};

struct RunMetadata {
    TrackedString started_utc;
    TrackedString ended_utc;
    uint64_t elapsed_ms;
    bool timing_known;
    CppHeapSnapshot cpp_heap;
    RunMetadata() : elapsed_ms(0), timing_known(false) {}
};

struct ProbeData {
    DWORD os_major, os_minor, os_build, os_platform;
    WORD os_service_pack_major, os_service_pack_minor;
    SYSTEM_INFO process_info, native_info;
    BOOL wow64;
    bool wow64_known;
    MEMORYSTATUSEX memory;
    bool memory_known;
    WORD pe_machine, pe_magic, pe_characteristics;
    bool pe_valid, large_address_aware;
    TrackedString executable_path;
    uint64_t va_free, va_reserved, va_committed, largest_free;
    uint64_t region_count, free_regions, reserved_regions, committed_regions;
    bool va_complete;
    DWORD va_error;
    ProbeData();
};

const char* StatusName(TestStatus status);
void BeginTestTiming();
void FinishTestTiming(TestResult& result);
TrackedString JsonEscape(const TrackedString& value);
TrackedString UtcTimestamp();
bool CollectProbe(ProbeData& out, TrackedVector<TestResult>& results);
bool RunVirtualMemoryTests(TrackedVector<TestResult>& results);
bool RunVmApiErrorSelfTest(TrackedVector<TestResult>& results);
bool RunConcurrencyTests(TrackedVector<TestResult>& results);
bool RunAtomicTests(TrackedVector<TestResult>& results);
bool CaptureCppHeapSnapshot(CppHeapSnapshot& snapshot);
bool RunCppMetadataAccountingTest(TrackedVector<TestResult>& results);
bool RunCppScalarNewTest(TrackedVector<TestResult>& results);
bool RunReportPublicationSelfTest(TrackedString& error);
bool WriteReports(const TrackedString& directory, const ProbeData& probe,
                  const TrackedVector<TestResult>& results, const RunMetadata& run,
                  TrackedString& error);
