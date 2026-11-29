#include "HarnessTypes.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <time.h>

namespace {
LARGE_INTEGER g_testFrequency = { 0 };
LARGE_INTEGER g_testStart = { 0 };
TrackedString g_testStartedUtc;
bool g_testTimerActive = false;
bool g_testCounterKnown = false;
}

void BeginTestTiming() {
    g_testStartedUtc = UtcTimestamp();
    g_testFrequency.QuadPart = 0;
    g_testStart.QuadPart = 0;
    g_testCounterKnown = QueryPerformanceFrequency(&g_testFrequency) != FALSE &&
                         QueryPerformanceCounter(&g_testStart) != FALSE &&
                         g_testFrequency.QuadPart > 0;
    g_testTimerActive = true;
}

void FinishTestTiming(TestResult& result) {
    if (!g_testTimerActive) return;
    result.started_utc = g_testStartedUtc;
    result.ended_utc = UtcTimestamp();
    LARGE_INTEGER end;
    end.QuadPart = 0;
    if (g_testCounterKnown && QueryPerformanceCounter(&end) != FALSE &&
        end.QuadPart >= g_testStart.QuadPart) {
        const uint64_t ticks = static_cast<uint64_t>(end.QuadPart - g_testStart.QuadPart);
        const uint64_t frequency = static_cast<uint64_t>(g_testFrequency.QuadPart);
        result.elapsed_ms = (ticks / frequency) * 1000ull +
                            ((ticks % frequency) * 1000ull) / frequency;
        result.timing_known = true;
    }
    g_testTimerActive = false;
    g_testCounterKnown = false;
    g_testStartedUtc.clear();
}

const char* StatusName(TestStatus s) {
    switch(s) { case TestStatus::Pass:return "PASS"; case TestStatus::Fail:return "FAIL";
    case TestStatus::Skip:return "SKIP"; case TestStatus::Aborted:return "ABORTED";
    default:return "NOT_RUN"; }
}
TrackedString JsonEscape(const TrackedString& s) {
    TrackedOStringStream o;
    for(size_t i=0;i<s.size();++i) {
        unsigned char c=static_cast<unsigned char>(s[i]);
        if(c=='"') o<<"\\\""; else if(c=='\\') o<<"\\\\";
        else if(c=='\b') o<<"\\b"; else if(c=='\f') o<<"\\f";
        else if(c=='\n') o<<"\\n"; else if(c=='\r') o<<"\\r"; else if(c=='\t') o<<"\\t";
        else if(c<0x20) { o<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<(unsigned)c<<std::dec; }
        else o<<static_cast<char>(c);
    }
    return o.str();
}
TrackedString UtcTimestamp() {
    SYSTEMTIME st; GetSystemTime(&st);
    char b[40];
    sprintf_s(b,"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
        st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond,st.wMilliseconds);
    return b;
}
namespace {
size_t CountTestResult(const TrackedVector<TestResult>& tests, const char* id) {
    size_t count = 0;
    for (size_t i = 0; i < tests.size(); ++i) {
        if (tests[i].id == id) ++count;
    }
    return count;
}

bool HasExactlyOneOfEach(const TrackedVector<TestResult>& tests,
                         const char* const* ids, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (CountTestResult(tests, ids[i]) != 1) return false;
    }
    return true;
}

bool EveryTestPassed(const TrackedVector<TestResult>& tests) {
    for (size_t i = 0; i < tests.size(); ++i) {
        if (tests[i].status != TestStatus::Pass) return false;
    }
    return true;
}

bool MakeTempPath(const TrackedString& directory, const char* prefix,
                  TrackedString& path, TrackedString& error) {
    char buffer[MAX_PATH] = { 0 };
    SetLastError(ERROR_SUCCESS);
    if (GetTempFileNameA(directory.c_str(), prefix, 0, buffer) == 0) {
        DWORD code = GetLastError();
        if (code == ERROR_SUCCESS) code = ERROR_GEN_FAILURE;
        TrackedOStringStream message;
        message << "GetTempFileNameA failed for " << directory << "; Win32 " << code;
        error = message.str();
        return false;
    }
    path = buffer;
    return true;
}

