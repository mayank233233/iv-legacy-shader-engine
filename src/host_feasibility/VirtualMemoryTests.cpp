#include "HarnessTypes.h"
#include <vector>
#include <sstream>
#include <algorithm>

namespace {
const SIZE_T kKiB = 1024;
const SIZE_T kMiB = 1024 * 1024;
const SIZE_T kMaxOwnedVa = 32 * kMiB;
const SIZE_T kMaxCommitted = 4 * kMiB;
const SIZE_T kFragmentBlock = 64 * kKiB;
const size_t kFragmentBlocks = 256;
static_assert(kFragmentBlock * kFragmentBlocks + 1 * kMiB <= kMaxOwnedVa,
              "Fragmentation phase exceeds the 32-MiB VA safety cap");
static_assert(kMaxCommitted <= 4 * kMiB,
              "Commit phase exceeds the 4-MiB safety cap");

void Record(std::vector<TestResult>& out, const char* id, const char* name,
            TestStatus status, const std::string& detail, DWORD error = ERROR_SUCCESS) {
    TestResult r;
    r.id = id; r.name = name; r.status = status; r.detail = detail; r.win32_error = error;
    out.push_back(r);
}

bool QueryState(const void* address, DWORD expected) {
    MEMORY_BASIC_INFORMATION mbi;
    SIZE_T n = VirtualQuery(address, &mbi, sizeof(mbi));
    return n == sizeof(mbi) && mbi.State == expected;
}

bool ReleaseRegion(void* base) {
    return base == NULL || VirtualFree(base, 0, MEM_RELEASE) != FALSE;
}

std::string SizeText(SIZE_T bytes) {
    std::ostringstream s;
    s << bytes << " bytes";
    return s.str();
}
}

