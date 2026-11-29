#include "HarnessTypes.h"
#include <vector>
#include <sstream>
#include <algorithm>
#include <psapi.h>

namespace {
const SIZE_T kKiB = 1024;
const SIZE_T kMiB = 1024 * 1024;
const SIZE_T kMaxOwnedVa = 32 * kMiB;
const SIZE_T kMaxCommitted = 4 * kMiB;
const SIZE_T kFragmentBlock = 64 * kKiB;
const SIZE_T kFragmentArenaSize = kFragmentBlock * 256;
const size_t kFragmentBlocks = 256;
const ULONGLONG kCommitHeadroomBytes = 64ull * 1024ull * 1024ull;
static_assert(kFragmentBlock * kFragmentBlocks + 1 * kMiB <= kMaxOwnedVa,
              "Fragmentation phase exceeds the 32-MiB VA safety cap");
static_assert(kMaxCommitted <= 4 * kMiB,
              "Commit phase exceeds the 4-MiB safety cap");

void Record(TrackedVector<TestResult>& out, const char* id, const char* name,
            TestStatus status, const TrackedString& detail, DWORD error = ERROR_SUCCESS) {
    TestResult r;
    r.id = id; r.name = name; r.status = status; r.detail = detail; r.win32_error = error;
    FinishTestTiming(r);
    out.push_back(r);
}

DWORD CaptureApiError(DWORD fallback = ERROR_INVALID_DATA) {
    const DWORD error = GetLastError();
    return error == ERROR_SUCCESS ? fallback : error;
}

bool QueryState(const void* address, DWORD expected, DWORD* errorOut = NULL) {
    if (errorOut) *errorOut = ERROR_SUCCESS;
    MEMORY_BASIC_INFORMATION mbi;
    SetLastError(ERROR_SUCCESS);
    const SIZE_T n = VirtualQuery(address, &mbi, sizeof(mbi));
    if (n != sizeof(mbi)) {
        if (errorOut) *errorOut = CaptureApiError();
        return false;
    }
    if (mbi.State != expected) {
        if (errorOut) *errorOut = ERROR_INVALID_DATA;
        return false;
    }
    return true;
}

bool QueryRangeState(const void* address, SIZE_T size, DWORD expected,
                     DWORD* errorOut = NULL) {
    if (errorOut) *errorOut = ERROR_SUCCESS;
    const uintptr_t begin = reinterpret_cast<uintptr_t>(address);
    if (size == 0 || size > UINTPTR_MAX - begin) {
        if (errorOut) *errorOut = ERROR_ARITHMETIC_OVERFLOW;
        return false;
    }
    const uintptr_t end = begin + size;
    uintptr_t cursor = begin;
    while (cursor < end) {
        MEMORY_BASIC_INFORMATION mbi;
        SetLastError(ERROR_SUCCESS);
        const SIZE_T got = VirtualQuery(reinterpret_cast<LPCVOID>(cursor), &mbi, sizeof(mbi));
        if (got != sizeof(mbi)) {
            if (errorOut) *errorOut = CaptureApiError();
            return false;
        }
        if (!mbi.RegionSize) {
            if (errorOut) *errorOut = ERROR_INVALID_DATA;
            return false;
        }
        const uintptr_t regionBase = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        if (mbi.RegionSize > UINTPTR_MAX - regionBase) {
            if (errorOut) *errorOut = ERROR_ARITHMETIC_OVERFLOW;
            return false;
        }
        const uintptr_t regionEnd = regionBase + mbi.RegionSize;
        if (regionEnd <= cursor) {
            if (errorOut) *errorOut = ERROR_INVALID_DATA;
            return false;
        }
        if (mbi.State != expected) {
            if (errorOut) *errorOut = ERROR_INVALID_DATA;
            return false;
        }
        cursor = regionEnd < end ? regionEnd : end;
    }
    return cursor == end;
}

bool ReleaseRegion(void* base, DWORD* errorOut = NULL) {
    if (errorOut) *errorOut = ERROR_SUCCESS;
    if (!base) return true;
    SetLastError(ERROR_SUCCESS);
    if (VirtualFree(base, 0, MEM_RELEASE) != FALSE) return true;
    if (errorOut) *errorOut = CaptureApiError();
    return false;
}

void KeepFirstError(DWORD& target, DWORD candidate) {
    if (target == ERROR_SUCCESS && candidate != ERROR_SUCCESS)
        target = candidate;
}

struct MemorySnapshot {
    bool known;
    DWORD pageFaults;
    SIZE_T workingSet;
    SIZE_T privateBytes;
    ULONGLONG availablePhysical;
    ULONGLONG availablePageFile;
    MemorySnapshot() : known(false), pageFaults(0), workingSet(0), privateBytes(0),
        availablePhysical(0), availablePageFile(0) {}
};

MemorySnapshot CaptureMemory() {
    MemorySnapshot s;
    PROCESS_MEMORY_COUNTERS_EX p;
    ZeroMemory(&p, sizeof(p));
    p.cb = sizeof(p);
    MEMORYSTATUSEX m;
    ZeroMemory(&m, sizeof(m));
    m.dwLength = sizeof(m);
    if (!GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&p), sizeof(p)) ||
        !GlobalMemoryStatusEx(&m)) {
        return s;
    }
    s.known = true;
    s.pageFaults = p.PageFaultCount;
    s.workingSet = p.WorkingSetSize;
    s.privateBytes = p.PrivateUsage;
    s.availablePhysical = m.ullAvailPhys;
    s.availablePageFile = m.ullAvailPageFile;
    return s;
}

void AppendMemory(TrackedOStringStream& d, const char* label, const MemorySnapshot& s) {
    d << "; " << label << "_known=" << (s.known ? "yes" : "no");
    if (s.known) {
        d << "; " << label << "_private_bytes=" << s.privateBytes
          << "; " << label << "_working_set_bytes=" << s.workingSet
          << "; " << label << "_page_faults=" << s.pageFaults
          << "; " << label << "_system_available_physical_bytes=" << s.availablePhysical
          << "; " << label << "_system_available_pagefile_bytes=" << s.availablePageFile;
    }
}

TrackedString SizeText(SIZE_T bytes) {
    TrackedOStringStream s;
    s << bytes << " bytes";
    return s.str();
}

bool HasCommitHeadroom(bool countersKnown, ULONGLONG available,
                       ULONGLONG requested, ULONGLONG headroom) {
    if (!countersKnown || requested > (~static_cast<ULONGLONG>(0) - headroom))
        return false;
    return available >= headroom + requested;
}

