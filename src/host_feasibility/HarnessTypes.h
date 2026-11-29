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
    TestResult() : status(TestStatus::NotRun), win32_error(ERROR_SUCCESS) {}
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
std::string JsonEscape(const std::string& value);
std::string UtcTimestamp();
bool CollectProbe(ProbeData& out, std::vector<TestResult>& results);
bool RunVirtualMemoryTests(std::vector<TestResult>& results);
bool WriteReports(const std::string& directory, const ProbeData& probe,
                  const std::vector<TestResult>& results, std::string& error);
