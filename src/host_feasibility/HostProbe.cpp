#include "HarnessTypes.h"
#include <psapi.h>
#include <winternl.h>
#include <stdint.h>
#include <sstream>
#include <iomanip>

typedef LONG (WINAPI *RtlGetVersionFn)(LPOSVERSIONINFOW);

ProbeData::ProbeData() : os_major(0), os_minor(0), os_build(0), os_platform(0),
    os_service_pack_major(0), os_service_pack_minor(0), wow64(FALSE),
    wow64_known(false), memory_known(false), pe_machine(0), pe_magic(0),
    pe_characteristics(0), pe_valid(false), large_address_aware(false),
    va_free(0), va_reserved(0), va_committed(0), largest_free(0),
    region_count(0), free_regions(0), reserved_regions(0), committed_regions(0),
    va_complete(false), va_error(ERROR_SUCCESS) {
    ZeroMemory(&process_info, sizeof(process_info));
    ZeroMemory(&native_info, sizeof(native_info));
    ZeroMemory(&memory, sizeof(memory));
    memory.dwLength = sizeof(memory);
}

static void AddResult(TrackedVector<TestResult>& results, const char* id,
                      const char* name, TestStatus status, const TrackedString& detail,
                      DWORD error = ERROR_SUCCESS) {
    TestResult r; r.id=id; r.name=name; r.status=status; r.detail=detail; r.win32_error=error;
    FinishTestTiming(r);
    results.push_back(r);
}

static bool IsReadableImageRange(const BYTE* address, SIZE_T length) {
    const uintptr_t begin = reinterpret_cast<uintptr_t>(address);
    if (!length || length > UINTPTR_MAX - begin) return false;
    const uintptr_t end = begin + length;
    uintptr_t cursor = begin;
    while (cursor < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(reinterpret_cast<LPCVOID>(cursor), &mbi, sizeof(mbi)) != sizeof(mbi) ||
            mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD)) return false;
        const DWORD protection = mbi.Protect & 0xff;
        const bool readable = protection == PAGE_READONLY ||
            protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
            protection == PAGE_EXECUTE_READ || protection == PAGE_EXECUTE_READWRITE ||
            protection == PAGE_EXECUTE_WRITECOPY;
        if (!readable) return false;
        const uintptr_t regionBase = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        if (mbi.RegionSize > UINTPTR_MAX - regionBase) return false;
        const uintptr_t regionEnd = regionBase + mbi.RegionSize;
        if (regionEnd <= cursor) return false;
        cursor = regionEnd < end ? regionEnd : end;
    }
    return cursor == end;
}

static bool ReadOwnPe(ProbeData& out) {
    HMODULE module = GetModuleHandleW(NULL);
    if (!module) return false;
    const BYTE* base = reinterpret_cast<const BYTE*>(module);
    if (!IsReadableImageRange(base, sizeof(IMAGE_DOS_HEADER))) return false;
    const IMAGE_DOS_HEADER* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        static_cast<uint32_t>(dos->e_lfanew) > 0x100000) return false;

    const uintptr_t baseAddress = reinterpret_cast<uintptr_t>(base);
    const uintptr_t ntOffset = static_cast<uint32_t>(dos->e_lfanew);
    const SIZE_T fixedNtBytes = sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER);
    if (ntOffset > UINTPTR_MAX - baseAddress) return false;
    const BYTE* ntAddress = reinterpret_cast<const BYTE*>(baseAddress + ntOffset);
    if (!IsReadableImageRange(ntAddress, fixedNtBytes)) return false;
    const DWORD signature = *reinterpret_cast<const DWORD*>(ntAddress);
    if (signature != IMAGE_NT_SIGNATURE) return false;
    const IMAGE_FILE_HEADER* file = reinterpret_cast<const IMAGE_FILE_HEADER*>(
        ntAddress + sizeof(DWORD));
    out.pe_machine = file->Machine;
    out.pe_characteristics = file->Characteristics;
    const BYTE* optional = ntAddress + fixedNtBytes;
    if (file->SizeOfOptionalHeader < sizeof(WORD) ||
        !IsReadableImageRange(optional, sizeof(WORD))) return false;
    out.pe_magic = *reinterpret_cast<const WORD*>(optional);
    out.pe_valid = (out.pe_machine == IMAGE_FILE_MACHINE_I386 &&
                    out.pe_magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC);
    out.large_address_aware =
        (out.pe_characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;
    return out.pe_valid;
}

