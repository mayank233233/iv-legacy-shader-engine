#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <stdint.h>

enum class TestStatus { Pass, Fail, Skip, NotRun, Aborted };

struct TestResult {
    std::string id;
    std::string name;
    TestStatus status;
    std::string detail;
    DWORD win32_error;
    std::string started_utc, ended_utc;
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
    std::string started_utc;
    std::string ended_utc;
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
    std::string executable_path;
    uint64_t va_free, va_reserved, va_committed, largest_free;
    uint64_t region_count, free_regions, reserved_regions, committed_regions;
    bool va_complete;
    DWORD va_error;
    ProbeData();
};

const char* StatusName(TestStatus status);
void BeginTestTiming();
void FinishTestTiming(TestResult& result);
std::string JsonEscape(const std::string& value);
std::string UtcTimestamp();
bool CollectProbe(ProbeData& out, std::vector<TestResult>& results);
bool RunVirtualMemoryTests(std::vector<TestResult>& results);
bool CaptureCppHeapSnapshot(CppHeapSnapshot& snapshot);
bool RunCppMetadataAccountingTest(std::vector<TestResult>& results);
bool WriteReports(const std::string& directory, const ProbeData& probe,
                  const std::vector<TestResult>& results, const RunMetadata& run,
                  std::string& error);