struct LogicalLedger {
    uint64_t reservedBytes, committedBytes, touchedBytes, touchedPages;
    uint64_t outstandingAllocations;
    LogicalLedger() : reservedBytes(0), committedBytes(0), touchedBytes(0),
        touchedPages(0), outstandingAllocations(0) {}
    void OnReserve(uint64_t bytes) { reservedBytes += bytes; ++outstandingAllocations; }
    void OnCommit(uint64_t bytes) { committedBytes += bytes; }
    void OnTouch(uint64_t bytes) { touchedBytes += bytes; ++touchedPages; }
    void OnDecommit(uint64_t bytes) {
        committedBytes = committedBytes >= bytes ? committedBytes - bytes : 0;
        touchedBytes = 0; touchedPages = 0;
    }
    void OnDecommitPage(uint64_t bytes) {
        committedBytes = committedBytes >= bytes ? committedBytes - bytes : 0;
        touchedBytes = touchedBytes >= bytes ? touchedBytes - bytes : 0;
        if (touchedPages) --touchedPages;
    }
    void OnRelease(uint64_t bytes) {
        reservedBytes = reservedBytes >= bytes ? reservedBytes - bytes : 0;
        committedBytes = 0; touchedBytes = 0; touchedPages = 0;
        if (outstandingAllocations) --outstandingAllocations;
    }
    bool IsZero() const {
        return reservedBytes == 0 && committedBytes == 0 && touchedBytes == 0 &&
               touchedPages == 0 && outstandingAllocations == 0;
    }
};

void AttachLedger(TestResult& result, const LogicalLedger& ledger) {
    result.ledger_known = true;
    result.ledger_reserved_bytes = ledger.reservedBytes;
    result.ledger_committed_bytes = ledger.committedBytes;
    result.ledger_touched_bytes = ledger.touchedBytes;
    result.ledger_touched_pages = ledger.touchedPages;
    result.ledger_outstanding_allocations = ledger.outstandingAllocations;
}

}