DWORD DeleteFileIfPresent(const TrackedString& path) {
    if (path.empty()) return ERROR_SUCCESS;
    SetLastError(ERROR_SUCCESS);
    if (DeleteFileA(path.c_str())) return ERROR_SUCCESS;
    const DWORD code = GetLastError();
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND)
        return ERROR_SUCCESS;
    return code == ERROR_SUCCESS ? ERROR_GEN_FAILURE : code;
}

struct ReportFileTarget {
    TrackedString finalPath;
    TrackedString stagedPath;
    TrackedString backupPath;
    bool hadOriginal;
    bool backupMoved;
    bool published;
    ReportFileTarget() : hadOriginal(false), backupMoved(false), published(false) {}
};

bool WriteStagedReport(const TrackedString& path, const TrackedString& content,
                       const char* label, TrackedString& error) {
    std::ofstream file(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!file) {
        error = TrackedString("Cannot open staged ") + label + " report: " + path;
        return false;
    }
    if (!content.empty())
        file.write(content.data(), static_cast<std::streamsize>(content.size()));
    file.flush();
    file.close();
    if (!file) {
        error = TrackedString("Failed writing staged ") + label + " report: " + path;
        return false;
    }
    return true;
}

bool InspectReportTarget(ReportFileTarget& target, TrackedString& error) {
    SetLastError(ERROR_SUCCESS);
    const DWORD attributes = GetFileAttributesA(target.finalPath.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES) {
        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            error = TrackedString("Existing report target is a directory: ") +
                    target.finalPath;
            return false;
        }
        target.hadOriginal = true;
        return true;
    }
    const DWORD code = GetLastError();
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) {
        target.hadOriginal = false;
        return true;
    }
    TrackedOStringStream message;
    message << "Cannot inspect existing report " << target.finalPath << "; Win32 "
            << (code == ERROR_SUCCESS ? ERROR_GEN_FAILURE : code);
    error = message.str();
    return false;
}