bool RunVirtualMemoryTests(std::vector<TestResult>& results) {
    bool cleanupOk = true;

    // VM-01: independent reservation probes. At most one probe reservation exists at a time.
    const SIZE_T sizes[] = { 1 * kMiB, 4 * kMiB, 16 * kMiB };
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        const SIZE_T requested = sizes[i];
        SetLastError(ERROR_SUCCESS);
        void* base = VirtualAlloc(NULL, requested, MEM_RESERVE, PAGE_NOACCESS);
        if (!base) {
            const DWORD e = GetLastError();
            std::ostringstream d; d << "Reserve " << SizeText(requested)
                << " unavailable; recorded without retry. No allocation was retained.";
            Record(results, i == 0 ? "VM-01A" : (i == 1 ? "VM-01B" : "VM-01C"),
                   "Reserve/release size probe", TestStatus::Skip, d.str(), e);
            continue;
        }
        const bool aligned = (reinterpret_cast<uintptr_t>(base) % 65536u) == 0;
        const bool reserved = QueryState(base, MEM_RESERVE);
        const bool released = ReleaseRegion(base);
        const bool freeAfter = released && QueryState(base, MEM_FREE);
        const bool pass = aligned && reserved && released && freeAfter;
        std::ostringstream d;
        d << "requested=" << requested << "; returned_base=0x" << std::hex
          << reinterpret_cast<uintptr_t>(base) << std::dec
          << "; allocation_granularity_aligned=" << (aligned ? "yes" : "no")
          << "; state_reserved=" << (reserved ? "yes" : "no")
          << "; release=" << (released ? "success" : "failed")
          << "; state_free_after_release=" << (freeAfter ? "yes" : "no");
        Record(results, i == 0 ? "VM-01A" : (i == 1 ? "VM-01B" : "VM-01C"),
               "Reserve/release size probe", pass ? TestStatus::Pass : TestStatus::Fail,
               d.str(), pass ? ERROR_SUCCESS : GetLastError());
        if (!released) cleanupOk = false;
    }

    // VM-02: one 4-MiB reservation, fully committed and touched, decommitted, then released.
    void* region = VirtualAlloc(NULL, kMaxCommitted, MEM_RESERVE, PAGE_NOACCESS);
    if (!region) {
        Record(results, "VM-02", "Commit/touch/decommit lifecycle", TestStatus::Skip,
               "Could not reserve 4-MiB test region; phase safely skipped.", GetLastError());
    } else {
        const SIZE_T page = []() -> SIZE_T { SYSTEM_INFO si; GetSystemInfo(&si); return si.dwPageSize; }();
        void* committed = VirtualAlloc(region, kMaxCommitted, MEM_COMMIT, PAGE_READWRITE);
        if (!committed) {
            const DWORD e = GetLastError();
            const bool released = ReleaseRegion(region);
            if (!released) cleanupOk = false;
            Record(results, "VM-02", "Commit/touch/decommit lifecycle", TestStatus::Skip,
                   std::string("Commit of 4-MiB test region unavailable; reservation cleanup=") +
                   (released ? "verified" : "FAILED"), e);
        } else {
            volatile BYTE* bytes = static_cast<volatile BYTE*>(committed);
            SIZE_T touched = 0;
            for (SIZE_T offset = 0; offset < kMaxCommitted; offset += page) {
                bytes[offset] = static_cast<BYTE>((offset / page) & 0xff);
                ++touched;
            }
            const bool committedState = QueryState(region, MEM_COMMIT);
            const bool decommitted = VirtualFree(region, kMaxCommitted, MEM_DECOMMIT) != FALSE;
            const bool reservedAfter = decommitted && QueryState(region, MEM_RESERVE);
            const bool released = ReleaseRegion(region);
            const bool freeAfter = released && QueryState(region, MEM_FREE);
            const bool pass = committedState && decommitted && reservedAfter && released && freeAfter;
            std::ostringstream d;
            d << "reserved=" << kMaxCommitted << "; committed_and_touched=" << kMaxCommitted
              << "; page_size=" << page << "; pages_touched=" << touched
              << "; committed_state_verified=" << (committedState ? "yes" : "no")
              << "; decommit=" << (decommitted ? "success" : "failed")
              << "; reserved_after_decommit=" << (reservedAfter ? "yes" : "no")
              << "; release=" << (released ? "success" : "failed")
              << "; free_after_release=" << (freeAfter ? "yes" : "no");
            Record(results, "VM-02", "Commit/touch/decommit lifecycle",
                   pass ? TestStatus::Pass : TestStatus::Fail, d.str(),
                   pass ? ERROR_SUCCESS : GetLastError());
            if (!released) cleanupOk = false;
        }
    }

    // VM-03: deterministic 256 x 64-KiB reservation pattern (16 MiB total).
    // Commit is deliberately omitted here; this phase measures VA fragmentation only.
    std::vector<void*> blocks(kFragmentBlocks, NULL);
    size_t reservedCount = 0;
    DWORD reserveError = ERROR_SUCCESS;
    for (size_t i = 0; i < kFragmentBlocks; ++i) {
        blocks[i] = VirtualAlloc(NULL, kFragmentBlock, MEM_RESERVE, PAGE_NOACCESS);
        if (!blocks[i]) { reserveError = GetLastError(); break; }
        ++reservedCount;
    }

    if (reservedCount != kFragmentBlocks) {
        for (size_t i = reservedCount; i > 0; --i) {
            if (!ReleaseRegion(blocks[i - 1])) cleanupOk = false;
        }
        std::ostringstream d;
        d << "Could reserve " << reservedCount << "/" << kFragmentBlocks
          << " blocks (64 KiB each); partial pattern cleaned up. No retry.";
        Record(results, "VM-03", "Deterministic reservation fragmentation",
               cleanupOk ? TestStatus::Skip : TestStatus::Fail, d.str(), reserveError);
    } else {
        size_t releasedAlternating = 0;
        for (size_t i = 0; i < kFragmentBlocks; i += 2) {
            if (ReleaseRegion(blocks[i])) { blocks[i] = NULL; ++releasedAlternating; }
            else cleanupOk = false;
        }

        // A 1-MiB reservation is a bounded observation, not a requirement that it land in a hole.
        void* larger = VirtualAlloc(NULL, 1 * kMiB, MEM_RESERVE, PAGE_NOACCESS);
        const DWORD largerError = larger ? ERROR_SUCCESS : GetLastError();
        MEMORY_BASIC_INFORMATION largest;
        ZeroMemory(&largest, sizeof(largest));
        SIZE_T largestFree = 0;
        SYSTEM_INFO si; GetSystemInfo(&si);
        uintptr_t cursor = reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress);
        const uintptr_t end = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);
        bool walkOk = true;
        while (cursor <= end) {
            MEMORY_BASIC_INFORMATION mbi;
            if (!VirtualQuery(reinterpret_cast<LPCVOID>(cursor), &mbi, sizeof(mbi)) || !mbi.RegionSize) {
                walkOk = false; break;
            }
            uintptr_t b = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
            if (mbi.RegionSize > UINTPTR_MAX - b || b + mbi.RegionSize <= cursor) {
                walkOk = false; break;
            }
            if (mbi.State == MEM_FREE && mbi.RegionSize > largestFree) largestFree = mbi.RegionSize;
            cursor = b + mbi.RegionSize;
        }

        bool largerReleased = ReleaseRegion(larger);
        if (!largerReleased) cleanupOk = false;
        for (size_t i = kFragmentBlocks; i > 0; --i) {
            if (blocks[i - 1] && !ReleaseRegion(blocks[i - 1])) cleanupOk = false;
        }
        bool pass = cleanupOk && walkOk && releasedAlternating == (kFragmentBlocks / 2) &&
                    (!larger || largerReleased);
        std::ostringstream d;
        d << "blocks_reserved=" << reservedCount << "; block_size=" << kFragmentBlock
          << "; reserved_total=" << (reservedCount * kFragmentBlock)
          << "; alternating_blocks_released=" << releasedAlternating
          << "; 1MiB_probe=" << (larger ? "reserved" : "unavailable")
          << "; 1MiB_probe_win32_error=" << largerError
          << "; largest_free_region_after_holes=" << largestFree
          << "; VA_walk_complete=" << (walkOk ? "yes" : "no")
          << "; all_remaining_reservations_released=" << (cleanupOk ? "yes" : "no");
        Record(results, "VM-03", "Deterministic reservation fragmentation",
               pass ? TestStatus::Pass : TestStatus::Fail, d.str(),
               pass ? ERROR_SUCCESS : (largerError ? largerError : GetLastError()));
    }

    return cleanupOk;
}