bool RunVirtualMemoryTests(TrackedVector<TestResult>& results) {
    bool cleanupOk = true;

    // VM-01: independent reservation probes. At most one probe reservation exists at a time.
    const SIZE_T sizes[] = { 1 * kMiB, 4 * kMiB, 16 * kMiB };
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        BeginTestTiming();
        const SIZE_T requested = sizes[i];
        LogicalLedger probeLedger;
        SetLastError(ERROR_SUCCESS);
        void* base = VirtualAlloc(NULL, requested, MEM_RESERVE, PAGE_NOACCESS);
        if (!base) {
            const DWORD e = GetLastError();
            TrackedOStringStream d; d << "Reserve " << SizeText(requested)
                << " unavailable; recorded without retry. No allocation was retained.";
            Record(results, i == 0 ? "VM-01A" : (i == 1 ? "VM-01B" : "VM-01C"),
                   "Reserve/release size probe", TestStatus::Skip, d.str(), e);
            AttachLedger(results.back(), probeLedger);
            continue;
        }
        probeLedger.OnReserve(requested);
        const bool aligned = (reinterpret_cast<uintptr_t>(base) % 65536u) == 0;
        DWORD reservedError = ERROR_SUCCESS, releaseError = ERROR_SUCCESS;
        DWORD freeQueryError = ERROR_SUCCESS;
        const bool reserved = QueryState(base, MEM_RESERVE, &reservedError);
        const bool released = ReleaseRegion(base, &releaseError);
        if (released) probeLedger.OnRelease(requested);
        const bool freeAfter = released && QueryState(base, MEM_FREE, &freeQueryError);
        const bool pass = aligned && reserved && released && freeAfter;
        DWORD failureError = aligned ? ERROR_SUCCESS : ERROR_INVALID_ADDRESS;
        if (!reserved) KeepFirstError(failureError, reservedError);
        if (!released) KeepFirstError(failureError, releaseError);
        if (!freeAfter) KeepFirstError(failureError, freeQueryError);
        TrackedOStringStream d;
        d << "requested=" << requested << "; returned_base=0x" << std::hex
          << reinterpret_cast<uintptr_t>(base) << std::dec
          << "; allocation_granularity_aligned=" << (aligned ? "yes" : "no")
          << "; state_reserved=" << (reserved ? "yes" : "no")
          << "; release=" << (released ? "success" : "failed")
          << "; state_free_after_release=" << (freeAfter ? "yes" : "no");
        Record(results, i == 0 ? "VM-01A" : (i == 1 ? "VM-01B" : "VM-01C"),
               "Reserve/release size probe", pass ? TestStatus::Pass : TestStatus::Fail,
               d.str(), pass ? ERROR_SUCCESS :
                   (failureError == ERROR_SUCCESS ? ERROR_INVALID_DATA : failureError));
        AttachLedger(results.back(), probeLedger);
        if (!released) cleanupOk = false;
    }

    // VM-02: guard commit/page-touch with a conservative system headroom check.
    // ullAvailPageFile is treated as an availability signal, not an exact promise
    // about the Windows commit charge or future allocation success.
    BeginTestTiming();
    const bool unknownSkipped = !HasCommitHeadroom(false, ~static_cast<ULONGLONG>(0),
                                                        kMaxCommitted, kCommitHeadroomBytes);
    const bool lowSkipped = !HasCommitHeadroom(true, kCommitHeadroomBytes + kMaxCommitted - 1,
                                                kMaxCommitted, kCommitHeadroomBytes);
    const bool exactAllowed = HasCommitHeadroom(true, kCommitHeadroomBytes + kMaxCommitted,
                                                kMaxCommitted, kCommitHeadroomBytes);
    const bool aboveAllowed = HasCommitHeadroom(true, kCommitHeadroomBytes + kMaxCommitted + 1,
                                                kMaxCommitted, kCommitHeadroomBytes);
    const bool guardLogicPass = unknownSkipped && lowSkipped && exactAllowed && aboveAllowed;
    TrackedOStringStream guardDetail;
    guardDetail << "unknown_counter_skips=" << (unknownSkipped ? "yes" : "no")
                << "; below_threshold_skips=" << (lowSkipped ? "yes" : "no")
                << "; exact_threshold_allows=" << (exactAllowed ? "yes" : "no")
                << "; above_threshold_allows=" << (aboveAllowed ? "yes" : "no")
                << "; headroom_bytes=" << kCommitHeadroomBytes
                << "; requested_bytes=" << kMaxCommitted;
    Record(results, "MEM-02", "Commit headroom guard decision tests",
           guardLogicPass ? TestStatus::Pass : TestStatus::Fail, guardDetail.str());

    TestResult vm02Timing;
    BeginTestTiming();
    const ULONGLONG requiredAvailable = kCommitHeadroomBytes + kMaxCommitted;
    const MemorySnapshot memBefore = CaptureMemory();
    MemorySnapshot memReserved, memBeforeCommit, memTouched, memDecommitted, memReleased;
    LogicalLedger ledger;

    SetLastError(ERROR_SUCCESS);
    void* region = VirtualAlloc(NULL, kMaxCommitted, MEM_RESERVE, PAGE_NOACCESS);
    if (!region) {
        const DWORD reserveError = CaptureApiError();
        Record(results, "VM-02", "Commit/touch/decommit lifecycle", TestStatus::Skip,
               "Could not reserve 4-MiB test region; phase safely skipped.", reserveError);
    } else {
        ledger.OnReserve(kMaxCommitted);
        memReserved = CaptureMemory();
        const SIZE_T page = []() -> SIZE_T { SYSTEM_INFO si; GetSystemInfo(&si); return si.dwPageSize; }();
        memBeforeCommit = CaptureMemory();
        const bool budgetKnown = memBeforeCommit.known;
        const ULONGLONG available = budgetKnown ? memBeforeCommit.availablePageFile : 0;
        if (!HasCommitHeadroom(budgetKnown, available, kMaxCommitted, kCommitHeadroomBytes)) {
            const DWORD budgetError = budgetKnown ? ERROR_NOT_ENOUGH_MEMORY : ERROR_NOT_SUPPORTED;
            DWORD releaseError = ERROR_SUCCESS;
            const bool released = ReleaseRegion(region, &releaseError);
            if (released) {
                ledger.OnRelease(kMaxCommitted);
            } else {
                cleanupOk = false;
            }
            memReleased = CaptureMemory();
            TrackedOStringStream d;
            d << "Safe skip before commit/page-touch; available_pagefile_bytes="
              << (budgetKnown ? available : 0)
              << "; required_minimum_bytes=" << requiredAvailable
              << "; threshold_headroom_bytes=" << kCommitHeadroomBytes
              << "; counters_known=" << (budgetKnown ? "yes" : "no")
              << "; reservation_cleanup=" << (released ? "verified" : "FAILED")
              << "; ledger_zero=" << (ledger.IsZero() ? "yes" : "no");
            Record(results, "VM-02", "Commit/touch/decommit lifecycle",
                   released ? TestStatus::Skip : TestStatus::Fail, d.str(),
                   released ? budgetError : releaseError);
        } else {
            SetLastError(ERROR_SUCCESS);
            void* committed = VirtualAlloc(region, kMaxCommitted, MEM_COMMIT, PAGE_READWRITE);
            if (!committed) {
                const DWORD commitError = CaptureApiError();
                DWORD releaseError = ERROR_SUCCESS;
                const bool released = ReleaseRegion(region, &releaseError);
                if (released) {
                    ledger.reservedBytes -= kMaxCommitted;
                    --ledger.outstandingAllocations;
                } else {
                    cleanupOk = false;
                }
                memReleased = CaptureMemory();
                Record(results, "VM-02", "Commit/touch/decommit lifecycle",
                       released ? TestStatus::Skip : TestStatus::Fail,
                       TrackedString("Commit unavailable after headroom check; reservation cleanup=") +
                       (released ? "verified" : "FAILED") +
                       "; ledger_zero=" + (ledger.IsZero() ? "yes" : "no"),
                       released ? commitError : releaseError);
            } else {
                ledger.OnCommit(kMaxCommitted);
                volatile BYTE* bytes = static_cast<volatile BYTE*>(committed);
                SIZE_T touched = 0;
                for (SIZE_T offset = 0; offset < kMaxCommitted; offset += page) {
                    bytes[offset] = static_cast<BYTE>((offset / page) & 0xff);
                    ++touched;
                    ledger.OnTouch(page);
                }
                memTouched = CaptureMemory();
                DWORD committedStateError = ERROR_SUCCESS;
                const bool committedState = QueryState(region, MEM_COMMIT, &committedStateError);
                SetLastError(ERROR_SUCCESS);
                const bool decommitted = VirtualFree(region, kMaxCommitted, MEM_DECOMMIT) != FALSE;
                const DWORD decommitError = decommitted ? ERROR_SUCCESS : CaptureApiError();
                if (decommitted) {
                    ledger.OnDecommit(kMaxCommitted);
                }
                DWORD reservedStateError = ERROR_SUCCESS;
                const bool reservedAfter = decommitted &&
                    QueryState(region, MEM_RESERVE, &reservedStateError);
                memDecommitted = CaptureMemory();
                DWORD releaseError = ERROR_SUCCESS;
                const bool released = ReleaseRegion(region, &releaseError);
                if (released) {
                    ledger.OnRelease(kMaxCommitted);
                }
                memReleased = CaptureMemory();
                DWORD freeStateError = ERROR_SUCCESS;
                const bool freeAfter = released &&
                    QueryState(region, MEM_FREE, &freeStateError);
                if (!released || !decommitted) cleanupOk = false;
                const bool ledgerZero = ledger.IsZero();
                const bool pass = committedState && decommitted && reservedAfter &&
                                  released && freeAfter && ledgerZero;
                DWORD failureError = ERROR_SUCCESS;
                if (!committedState) KeepFirstError(failureError, committedStateError);
                if (!decommitted) KeepFirstError(failureError, decommitError);
                if (!reservedAfter) KeepFirstError(failureError, reservedStateError);
                if (!released) KeepFirstError(failureError, releaseError);
                if (!freeAfter) KeepFirstError(failureError, freeStateError);
                if (!ledgerZero) KeepFirstError(failureError, ERROR_INVALID_DATA);
                TrackedOStringStream d;
                d << "reserved=" << kMaxCommitted << "; committed_and_touched=" << kMaxCommitted
                  << "; page_size=" << page << "; pages_touched=" << touched
                  << "; available_pagefile_before_commit=" << available
                  << "; required_available_pagefile=" << requiredAvailable
                  << "; committed_state_verified=" << (committedState ? "yes" : "no")
                  << "; decommit=" << (decommitted ? "success" : "failed")
                  << "; reserved_after_decommit=" << (reservedAfter ? "yes" : "no")
                  << "; release=" << (released ? "success" : "failed")
                  << "; free_after_release=" << (freeAfter ? "yes" : "no")
                  << "; ledger_reserved_bytes=" << ledger.reservedBytes
                  << "; ledger_committed_bytes=" << ledger.committedBytes
                  << "; ledger_touched_bytes=" << ledger.touchedBytes
                  << "; ledger_touched_pages=" << ledger.touchedPages
                  << "; ledger_outstanding_allocations=" << ledger.outstandingAllocations
                  << "; ledger_zero=" << (ledgerZero ? "yes" : "no");
                AppendMemory(d, "before", memBefore);
                AppendMemory(d, "after_reserve", memReserved);
                AppendMemory(d, "before_commit", memBeforeCommit);
                AppendMemory(d, "after_touch", memTouched);
                AppendMemory(d, "after_decommit", memDecommitted);
                AppendMemory(d, "after_release", memReleased);
                Record(results, "VM-02", "Commit/touch/decommit lifecycle",
                       pass ? TestStatus::Pass : TestStatus::Fail, d.str(),
                       pass ? ERROR_SUCCESS :
                           (failureError == ERROR_SUCCESS ? ERROR_INVALID_DATA : failureError));
            }
        }
    }

    if (!results.empty() && results.back().id == "VM-02")
        vm02Timing = results.back();

    const bool vm02AccountingKnown = memBefore.known && memReserved.known &&
        memBeforeCommit.known && memTouched.known && memDecommitted.known && memReleased.known;
    if (!results.empty() && results.back().id == "VM-02")
        AttachLedger(results.back(), ledger);

    Record(results, "MEM-01", "Process/system memory accounting snapshots",
           vm02AccountingKnown ? TestStatus::Pass : TestStatus::Skip,
           vm02AccountingKnown
             ? "Captured PrivateUsage, working set, page faults, available physical memory, and available page-file/commit counters at VM lifecycle checkpoints."
             : "One or more VM lifecycle memory snapshots were unavailable; raw values omitted where unknown.");
    if (vm02Timing.timing_known) {
        results.back().started_utc = vm02Timing.started_utc;
        results.back().ended_utc = vm02Timing.ended_utc;
        results.back().elapsed_ms = vm02Timing.elapsed_ms;
        results.back().timing_known = true;
    }

    // VM-03: create a genuinely contiguous 16-MiB arena from 256 independent
    // 64-KiB reservations, then release alternating slots to create 64-KiB holes.
    BeginTestTiming();
    SYSTEM_INFO fragInfo;
    GetSystemInfo(&fragInfo);
    const uintptr_t minAddress = reinterpret_cast<uintptr_t>(fragInfo.lpMinimumApplicationAddress);
    const uintptr_t maxAddress = reinterpret_cast<uintptr_t>(fragInfo.lpMaximumApplicationAddress);
    const uintptr_t granularity = fragInfo.dwAllocationGranularity;
    uintptr_t arenaBase = 0;
    LogicalLedger fragLedger;
    DWORD searchError = ERROR_SUCCESS;
    uintptr_t scan = minAddress;
    while (scan <= maxAddress) {
        MEMORY_BASIC_INFORMATION mbi;
        SetLastError(ERROR_SUCCESS);
        const SIZE_T got = VirtualQuery(reinterpret_cast<LPCVOID>(scan), &mbi, sizeof(mbi));
        if (!got || !mbi.RegionSize) {
            searchError = got ? ERROR_INVALID_DATA : CaptureApiError();
            break;
        }
        const uintptr_t regionBase = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        if (mbi.RegionSize > UINTPTR_MAX - regionBase) {
            searchError = ERROR_ARITHMETIC_OVERFLOW;
            break;
        }
        const uintptr_t regionEnd = regionBase + mbi.RegionSize;
        if (mbi.State == MEM_FREE && regionBase <= UINTPTR_MAX - (granularity - 1)) {
            const uintptr_t aligned = (regionBase + granularity - 1) &
                                      ~(static_cast<uintptr_t>(granularity) - 1);
            if (aligned <= regionEnd && kFragmentArenaSize <= regionEnd - aligned) {
                arenaBase = aligned;
                break;
            }
        }
        if (regionEnd <= scan) {
            searchError = ERROR_INVALID_DATA;
            break;
        }
        scan = regionEnd;
    }

    if (!arenaBase) {
        Record(results, "VM-03", "Contiguous-arena VA fragmentation",
               TestStatus::Skip, "No free 16-MiB aligned arena was found; no reservations attempted.",
               searchError);
        AttachLedger(results.back(), fragLedger);
    } else {
        TrackedVector<void*> blocks(kFragmentBlocks, NULL);
        size_t reservedCount = 0;
        DWORD reserveError = ERROR_SUCCESS;
        DWORD cleanupError = ERROR_SUCCESS;
        for (size_t i = 0; i < kFragmentBlocks; ++i) {
            void* expected = reinterpret_cast<void*>(arenaBase + i * kFragmentBlock);
            SetLastError(ERROR_SUCCESS);
            blocks[i] = VirtualAlloc(expected, kFragmentBlock, MEM_RESERVE, PAGE_NOACCESS);
            if (blocks[i] != expected) {
                reserveError = blocks[i] ? ERROR_INVALID_ADDRESS : CaptureApiError();
                if (blocks[i]) {
                    fragLedger.OnReserve(kFragmentBlock);
                    DWORD unexpectedReleaseError = ERROR_SUCCESS;
                    if (ReleaseRegion(blocks[i], &unexpectedReleaseError)) {
                        fragLedger.OnRelease(kFragmentBlock);
                        blocks[i] = NULL;
                    } else {
                        cleanupOk = false;
                        KeepFirstError(cleanupError, unexpectedReleaseError);
                    }
                }
                break;
            }
            ++reservedCount;
            fragLedger.OnReserve(kFragmentBlock);
        }

        if (reservedCount != kFragmentBlocks) {
            for (size_t i = kFragmentBlocks; i > 0; --i) {
                if (!blocks[i - 1]) continue;
                DWORD partialReleaseError = ERROR_SUCCESS;
                if (ReleaseRegion(blocks[i - 1], &partialReleaseError)) {
                    fragLedger.OnRelease(kFragmentBlock);
                    blocks[i - 1] = NULL;
                } else {
                    cleanupOk = false;
                    KeepFirstError(cleanupError, partialReleaseError);
                }
            }
            TrackedOStringStream d;
            d << "Could reserve " << reservedCount << "/" << kFragmentBlocks
              << " exact-address 64-KiB slots in a 16-MiB arena; partial reservations cleaned up.";
            Record(results, "VM-03", "Contiguous-arena VA fragmentation",
                   cleanupOk ? TestStatus::Skip : TestStatus::Fail, d.str(),
                   cleanupOk ? reserveError : (cleanupError == ERROR_SUCCESS ? ERROR_INVALID_DATA : cleanupError));
            AttachLedger(results.back(), fragLedger);
        } else {
            size_t releasedAlternating = 0;
            for (size_t i = 0; i < kFragmentBlocks; i += 2) {
                DWORD alternatingReleaseError = ERROR_SUCCESS;
                if (ReleaseRegion(blocks[i], &alternatingReleaseError)) {
                    blocks[i] = NULL;
                    fragLedger.OnRelease(kFragmentBlock);
                    ++releasedAlternating;
                } else {
                    cleanupOk = false;
                    KeepFirstError(cleanupError, alternatingReleaseError);
                }
            }

            SIZE_T largestFreeRun = 0;
            SIZE_T currentFreeRun = 0;
            bool walkOk = true;
            DWORD walkError = ERROR_SUCCESS;
            uintptr_t cursor = arenaBase;
            const uintptr_t arenaEnd = arenaBase + kFragmentArenaSize;
            while (cursor < arenaEnd) {
                MEMORY_BASIC_INFORMATION mbi;
                SetLastError(ERROR_SUCCESS);
                const SIZE_T got = VirtualQuery(reinterpret_cast<LPCVOID>(cursor), &mbi, sizeof(mbi));
                if (!got || !mbi.RegionSize) {
                    walkOk = false;
                    walkError = got ? ERROR_INVALID_DATA : CaptureApiError();
                    break;
                }
                const uintptr_t regionBase = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
                if (mbi.RegionSize > UINTPTR_MAX - regionBase) {
                    walkOk = false;
                    walkError = ERROR_ARITHMETIC_OVERFLOW;
                    break;
                }
                if (regionBase + mbi.RegionSize <= cursor) {
                    walkOk = false;
                    walkError = ERROR_INVALID_DATA;
                    break;
                }
                const uintptr_t segmentEnd = (regionBase + mbi.RegionSize < arenaEnd)
                    ? regionBase + mbi.RegionSize : arenaEnd;
                if (mbi.State == MEM_FREE) {
                    currentFreeRun += segmentEnd - cursor;
                    if (currentFreeRun > largestFreeRun) largestFreeRun = currentFreeRun;
                } else {
                    currentFreeRun = 0;
                }
                cursor = segmentEnd;
            }

            // A 128-KiB exact-address reservation must not bridge a 64-KiB hole
            // and the still-reserved adjacent slot.
            SetLastError(ERROR_SUCCESS);
            void* oversizedHole = VirtualAlloc(reinterpret_cast<void*>(arenaBase),
                2 * kFragmentBlock, MEM_RESERVE, PAGE_NOACCESS);
            const DWORD oversizedError = oversizedHole ? ERROR_SUCCESS : GetLastError();
            const bool oversizedRejected = oversizedHole == NULL;
            if (oversizedHole) fragLedger.OnReserve(2 * kFragmentBlock);
            DWORD oversizedCleanupError = ERROR_SUCCESS;
            bool oversizedCleanup = ReleaseRegion(oversizedHole, &oversizedCleanupError);
            if (oversizedHole && oversizedCleanup) fragLedger.OnRelease(2 * kFragmentBlock);
            if (!oversizedCleanup) {
                cleanupOk = false;
                KeepFirstError(cleanupError, oversizedCleanupError);
            }

            bool oddSlotsStillReserved = true;
            DWORD oddSlotError = ERROR_SUCCESS;
            for (size_t i = 1; i < kFragmentBlocks; i += 2) {
                DWORD queryError = ERROR_SUCCESS;
                if (!QueryState(blocks[i], MEM_RESERVE, &queryError)) {
                    oddSlotsStillReserved = false;
                    KeepFirstError(oddSlotError, queryError);
                }
            }

            for (size_t i = kFragmentBlocks; i > 0; --i) {
                if (!blocks[i - 1]) continue;
                DWORD slotReleaseError = ERROR_SUCCESS;
                if (ReleaseRegion(blocks[i - 1], &slotReleaseError)) {
                    fragLedger.OnRelease(kFragmentBlock);
                    blocks[i - 1] = NULL;
                } else {
                    cleanupOk = false;
                    KeepFirstError(cleanupError, slotReleaseError);
                }
            }
            DWORD arenaFreeError = ERROR_SUCCESS;
            const bool arenaFreeAfterCleanup = cleanupOk &&
                QueryRangeState(reinterpret_cast<void*>(arenaBase), kFragmentArenaSize,
                                MEM_FREE, &arenaFreeError);
            const bool pass = cleanupOk && walkOk &&
                releasedAlternating == (kFragmentBlocks / 2) &&
                largestFreeRun == kFragmentBlock && oversizedRejected &&
                oversizedCleanup && oddSlotsStillReserved && arenaFreeAfterCleanup &&
                fragLedger.IsZero();
            DWORD failureError = cleanupError;
            if (!walkOk) KeepFirstError(failureError, walkError);
            if (releasedAlternating != (kFragmentBlocks / 2) || largestFreeRun != kFragmentBlock ||
                !oversizedRejected || !oversizedCleanup || !oddSlotsStillReserved ||
                !arenaFreeAfterCleanup || !fragLedger.IsZero())
                KeepFirstError(failureError, oddSlotError);
            if (!arenaFreeAfterCleanup) KeepFirstError(failureError, arenaFreeError);
            if (!oversizedCleanup) KeepFirstError(failureError, oversizedCleanupError);
            if (!pass && failureError == ERROR_SUCCESS) failureError = ERROR_INVALID_DATA;

            TrackedOStringStream d;
            d << "arena_base=0x" << std::hex << arenaBase << std::dec
              << "; arena_bytes=" << kFragmentArenaSize
              << "; blocks_reserved=" << reservedCount
              << "; block_size=" << kFragmentBlock
              << "; alternating_blocks_released=" << releasedAlternating
              << "; largest_free_run_inside_arena=" << largestFreeRun
              << "; expected_free_run=" << kFragmentBlock
              << "; 128KiB_exact_address_probe_rejected=" << (oversizedRejected ? "yes" : "no")
              << "; 128KiB_probe_error=" << oversizedError
              << "; odd_slots_still_reserved=" << (oddSlotsStillReserved ? "yes" : "no")
              << "; arena_free_after_cleanup=" << (arenaFreeAfterCleanup ? "yes" : "no")
              << "; VA_walk_complete=" << (walkOk ? "yes" : "no")
              << "; cleanup=" << (cleanupOk ? "verified" : "FAILED");
            Record(results, "VM-03", "Contiguous-arena VA fragmentation",
                   pass ? TestStatus::Pass : TestStatus::Fail, d.str(),
                   pass ? ERROR_SUCCESS : failureError);
            AttachLedger(results.back(), fragLedger);
        }
    }

    // VM-04: three bounded reserve/commit/touch/decommit/release cycles.
    // Each cycle commits and touches only 16 KiB inside a 64-KiB reservation.
    {
        BeginTestTiming();
        SYSTEM_INFO cycleInfo;
        GetSystemInfo(&cycleInfo);
        const SIZE_T cycleReserve = 64 * kKiB;
        const SIZE_T cycleCommit = ((16 * kKiB + cycleInfo.dwPageSize - 1) /
                                    cycleInfo.dwPageSize) * cycleInfo.dwPageSize;
        bool allCyclesPass = true;
        bool resourceSkip = false;
        DWORD failureError = ERROR_SUCCESS;
        LogicalLedger repeatLedger;
        TrackedOStringStream detail;
        detail << "cycles=3; reserve_bytes_per_cycle=" << cycleReserve
               << "; commit_bytes_per_cycle=" << cycleCommit
               << "; page_size=" << cycleInfo.dwPageSize;
        for (unsigned cycle = 1; cycle <= 3; ++cycle) {
            SetLastError(ERROR_SUCCESS);
            void* base = VirtualAlloc(NULL, cycleReserve, MEM_RESERVE, PAGE_NOACCESS);
            if (!base) {
                const DWORD reserveError = CaptureApiError();
                KeepFirstError(failureError, reserveError);
                detail << "; cycle" << cycle << "=SKIP(reserve_error:" << reserveError << ")";
                resourceSkip = true;
                allCyclesPass = false;
                break;
            }
            repeatLedger.OnReserve(cycleReserve);
            SetLastError(ERROR_SUCCESS);
            void* committed = VirtualAlloc(base, cycleCommit, MEM_COMMIT, PAGE_READWRITE);
            if (!committed) {
                const DWORD commitError = CaptureApiError();
                DWORD releaseError = ERROR_SUCCESS;
                const bool released = ReleaseRegion(base, &releaseError);
                if (released) {
                    repeatLedger.OnRelease(cycleReserve);
                } else {
                    cleanupOk = false;
                    KeepFirstError(failureError, releaseError);
                }
                KeepFirstError(failureError, commitError);
                detail << "; cycle" << cycle << "=SKIP(commit_error:" << commitError
                       << ",cleanup:" << (released ? "ok" : "FAILED") << ")";
                resourceSkip = true;
                allCyclesPass = false;
                break;
            }
            repeatLedger.OnCommit(cycleCommit);
            volatile BYTE* data = static_cast<volatile BYTE*>(committed);
            SIZE_T pages = 0;
            for (SIZE_T offset = 0; offset < cycleCommit; offset += cycleInfo.dwPageSize) {
                data[offset] = static_cast<BYTE>(cycle + pages);
                repeatLedger.OnTouch(cycleInfo.dwPageSize);
                ++pages;
            }
            DWORD stateError = ERROR_SUCCESS;
            const bool stateCommitted = QueryState(base, MEM_COMMIT, &stateError);
            SetLastError(ERROR_SUCCESS);
            const bool decommitted = VirtualFree(base, cycleCommit, MEM_DECOMMIT) != FALSE;
            const DWORD decommitError = decommitted ? ERROR_SUCCESS : CaptureApiError();
            if (decommitted) {
                repeatLedger.OnDecommit(cycleCommit);
            }
            DWORD releaseError = ERROR_SUCCESS;
            const bool released = ReleaseRegion(base, &releaseError);
            if (released) {
                repeatLedger.OnRelease(cycleReserve);
            }
            DWORD freeStateError = ERROR_SUCCESS;
            const bool freeAfter = released && QueryState(base, MEM_FREE, &freeStateError);
            const bool zero = repeatLedger.IsZero();
            const bool cyclePass = stateCommitted && decommitted && released && freeAfter && zero;
            if (!stateCommitted) KeepFirstError(failureError, stateError);
            if (!decommitted) KeepFirstError(failureError, decommitError);
            if (!released) KeepFirstError(failureError, releaseError);
            if (!freeAfter) KeepFirstError(failureError, freeStateError);
            if (!zero) KeepFirstError(failureError, ERROR_INVALID_DATA);
            if (!cyclePass && failureError == ERROR_SUCCESS) failureError = ERROR_INVALID_DATA;
            detail << "; cycle" << cycle << "=" << (cyclePass ? "PASS" : "FAIL")
                   << "(pages_touched:" << pages << ",ledger_zero:" << (zero ? "yes" : "no")
                   << ",free_after:" << (freeAfter ? "yes" : "no") << ")";
            if (!cyclePass) {
                allCyclesPass = false;
                cleanupOk = cleanupOk && released;
                break;
            }
        }
        const TestStatus cycleStatus = allCyclesPass ? TestStatus::Pass :
            (resourceSkip && cleanupOk ? TestStatus::Skip : TestStatus::Fail);
        Record(results, "VM-04", "Three-cycle VM repeatability and cleanup",
               cycleStatus, detail.str(),
               cycleStatus == TestStatus::Pass ? ERROR_SUCCESS : failureError);
        AttachLedger(results.back(), repeatLedger);
    }

    // VM-05: commit one byte in four separated pages to verify page-granular backing
    // and that intervening pages remain reserved. Total committed memory is <= 4 pages.
    {
        BeginTestTiming();
        SYSTEM_INFO smallInfo;
        GetSystemInfo(&smallInfo);
        const SIZE_T smallReserve = 64 * kKiB;
        const SIZE_T page = smallInfo.dwPageSize;
        const size_t slots = 4;
        const SIZE_T lastPageEnd = (2 * (slots - 1) + 1) * page;
        LogicalLedger smallLedger;
        bool resourceSkip = false;
        bool smallPass = false;
        bool cleanup = true;
        DWORD phaseError = ERROR_SUCCESS;
        TrackedOStringStream detail;
        detail << "reservation_bytes=" << smallReserve << "; requested_commit_bytes_per_slot=1"
               << "; slots=" << slots << "; page_size=" << page;
        if (page == 0 || lastPageEnd > smallReserve) {
            resourceSkip = true;
            phaseError = ERROR_INVALID_PARAMETER;
            detail << "; result=SKIP(page geometry exceeds 64-KiB reservation)";
        } else {
            SetLastError(ERROR_SUCCESS);
            void* base = VirtualAlloc(NULL, smallReserve, MEM_RESERVE, PAGE_NOACCESS);
            if (!base) {
                resourceSkip = true;
                phaseError = CaptureApiError();
                detail << "; result=SKIP(reserve_error:" << phaseError << ")";
            } else {
                smallLedger.OnReserve(smallReserve);
                MEMORYSTATUSEX budget;
                ZeroMemory(&budget, sizeof(budget));
                budget.dwLength = sizeof(budget);
                const ULONGLONG minimum = 64ull * 1024ull * 1024ull + slots * page;
                SetLastError(ERROR_SUCCESS);
                const bool budgetKnown = GlobalMemoryStatusEx(&budget) != FALSE;
                const DWORD budgetError = budgetKnown ? ERROR_SUCCESS : CaptureApiError(ERROR_NOT_SUPPORTED);
                const bool enoughBudget = budgetKnown && budget.ullAvailPageFile >= minimum;
                bool committedSlots[4] = { false, false, false, false };
                if (!enoughBudget) {
                    resourceSkip = true;
                    KeepFirstError(phaseError, budgetKnown ? ERROR_NOT_ENOUGH_MEMORY : budgetError);
                    detail << "; result=SKIP(commit budget unavailable)"
                           << "; available_pagefile_bytes=" << (budgetKnown ? budget.ullAvailPageFile : 0)
                           << "; required_minimum_bytes=" << minimum;
                } else {
                    for (size_t i = 0; i < slots; ++i) {
                        const SIZE_T offset = (2 * i) * page;
                        void* address = static_cast<BYTE*>(base) + offset;
                        SetLastError(ERROR_SUCCESS);
                        void* committed = VirtualAlloc(address, 1, MEM_COMMIT, PAGE_READWRITE);
                        if (committed != address) {
                            const DWORD commitError = committed ? ERROR_INVALID_ADDRESS : CaptureApiError();
                            KeepFirstError(phaseError, commitError);
                            detail << "; slot" << i << "=COMMIT_FAILED(error:" << commitError << ")";
                            if (committed) {
                                DWORD strayReleaseError = ERROR_SUCCESS;
                                if (!ReleaseRegion(committed, &strayReleaseError)) {
                                    cleanup = false;
                                    KeepFirstError(phaseError, strayReleaseError);
                                }
                            }
                            resourceSkip = true;
                            break;
                        }
                        committedSlots[i] = true;
                        smallLedger.OnCommit(page);
                        volatile BYTE* touch = static_cast<volatile BYTE*>(committed);
                        *touch = static_cast<BYTE>(i + 1);
                        smallLedger.OnTouch(page);
                    }
                    if (!resourceSkip) {
                        bool committedVerified = true;
                        bool gapsReserved = true;
                        for (size_t i = 0; i < slots; ++i) {
                            const SIZE_T offset = (2 * i) * page;
                            MEMORY_BASIC_INFORMATION mbi;
                            SetLastError(ERROR_SUCCESS);
                            const SIZE_T got = VirtualQuery(static_cast<BYTE*>(base) + offset, &mbi, sizeof(mbi));
                            if (got != sizeof(mbi)) {
                                committedVerified = false;
                                KeepFirstError(phaseError, CaptureApiError());
                            } else if (mbi.State != MEM_COMMIT || mbi.RegionSize != page) {
                                committedVerified = false;
                                KeepFirstError(phaseError, ERROR_INVALID_DATA);
                            }
                            if (i + 1 < slots) {
                                DWORD gapError = ERROR_SUCCESS;
                                if (!QueryState(static_cast<BYTE*>(base) + (2 * i + 1) * page,
                                                MEM_RESERVE, &gapError)) {
                                    gapsReserved = false;
                                    KeepFirstError(phaseError, gapError);
                                }
                            }
                        }
                        smallPass = committedVerified && gapsReserved;
                        detail << "; committed_pages_verified=" << (committedVerified ? "yes" : "no")
                               << "; intervening_pages_reserved=" << (gapsReserved ? "yes" : "no");
                    }
                }

                for (size_t i = 0; i < slots; ++i) {
                    if (!committedSlots[i]) continue;
                    const SIZE_T offset = (2 * i) * page;
                    SetLastError(ERROR_SUCCESS);
                    if (VirtualFree(static_cast<BYTE*>(base) + offset, page, MEM_DECOMMIT)) {
                        smallLedger.OnDecommitPage(page);
                    } else {
                        cleanup = false;
                        KeepFirstError(phaseError, CaptureApiError());
                    }
                }
                DWORD releaseError = ERROR_SUCCESS;
                const bool released = ReleaseRegion(base, &releaseError);
                if (released) {
                    smallLedger.OnRelease(smallReserve);
                } else {
                    cleanup = false;
                    KeepFirstError(phaseError, releaseError);
                }
                DWORD freeStateError = ERROR_SUCCESS;
                const bool freeAfter = released && QueryState(base, MEM_FREE, &freeStateError);
                if (!freeAfter) KeepFirstError(phaseError, freeStateError);
                const bool ledgerZero = smallLedger.IsZero();
                if (!ledgerZero) KeepFirstError(phaseError, ERROR_INVALID_DATA);
                cleanup = cleanup && freeAfter && ledgerZero;
                smallPass = smallPass && cleanup;
                if (!cleanup) cleanupOk = false;
                detail << "; release=" << (released ? "success" : "failed")
                       << "; free_after_release=" << (freeAfter ? "yes" : "no")
                       << "; ledger_zero=" << (ledgerZero ? "yes" : "no")
                       << "; ledger_reserved_bytes=" << smallLedger.reservedBytes
                       << "; ledger_committed_bytes=" << smallLedger.committedBytes
                       << "; ledger_touched_bytes=" << smallLedger.touchedBytes
                       << "; ledger_touched_pages=" << smallLedger.touchedPages
                       << "; ledger_outstanding_allocations=" << smallLedger.outstandingAllocations;
            }
        }
        const TestStatus status = smallPass ? TestStatus::Pass :
            (resourceSkip && cleanup ? TestStatus::Skip : TestStatus::Fail);
        if (status == TestStatus::Fail && phaseError == ERROR_SUCCESS)
            phaseError = ERROR_INVALID_DATA;
        Record(results, "VM-05", "Small-block page-granularity backing",
               status, detail.str(), status == TestStatus::Pass ? ERROR_SUCCESS : phaseError);
        AttachLedger(results.back(), smallLedger);
    }

    return cleanupOk;
}