DWORD RollbackReportPair(ReportFileTarget targets[2], TrackedString& detail) {
    DWORD firstError = ERROR_SUCCESS;
    TrackedOStringStream failures;
    for (int i = 1; i >= 0; --i) {
        ReportFileTarget& target = targets[i];
        if (target.published) {
            const DWORD code = DeleteFileIfPresent(target.finalPath);
            if (code != ERROR_SUCCESS && firstError == ERROR_SUCCESS) {
                firstError = code;
                failures << " remove_new=" << target.finalPath << ":" << code;
            }
        }
        if (target.backupMoved) {
            SetLastError(ERROR_SUCCESS);
            if (MoveFileExA(target.backupPath.c_str(), target.finalPath.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                target.backupMoved = false;
            } else {
                DWORD code = GetLastError();
                if (code == ERROR_SUCCESS) code = ERROR_GEN_FAILURE;
                if (firstError == ERROR_SUCCESS) firstError = code;
                failures << " restore_old=" << target.finalPath << ":" << code
                         << " backup_retained=" << target.backupPath;
            }
        }
        if (!target.backupMoved) {
            const DWORD code = DeleteFileIfPresent(target.backupPath);
            if (code != ERROR_SUCCESS && firstError == ERROR_SUCCESS) {
                firstError = code;
                failures << " remove_backup_temp=" << target.backupPath << ":" << code;
            }
        }
        const DWORD stageCode = DeleteFileIfPresent(target.stagedPath);
        if (stageCode != ERROR_SUCCESS && firstError == ERROR_SUCCESS) {
            firstError = stageCode;
            failures << " remove_stage=" << target.stagedPath << ":" << stageCode;
        }
    }
    if (firstError != ERROR_SUCCESS) detail += failures.str();
    return firstError;
}

bool PublishReportPair(const TrackedString& directory,
                       const TrackedString& jsonContent,
                       const TrackedString& textContent,
                       TrackedString& error,
                       bool injectTextPublishFailure = false) {
    const DWORD kMoveFlags = MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH;
    ReportFileTarget targets[2];
    targets[0].finalPath = directory + "\\HostFeasibilityReport.json";
    targets[1].finalPath = directory + "\\HostFeasibilityReport.txt";

    if (!MakeTempPath(directory, "HFJ", targets[0].stagedPath, error) ||
        !MakeTempPath(directory, "HFT", targets[1].stagedPath, error)) {
        TrackedString rollbackDetail;
        const DWORD rollbackError = RollbackReportPair(targets, rollbackDetail);
        if (rollbackError != ERROR_SUCCESS) error += rollbackDetail;
        return false;
    }

    if (!WriteStagedReport(targets[0].stagedPath, jsonContent, "JSON", error) ||
        !WriteStagedReport(targets[1].stagedPath, textContent, "text", error)) {
        TrackedString rollbackDetail;
        const DWORD rollbackError = RollbackReportPair(targets, rollbackDetail);
        if (rollbackError != ERROR_SUCCESS) error += rollbackDetail;
        return false;
    }

    for (int i = 0; i < 2; ++i) {
        if (!InspectReportTarget(targets[i], error)) {
            TrackedString rollbackDetail;
            const DWORD rollbackError = RollbackReportPair(targets, rollbackDetail);
            if (rollbackError != ERROR_SUCCESS) error += rollbackDetail;
            return false;
        }
    }

    // Move both original outputs aside before publishing either replacement.
    for (int i = 0; i < 2; ++i) {
        if (!targets[i].hadOriginal) continue;
        const char* prefix = i == 0 ? "HBJ" : "HBT";
        if (!MakeTempPath(directory, prefix, targets[i].backupPath, error)) {
            TrackedString rollbackDetail;
            const DWORD rollbackError = RollbackReportPair(targets, rollbackDetail);
            if (rollbackError != ERROR_SUCCESS) error += rollbackDetail;
            return false;
        }
        SetLastError(ERROR_SUCCESS);
        if (!MoveFileExA(targets[i].finalPath.c_str(), targets[i].backupPath.c_str(),
                         kMoveFlags)) {
            DWORD code = GetLastError();
            if (code == ERROR_SUCCESS) code = ERROR_GEN_FAILURE;
            TrackedOStringStream message;
            message << "Cannot stage previous report " << targets[i].finalPath
                    << " for replacement; Win32 " << code;
            error = message.str();
            TrackedString rollbackDetail;
            const DWORD rollbackError = RollbackReportPair(targets, rollbackDetail);
            if (rollbackError != ERROR_SUCCESS) error += rollbackDetail;
            return false;
        }
        targets[i].backupMoved = true;
    }

    for (int i = 0; i < 2; ++i) {
        if (i == 1 && injectTextPublishFailure) {
            error = "Injected second-file publication failure (ERROR_WRITE_FAULT)";
            TrackedString rollbackDetail;
            const DWORD rollbackError = RollbackReportPair(targets, rollbackDetail);
            if (rollbackError != ERROR_SUCCESS) error += rollbackDetail;
            return false;
        }
        SetLastError(ERROR_SUCCESS);
        if (!MoveFileExA(targets[i].stagedPath.c_str(), targets[i].finalPath.c_str(),
                         kMoveFlags)) {
            DWORD code = GetLastError();
            if (code == ERROR_SUCCESS) code = ERROR_GEN_FAILURE;
            TrackedOStringStream message;
            message << "Cannot publish " << (i == 0 ? "JSON" : "text")
                    << " report " << targets[i].finalPath << "; Win32 " << code;
            error = message.str();
            TrackedString rollbackDetail;
            const DWORD rollbackError = RollbackReportPair(targets, rollbackDetail);
            if (rollbackError != ERROR_SUCCESS) error += rollbackDetail;
            return false;
        }
        targets[i].published = true;
        targets[i].stagedPath.clear();
    }

    // Both new outputs are now installed. Backups are no longer needed; if one
    // cannot be removed, preserve it for manual recovery and report the error.
    for (int i = 0; i < 2; ++i) {
        if (!targets[i].backupMoved) continue;
        const DWORD code = DeleteFileIfPresent(targets[i].backupPath);
        if (code != ERROR_SUCCESS) {
            TrackedOStringStream message;
            message << "Both reports were published, but backup cleanup failed for "
                    << targets[i].backupPath << "; Win32 " << code;
            error = message.str();
            return false;
        }
        targets[i].backupMoved = false;
    }
    return true;
}

bool ReadFileEquals(const TrackedString& path, const TrackedString& expected) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) return false;
    TrackedString actual;
    char buffer[256];
    for (;;) {
        file.read(buffer, sizeof(buffer));
        const std::streamsize count = file.gcount();
        if (count > 0) actual.append(buffer, static_cast<size_t>(count));
        if (file.eof()) break;
        if (file.fail()) return false;
    }
    return actual == expected;
}
}