static void SnapshotAddressSpace(ProbeData& out) {
    const uintptr_t first = reinterpret_cast<uintptr_t>(out.process_info.lpMinimumApplicationAddress);
    const uintptr_t last = reinterpret_cast<uintptr_t>(out.process_info.lpMaximumApplicationAddress);
    uint64_t cursor = static_cast<uint64_t>(first);
    const uint64_t end = static_cast<uint64_t>(last);
    while (cursor <= end) {
        MEMORY_BASIC_INFORMATION mbi;
        SIZE_T got = VirtualQuery(reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(cursor)),
                                  &mbi, sizeof(mbi));
        if (!got || !mbi.RegionSize) {
            out.va_error = GetLastError();
            out.va_complete = false;
            return;
        }
        const uint64_t base = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        const uint64_t size = static_cast<uint64_t>(mbi.RegionSize);
        if (base > UINT64_MAX - size || base + size <= cursor) {
            out.va_error = ERROR_ARITHMETIC_OVERFLOW;
            out.va_complete = false;
            return;
        }
        ++out.region_count;
        if (mbi.State == MEM_FREE) {
            ++out.free_regions; out.va_free += size;
            if (size > out.largest_free) out.largest_free = size;
        } else if (mbi.State == MEM_RESERVE) {
            ++out.reserved_regions; out.va_reserved += size;
        } else if (mbi.State == MEM_COMMIT) {
            ++out.committed_regions; out.va_committed += size;
        }
        cursor = base + size;
    }
    out.va_complete = true;
}

bool CollectProbe(ProbeData& out, TrackedVector<TestResult>& results) {
    GetSystemInfo(&out.process_info);
    GetNativeSystemInfo(&out.native_info);

    BeginTestTiming();
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    RtlGetVersionFn rtl = ntdll ? reinterpret_cast<RtlGetVersionFn>(
        GetProcAddress(ntdll, "RtlGetVersion")) : NULL;
    if (rtl) {
        OSVERSIONINFOEXW vi; ZeroMemory(&vi, sizeof(vi)); vi.dwOSVersionInfoSize=sizeof(vi);
        if (rtl(reinterpret_cast<LPOSVERSIONINFOW>(&vi)) == 0) {
            out.os_major=vi.dwMajorVersion; out.os_minor=vi.dwMinorVersion;
            out.os_build=vi.dwBuildNumber; out.os_platform=vi.dwPlatformId;
            out.os_service_pack_major=vi.wServicePackMajor;
            out.os_service_pack_minor=vi.wServicePackMinor;
            AddResult(results,"P-OS","OS version",TestStatus::Pass,"RtlGetVersion");
        } else AddResult(results,"P-OS","OS version",TestStatus::Skip,"RtlGetVersion failed");
    } else AddResult(results,"P-OS","OS version",TestStatus::Skip,"RtlGetVersion unavailable");

    typedef BOOL (WINAPI *IsWow64ProcessFn)(HANDLE,PBOOL);
    IsWow64ProcessFn wow = reinterpret_cast<IsWow64ProcessFn>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process"));
    if (wow && wow(GetCurrentProcess(), &out.wow64)) out.wow64_known=true;

    wchar_t path[MAX_PATH];
    DWORD path_len=GetModuleFileNameW(NULL,path,MAX_PATH);
    if (path_len && path_len < MAX_PATH) {
        int n=WideCharToMultiByte(CP_UTF8,0,path,-1,NULL,0,NULL,NULL);
        if(n>1) { TrackedVector<char> b(n); WideCharToMultiByte(CP_UTF8,0,path,-1,&b[0],n,NULL,NULL); out.executable_path=&b[0]; }
    }

    BeginTestTiming();
    bool pe=ReadOwnPe(out);
    AddResult(results,"P-PE","Executable PE identity",pe?TestStatus::Pass:TestStatus::Fail,
        pe ? (out.large_address_aware ? "PE32 I386; LARGE_ADDRESS_AWARE=1" :
                                      "PE32 I386; LARGE_ADDRESS_AWARE=0") :
             "Own executable is not a valid PE32 I386 image");

    BeginTestTiming();
    SnapshotAddressSpace(out);
    AddResult(results,"P-VA","VirtualQuery address-space walk",
        out.va_complete?TestStatus::Pass:TestStatus::Fail,
        out.va_complete?"Completed process application-address range":"VirtualQuery walk failed",
        out.va_error);

    BeginTestTiming();
    out.memory.dwLength=sizeof(out.memory);
    out.memory_known = GlobalMemoryStatusEx(&out.memory) != FALSE;
    if (out.memory_known) AddResult(results,"P-MEM","System memory counters",TestStatus::Pass,
        "GlobalMemoryStatusEx");
    else AddResult(results,"P-MEM","System memory counters",TestStatus::Fail,
        "GlobalMemoryStatusEx failed",GetLastError());

    return pe && out.va_complete && out.memory_known;
}