bool RunVmApiErrorSelfTest(TrackedVector<TestResult>& results) {
    BeginTestTiming();
    const SIZE_T reserveBytes = 64 * kKiB;
    LogicalLedger ledger;

    // Invalid zero-sized reserve: capture the originating VirtualAlloc error
    // before attempting cleanup or any other Win32 call.
    SetLastError(ERROR_SUCCESS);
    void* zeroSizeAllocation = VirtualAlloc(NULL, 0, MEM_RESERVE, PAGE_NOACCESS);
    const bool zeroSizeUnexpectedlySucceeded = zeroSizeAllocation != NULL;
    const DWORD zeroSizeAllocError = zeroSizeUnexpectedlySucceeded
        ? ERROR_SUCCESS : CaptureApiError();
    bool zeroSizeCleanup = true;
    if (zeroSizeAllocation) {
        ledger.OnReserve(0);
        zeroSizeCleanup = ReleaseRegion(zeroSizeAllocation);
        if (zeroSizeCleanup) ledger.OnRelease(0);
    }
    const bool zeroSizeErrorCorrect = !zeroSizeUnexpectedlySucceeded &&
        zeroSizeAllocError == ERROR_INVALID_PARAMETER && zeroSizeCleanup;

    if (!zeroSizeErrorCorrect) {
        TrackedOStringStream detail;
        detail << "zero_size_virtualalloc_error=" << zeroSizeAllocError
               << "; expected_zero_size_virtualalloc_error=" << ERROR_INVALID_PARAMETER
               << "; zero_size_error_correct=no"
               << "; zero_size_unexpectedly_succeeded=" << (zeroSizeUnexpectedlySucceeded ? "yes" : "no")
               << "; zero_size_cleanup=" << (zeroSizeCleanup ? "success" : "failed")
               << "; ledger_zero=" << (ledger.IsZero() ? "yes" : "no");
        Record(results, "MEM-05", "VM API error capture and recovery self-test",
               TestStatus::Fail, detail.str(),
               zeroSizeAllocError == ERROR_SUCCESS ? ERROR_INVALID_DATA : zeroSizeAllocError);
        AttachLedger(results.back(), ledger);
        return false;
    }

    SetLastError(ERROR_SUCCESS);
    void* base = VirtualAlloc(NULL, reserveBytes, MEM_RESERVE, PAGE_NOACCESS);
    if (!base) {
        const DWORD reserveError = CaptureApiError();
        TrackedOStringStream detail;
        detail << "could_not_reserve=" << reserveBytes
               << "; reservation_error=" << reserveError
               << "; zero_size_virtualalloc_error=" << zeroSizeAllocError
               << "; zero_size_error_correct=" << (zeroSizeErrorCorrect ? "yes" : "no")
               << "; zero_size_unexpectedly_succeeded=" << (zeroSizeUnexpectedlySucceeded ? "yes" : "no")
               << "; zero_size_cleanup=" << (zeroSizeCleanup ? "success" : "failed");
        Record(results, "MEM-05", "VM API error capture and recovery self-test",
               TestStatus::Skip, detail.str(), reserveError);
        AttachLedger(results.back(), ledger);
        return true;
    }

    ledger.OnReserve(reserveBytes);
    SetLastError(ERROR_SUCCESS);
    const bool invalidReleaseUnexpectedlySucceeded =
        VirtualFree(base, 1, MEM_RELEASE) != FALSE;
    const DWORD invalidReleaseError = invalidReleaseUnexpectedlySucceeded
        ? ERROR_SUCCESS : CaptureApiError();

    bool reservationPreserved = false;
    DWORD preserveError = ERROR_SUCCESS;
    if (!invalidReleaseUnexpectedlySucceeded)
        reservationPreserved = QueryState(base, MEM_RESERVE, &preserveError);
    else
        ledger.OnRelease(reserveBytes);

    DWORD invariantError = ERROR_SUCCESS;
    const bool freeStateUnexpectedlyMatched = QueryState(base, MEM_FREE, &invariantError);
    const bool stateMismatchMappedToInvalidData =
        !freeStateUnexpectedlyMatched && invariantError == ERROR_INVALID_DATA;

    DWORD cleanupError = ERROR_SUCCESS;
    bool released = true;
    if (!invalidReleaseUnexpectedlySucceeded) {
        released = ReleaseRegion(base, &cleanupError);
        if (released) ledger.OnRelease(reserveBytes);
    }
    DWORD freeAfterError = ERROR_SUCCESS;
    const bool freeAfter = released && QueryState(base, MEM_FREE, &freeAfterError);
    const bool ledgerZero = ledger.IsZero();

    const bool pass = zeroSizeErrorCorrect &&
        !invalidReleaseUnexpectedlySucceeded &&
        invalidReleaseError == ERROR_INVALID_PARAMETER &&
        reservationPreserved && stateMismatchMappedToInvalidData &&
        released && freeAfter && ledgerZero;
    DWORD failureError = ERROR_SUCCESS;
    if (!zeroSizeErrorCorrect)
        KeepFirstError(failureError, zeroSizeAllocError == ERROR_SUCCESS
            ? ERROR_INVALID_DATA : zeroSizeAllocError);
    if (invalidReleaseUnexpectedlySucceeded)
        KeepFirstError(failureError, ERROR_INVALID_DATA);
    else if (invalidReleaseError != ERROR_INVALID_PARAMETER)
        KeepFirstError(failureError, invalidReleaseError);
    if (!reservationPreserved) KeepFirstError(failureError, preserveError);
    if (!stateMismatchMappedToInvalidData) KeepFirstError(failureError, invariantError);
    if (!released) KeepFirstError(failureError, cleanupError);
    if (!freeAfter) KeepFirstError(failureError, freeAfterError);
    if (!ledgerZero) KeepFirstError(failureError, ERROR_INVALID_DATA);

    TrackedOStringStream detail;
    detail << "zero_size_virtualalloc_error=" << zeroSizeAllocError
           << "; expected_zero_size_virtualalloc_error=" << ERROR_INVALID_PARAMETER
           << "; zero_size_error_correct=" << (zeroSizeErrorCorrect ? "yes" : "no")
           << "; zero_size_unexpectedly_succeeded=" << (zeroSizeUnexpectedlySucceeded ? "yes" : "no")
           << "; zero_size_cleanup=" << (zeroSizeCleanup ? "success" : "failed")
           << "; reservation_bytes=" << reserveBytes
           << "; invalid_mem_release_size=1"
           << "; invalid_release_unexpectedly_succeeded="
           << (invalidReleaseUnexpectedlySucceeded ? "yes" : "no")
           << "; invalid_release_error=" << invalidReleaseError
           << "; expected_invalid_parameter_error=" << ERROR_INVALID_PARAMETER
           << "; reservation_preserved_after_failed_release=" << (reservationPreserved ? "yes" : "no")
           << "; state_invariant_error=" << invariantError
           << "; state_mismatch_mapped_to_invalid_data=" << (stateMismatchMappedToInvalidData ? "yes" : "no")
           << "; cleanup_release=" << (released ? "success" : "failed")
           << "; free_after_cleanup=" << (freeAfter ? "yes" : "no")
           << "; ledger_zero=" << (ledgerZero ? "yes" : "no")
           << "; ledger_reserved_bytes=" << ledger.reservedBytes
           << "; ledger_outstanding_allocations=" << ledger.outstandingAllocations;
    Record(results, "MEM-05", "VM API error capture and recovery self-test",
           pass ? TestStatus::Pass : TestStatus::Fail, detail.str(),
           pass ? ERROR_SUCCESS : (failureError == ERROR_SUCCESS ? ERROR_INVALID_DATA : failureError));
    AttachLedger(results.back(), ledger);
    return pass;
}