static bool WriteAll(const TrackedString& dir,const ProbeData& p,
                     const TrackedVector<TestResult>& tests,const RunMetadata& run,TrackedString& error) {
    TrackedOStringStream j,t;
    unsigned fails=0, skips=0, aborted=0, notRun=0;
    for(size_t i=0;i<tests.size();++i) {
        if(tests[i].status==TestStatus::Fail) ++fails;
        if(tests[i].status==TestStatus::Skip) ++skips;
        if(tests[i].status==TestStatus::Aborted) ++aborted;
        if(tests[i].status==TestStatus::NotRun) ++notRun;
    }

    static const char* const probeIds[] = { "P-OS", "P-PE", "P-VA", "P-MEM" };
    static const char* const vmIds[] = {
        "VM-01A", "VM-01B", "VM-01C", "VM-02", "MEM-01", "MEM-02",
        "MEM-03", "MEM-04", "MEM-05", "VM-03", "VM-04", "VM-05"
    };
    static const char* const syncIds[] = { "SYNC-01", "SYNC-02", "SYNC-03", "ATOM-01" };
    const bool probeComplete = HasExactlyOneOfEach(
        tests, probeIds, sizeof(probeIds) / sizeof(probeIds[0]));
    const bool vmTestsComplete = HasExactlyOneOfEach(
        tests, vmIds, sizeof(vmIds) / sizeof(vmIds[0]));
    const bool syncTestsComplete = HasExactlyOneOfEach(
        tests, syncIds, sizeof(syncIds) / sizeof(syncIds[0]));
    const bool completeSuite = probeComplete && vmTestsComplete && syncTestsComplete;
    const bool anyFailure = fails != 0 || aborted != 0;
    const char* overall = anyFailure ? "FAIL" :
        (completeSuite && EveryTestPassed(tests) ? "PASS" : "INCOMPLETE");
    const TrackedString reportTimestamp=UtcTimestamp();
    j<<"{\n  \"schema_version\":1,\n  \"harness_version\":\"0.1.0\",\n"
     <<"  \"timestamp_utc\":\""<<reportTimestamp<<"\",\n"
     <<"  \"run\":{\"timing_known\":"<<(run.timing_known?"true":"false")
     <<",\"started_utc\":\""<<JsonEscape(run.started_utc)
     <<"\",\"ended_utc\":\""<<JsonEscape(run.ended_utc)
     <<"\",\"elapsed_ms\":"<<run.elapsed_ms<<"},\n"
     <<"  \"cpp_heap_metadata\":{\"known\":"<<(run.cpp_heap.known?"true":"false")
     <<",\"current_requested_bytes\":"<<run.cpp_heap.current_requested_bytes
     <<",\"peak_requested_bytes\":"<<run.cpp_heap.peak_requested_bytes
     <<",\"current_allocation_count\":"<<run.cpp_heap.current_allocation_count
     <<",\"total_requested_bytes\":"<<run.cpp_heap.total_requested_bytes
     <<",\"total_allocation_count\":"<<run.cpp_heap.total_allocation_count
     <<",\"allocation_failures\":"<<run.cpp_heap.allocation_failures
     <<",\"measurement_boundary\":\"after_tests_before_report_serialization\""
     <<",\"tracking_scope\":\"global C++ operator new/new[] requested payload bytes plus CppTrackingAllocator payload bytes for harness vectors, strings, and streams; excludes allocator headers/slack, raw malloc elsewhere, HeapAlloc, VirtualAlloc, OS heap overhead, and report serialization/file buffers after the final snapshot\"},\n"
     <<"  \"overall\":\""<<overall<<"\",\n"
     <<"  \"test_coverage\":{\"probe_complete\":"<<(probeComplete?"true":"false")
     <<",\"vm_tests_complete\":"<<(vmTestsComplete?"true":"false")
     <<",\"sync_tests_complete\":"<<(syncTestsComplete?"true":"false")
     <<",\"complete_suite\":"<<(completeSuite?"true":"false")<<"},\n"
     <<"  \"executable_path\":\""<<JsonEscape(p.executable_path)<<"\",\n"
     <<"  \"os\":{\"major\":"<<p.os_major<<",\"minor\":"<<p.os_minor<<",\"build\":"<<p.os_build<<",\"service_pack_major\":"<<p.os_service_pack_major<<",\"service_pack_minor\":"<<p.os_service_pack_minor<<"},\n"
     <<"  \"process\":{\"architecture\":\"x86\",\"wow64_known\":"<<(p.wow64_known?"true":"false")
     <<",\"wow64\":"<<(p.wow64?"true":"false")<<",\"page_size\":"<<p.process_info.dwPageSize
     <<",\"allocation_granularity\":"<<p.process_info.dwAllocationGranularity<<",\"process_processor_architecture\":"<<p.process_info.wProcessorArchitecture<<",\"native_processor_architecture\":"<<p.native_info.wProcessorArchitecture
     <<",\"min_address\":"<<reinterpret_cast<uintptr_t>(p.process_info.lpMinimumApplicationAddress)
     <<",\"max_address\":"<<reinterpret_cast<uintptr_t>(p.process_info.lpMaximumApplicationAddress)<<"},\n"
     <<"  \"pe\":{\"valid_pe32_i386\":"<<(p.pe_valid?"true":"false")<<",\"machine\":"<<p.pe_machine
     <<",\"optional_magic\":"<<p.pe_magic<<",\"characteristics\":"<<p.pe_characteristics
     <<",\"large_address_aware\":"<<(p.large_address_aware?"true":"false")<<"},\n"
     <<"  \"system_memory\":{\"known\":"<<(p.memory_known?"true":"false")
     <<",\"total_physical_bytes\":"<<p.memory.ullTotalPhys
     <<",\"available_physical_bytes\":"<<p.memory.ullAvailPhys
     <<",\"total_page_file_bytes\":"<<p.memory.ullTotalPageFile
     <<",\"available_page_file_bytes\":"<<p.memory.ullAvailPageFile<<"},\n"
     <<"  \"address_space\":{\"complete\":"<<(p.va_complete?"true":"false")
     <<",\"regions\":"<<p.region_count<<",\"free_regions\":"<<p.free_regions
     <<",\"reserved_regions\":"<<p.reserved_regions<<",\"committed_regions\":"<<p.committed_regions
     <<",\"free_bytes\":"<<p.va_free<<",\"reserved_bytes\":"<<p.va_reserved
     <<",\"committed_bytes\":"<<p.va_committed<<",\"largest_free_region_bytes\":"<<p.largest_free
     <<",\"error\":"<<p.va_error<<"},\n  \"tests\":[\n";
    for(size_t i=0;i<tests.size();++i) {
        const TestResult& r=tests[i];
        if(i) j<<",\n";
        j<<"    {\"id\":\""<<JsonEscape(r.id)<<"\",\"name\":\""<<JsonEscape(r.name)
         <<"\",\"status\":\""<<StatusName(r.status)<<"\",\"detail\":\""<<JsonEscape(r.detail)
         <<"\",\"win32_error\":"<<r.win32_error
         <<",\"timing\":{\"known\":"<<(r.timing_known?"true":"false")
         <<",\"started_utc\":\""<<JsonEscape(r.started_utc)
         <<"\",\"ended_utc\":\""<<JsonEscape(r.ended_utc)
         <<"\",\"elapsed_ms\":"<<r.elapsed_ms<<"}"
         <<",\"allocation_ledger\":{\"known\":"<<(r.ledger_known?"true":"false")
         <<",\"reserved_bytes\":"<<r.ledger_reserved_bytes
         <<",\"committed_bytes\":"<<r.ledger_committed_bytes
         <<",\"touched_bytes\":"<<r.ledger_touched_bytes
         <<",\"touched_pages\":"<<r.ledger_touched_pages
         <<",\"outstanding_allocations\":"<<r.ledger_outstanding_allocations<<"}}";
        t<<r.id<<"  "<<StatusName(r.status)<<"  "<<r.name<<" — "<<r.detail
         <<"; win32_error="<<r.win32_error
         <<"; timing_known="<<(r.timing_known?"true":"false")
         <<"; started_utc="<<r.started_utc
         <<"; ended_utc="<<r.ended_utc
         <<"; elapsed_ms="<<r.elapsed_ms
         <<"; allocation_ledger_known="<<(r.ledger_known?"true":"false")
         <<"; reserved_bytes="<<r.ledger_reserved_bytes
         <<"; committed_bytes="<<r.ledger_committed_bytes
         <<"; touched_bytes="<<r.ledger_touched_bytes
         <<"; touched_pages="<<r.ledger_touched_pages
         <<"; outstanding_allocations="<<r.ledger_outstanding_allocations<<"\n";
    }
    j<<"\n  ],\n  \"limitations\":\"Host feasibility harness result only; no GTA V compatibility or 30-FPS conclusion.\"\n}\n";

    t<<"Host Feasibility Harness 0.1.0\n"
     <<"Schema version: 1\nHarness version: 0.1.0\n"
     <<"Report timestamp UTC: "<<reportTimestamp<<"\n"
     <<"Overall: "<<overall<<"\n"
     <<"Test coverage: probe_complete="<<(probeComplete?"true":"false")
     <<"; vm_tests_complete="<<(vmTestsComplete?"true":"false")
     <<"; sync_tests_complete="<<(syncTestsComplete?"true":"false")
     <<"; complete_suite="<<(completeSuite?"true":"false")<<"\n"
     <<"Started UTC: "<<run.started_utc<<"\nEnded UTC: "<<run.ended_utc<<"\n"
     <<"Timing known: "<<(run.timing_known?"true":"false")<<"; elapsed_ms="<<run.elapsed_ms<<"\n"
     <<"C++ heap metadata: known="<<(run.cpp_heap.known?"true":"false")
     <<"; current_requested_bytes="<<run.cpp_heap.current_requested_bytes
     <<"; peak_requested_bytes="<<run.cpp_heap.peak_requested_bytes
     <<"; current_allocation_count="<<run.cpp_heap.current_allocation_count
     <<"; total_requested_bytes="<<run.cpp_heap.total_requested_bytes
     <<"; total_allocation_count="<<run.cpp_heap.total_allocation_count
     <<"; allocation_failures="<<run.cpp_heap.allocation_failures
     <<"; measurement_boundary=after_tests_before_report_serialization"
     <<"; tracking_scope=global C++ operator new/new[] requested payload bytes plus CppTrackingAllocator payload bytes for harness vectors, strings, and streams; excludes allocator headers/slack, raw malloc elsewhere, HeapAlloc, VirtualAlloc, OS heap overhead, and report serialization/file buffers after the final snapshot\n"
     <<"Executable path: "<<p.executable_path<<"\n"
     <<"OS: major="<<p.os_major<<"; minor="<<p.os_minor<<"; build="<<p.os_build
     <<"; service_pack_major="<<p.os_service_pack_major<<"; service_pack_minor="<<p.os_service_pack_minor<<"\n"
     <<"Process: architecture=x86; wow64_known="<<(p.wow64_known?"true":"false")
     <<"; wow64="<<(p.wow64?"true":"false")<<"; page_size="<<p.process_info.dwPageSize
     <<"; allocation_granularity="<<p.process_info.dwAllocationGranularity
     <<"; process_processor_architecture="<<p.process_info.wProcessorArchitecture
     <<"; native_processor_architecture="<<p.native_info.wProcessorArchitecture
     <<"; min_address="<<reinterpret_cast<uintptr_t>(p.process_info.lpMinimumApplicationAddress)
     <<"; max_address="<<reinterpret_cast<uintptr_t>(p.process_info.lpMaximumApplicationAddress)<<"\n"
     <<"PE: valid_pe32_i386="<<(p.pe_valid?"true":"false")<<"; machine="<<p.pe_machine
     <<"; optional_magic="<<p.pe_magic<<"; characteristics="<<p.pe_characteristics
     <<"; large_address_aware="<<(p.large_address_aware?"true":"false")<<"\n"
     <<"System memory: known="<<(p.memory_known?"true":"false")
     <<"; total_physical_bytes="<<p.memory.ullTotalPhys
     <<"; available_physical_bytes="<<p.memory.ullAvailPhys
     <<"; total_page_file_bytes="<<p.memory.ullTotalPageFile
     <<"; available_page_file_bytes="<<p.memory.ullAvailPageFile<<"\n"
     <<"Address space: complete="<<(p.va_complete?"true":"false")
     <<"; regions="<<p.region_count<<"; free_regions="<<p.free_regions
     <<"; reserved_regions="<<p.reserved_regions<<"; committed_regions="<<p.committed_regions
     <<"; free_bytes="<<p.va_free<<"; reserved_bytes="<<p.va_reserved
     <<"; committed_bytes="<<p.va_committed<<"; largest_free_region_bytes="<<p.largest_free
     <<"; error="<<p.va_error<<"\n"
     <<"Failed tests: "<<fails<<"; aborted tests: "<<aborted
     <<"; skipped tests: "<<skips<<"; not_run tests: "<<notRun<<"\n\n"
     <<"Tests:\n"<<t.str()
     <<"Limitations: Host feasibility harness result only; no GTA V compatibility or 30-FPS conclusion.\n";

    return PublishReportPair(dir, j.str(), t.str(), error);
}

bool RunReportPublicationSelfTest(TrackedString& error) {
    char tempDirectory[MAX_PATH] = { 0 };
    const DWORD tempLength = GetTempPathA(MAX_PATH, tempDirectory);
    if (tempLength == 0 || tempLength >= MAX_PATH) {
        DWORD code = GetLastError();
        if (code == ERROR_SUCCESS) code = ERROR_BUFFER_OVERFLOW;
        TrackedOStringStream message;
        message << "GetTempPathA failed; Win32 " << code;
        error = message.str();
        return false;
    }

    char uniquePath[MAX_PATH] = { 0 };
    SetLastError(ERROR_SUCCESS);
    if (GetTempFileNameA(tempDirectory, "HFP", 0, uniquePath) == 0) {
        DWORD code = GetLastError();
        if (code == ERROR_SUCCESS) code = ERROR_GEN_FAILURE;
        TrackedOStringStream message;
        message << "Cannot create report transaction test path; Win32 " << code;
        error = message.str();
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    if (!DeleteFileA(uniquePath)) {
        DWORD code = GetLastError();
        if (code == ERROR_SUCCESS) code = ERROR_GEN_FAILURE;
        TrackedOStringStream message;
        message << "Cannot prepare report transaction test directory; Win32 " << code;
        error = message.str();
        return false;
    }
    if (!CreateDirectoryA(uniquePath, NULL)) {
        DWORD code = GetLastError();
        if (code == ERROR_SUCCESS) code = ERROR_GEN_FAILURE;
        TrackedOStringStream message;
        message << "Cannot create report transaction test directory; Win32 " << code;
        error = message.str();
        return false;
    }

    const TrackedString directory = uniquePath;
    const TrackedString oldJson = "{\"generation\":\"old-json\"}\n";
    const TrackedString oldText = "generation=old-text\n";
    const TrackedString newJson = "{\"generation\":\"new-json\"}\n";
    const TrackedString newText = "generation=new-text\n";

    TrackedString detail;
    bool initialPairPublished = PublishReportPair(directory, oldJson, oldText, detail);
    bool injectedFailureObserved = false;
    bool rollbackRestoredPair = false;
    bool replacementPairPublished = false;
    bool directoryTargetRejected = false;
    bool jsonPreservedWhenOtherTargetIsDirectory = false;
    bool directoryTargetPreserved = false;
    if (initialPairPublished) {
        detail.clear();
        injectedFailureObserved = !PublishReportPair(
            directory, newJson, newText, detail, true) &&
            detail.find("Injected second-file publication failure") != TrackedString::npos;
        rollbackRestoredPair =
            ReadFileEquals(directory + "\\HostFeasibilityReport.json", oldJson) &&
            ReadFileEquals(directory + "\\HostFeasibilityReport.txt", oldText);
        detail.clear();
        replacementPairPublished = PublishReportPair(directory, newJson, newText, detail);
        if (replacementPairPublished) {
            replacementPairPublished =
                ReadFileEquals(directory + "\\HostFeasibilityReport.json", newJson) &&
                ReadFileEquals(directory + "\\HostFeasibilityReport.txt", newText);
        }
    }

    DWORD cleanupError = ERROR_SUCCESS;
    // A directory at either final report path must be rejected before any
    // backup is moved or new report is published.
    if (replacementPairPublished) {
        const TrackedString textPath = directory + "\\HostFeasibilityReport.txt";
        if (DeleteFileIfPresent(textPath) == ERROR_SUCCESS &&
            CreateDirectoryA(textPath.c_str(), NULL)) {
            detail.clear();
            const bool unexpectedlyPublished =
                PublishReportPair(directory, oldJson, oldText, detail);
            const DWORD attributes = GetFileAttributesA(textPath.c_str());
            directoryTargetRejected = !unexpectedlyPublished &&
                detail.find("Existing report target is a directory") != TrackedString::npos;
            jsonPreservedWhenOtherTargetIsDirectory =
                ReadFileEquals(directory + "\\HostFeasibilityReport.json", newJson);
            directoryTargetPreserved = attributes != INVALID_FILE_ATTRIBUTES &&
                (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            SetLastError(ERROR_SUCCESS);
            if (!RemoveDirectoryA(textPath.c_str()) &&
                cleanupError == ERROR_SUCCESS) {
                cleanupError = GetLastError();
                if (cleanupError == ERROR_SUCCESS) cleanupError = ERROR_GEN_FAILURE;
            }
        }
    }

    const DWORD jsonCleanupError = DeleteFileIfPresent(
        directory + "\\HostFeasibilityReport.json");
    if (cleanupError == ERROR_SUCCESS) cleanupError = jsonCleanupError;
    const DWORD textCleanupError = DeleteFileIfPresent(
        directory + "\\HostFeasibilityReport.txt");
    if (cleanupError == ERROR_SUCCESS) cleanupError = textCleanupError;
    SetLastError(ERROR_SUCCESS);
    if (!RemoveDirectoryA(directory.c_str()) && cleanupError == ERROR_SUCCESS) {
        cleanupError = GetLastError();
        if (cleanupError == ERROR_SUCCESS) cleanupError = ERROR_GEN_FAILURE;
    }

    const bool passed = initialPairPublished && injectedFailureObserved &&
        rollbackRestoredPair && replacementPairPublished && directoryTargetRejected &&
        jsonPreservedWhenOtherTargetIsDirectory && directoryTargetPreserved &&
        cleanupError == ERROR_SUCCESS;
    if (!passed) {
        TrackedOStringStream message;
        message << "initial_pair_published=" << (initialPairPublished ? "yes" : "no")
                << "; injected_second_publish_failure=" << (injectedFailureObserved ? "yes" : "no")
                << "; rollback_restored_both_files=" << (rollbackRestoredPair ? "yes" : "no")
                << "; replacement_pair_published=" << (replacementPairPublished ? "yes" : "no")
                << "; directory_target_rejected=" << (directoryTargetRejected ? "yes" : "no")
                << "; json_preserved_when_other_target_is_directory="
                << (jsonPreservedWhenOtherTargetIsDirectory ? "yes" : "no")
                << "; directory_target_preserved=" << (directoryTargetPreserved ? "yes" : "no")
                << "; cleanup_error=" << cleanupError
                << "; diagnostic=" << detail;
        error = message.str();
        return false;
    }
    error.clear();
    return true;
}

bool WriteReports(const TrackedString& directory,const ProbeData& p,
                  const TrackedVector<TestResult>& tests,const RunMetadata& run,
                  TrackedString& error) {
    if(directory.empty()) { error="Output directory is empty"; return false; }
    if (!CreateDirectoryA(directory.c_str(), NULL)) {
        const DWORD createError = GetLastError();
        if (createError != ERROR_ALREADY_EXISTS) {
            TrackedOStringStream message;
            message << "Cannot create output directory; Win32 "
                    << (createError == ERROR_SUCCESS ? ERROR_GEN_FAILURE : createError);
            error = message.str();
            return false;
        }
    }
    return WriteAll(directory,p,tests,run,error);
}
