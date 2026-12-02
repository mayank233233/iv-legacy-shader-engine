#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" void UnwindLeafBody();
extern "C" void UnwindBasicStart();
extern "C" void UnwindBasicAfterPushRbp();
extern "C" void UnwindBasicAfterPushRbx();
extern "C" void UnwindBasicAfterAlloc();
extern "C" void UnwindBasicBody();
extern "C" void UnwindBasicEpilogStart();
extern "C" void UnwindBasicAfterAdd();
extern "C" void UnwindBasicAfterPopRbx();
extern "C" void UnwindBasicAfterPopRbp();
extern "C" void UnwindComplexBody();

namespace {

constexpr DWORD64 kSavedRbp = 0x1111222233334444ull;
constexpr DWORD64 kSavedRbx = 0x5555666677778888ull;
constexpr DWORD64 kSavedR12 = 0x9999AAAABBBBCCCCull;
constexpr DWORD64 kSavedR13 = 0xDDDDEEEEFFFF0001ull;
constexpr DWORD64 kBadRegister = 0xBAD0BAD0BAD0BAD0ull;
constexpr DWORD64 kReturnMarker = 0x123456789ABCDEF0ull;

unsigned g_failures = 0;

DWORD64 Address(const void* value) {
    return static_cast<DWORD64>(reinterpret_cast<std::uintptr_t>(value));
}

DWORD64 AlignUp16(DWORD64 value) {
    return (value + 15ull) & ~15ull;
}

void Store64(DWORD64 address, DWORD64 value) {
    std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(address)),
                &value, sizeof(value));
}

void StoreM128(DWORD64 address, const M128A& value) {
    std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(address)),
                &value, sizeof(value));
}

void InitializeContext(CONTEXT& context, DWORD64 controlPc, DWORD64 rsp) {
    std::memset(&context, 0, sizeof(context));
    context.ContextFlags = CONTEXT_FULL;
    context.Rip = controlPc;
    context.Rsp = rsp;
    context.Rbp = kBadRegister;
    context.Rbx = kBadRegister;
    context.R12 = kBadRegister;
    context.R13 = kBadRegister;
    for (unsigned i = 0; i < 16; ++i) {
        context.FltSave.XmmRegisters[i].Low = kBadRegister;
        context.FltSave.XmmRegisters[i].High = static_cast<LONGLONG>(kBadRegister);
    }
}

bool ApplyNativeVirtualUnwind(DWORD64 controlPc, CONTEXT& context,
                              bool expectFunctionEntry) {
    DWORD64 imageBase = 0;
    PRUNTIME_FUNCTION functionEntry =
        RtlLookupFunctionEntry(controlPc, &imageBase, nullptr);
    if (expectFunctionEntry != (functionEntry != nullptr)) {
        return false;
    }

    if (functionEntry != nullptr) {
        const DWORD64 begin = imageBase + functionEntry->BeginAddress;
        const DWORD64 end = imageBase + functionEntry->EndAddress;
        if (controlPc < begin || controlPc >= end) {
            return false;
        }
    } else {
        imageBase = Address(GetModuleHandleW(nullptr));
    }

    PVOID handlerData = nullptr;
    DWORD64 establisherFrame = 0;
    (void)RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, controlPc,
                           functionEntry, &context, &handlerData,
                           &establisherFrame, nullptr);
    return true;
}

bool ParentFrameMatches(const CONTEXT& context, DWORD64 callerRsp,
                        DWORD64 returnRip, DWORD64 expectedRbp,
                        DWORD64 expectedRbx) {
    return context.Rip == returnRip &&
           context.Rsp == callerRsp + sizeof(DWORD64) &&
           context.Rbp == expectedRbp &&
           context.Rbx == expectedRbx;
}

void Check(const char* id, bool passed, const char* detail) {
    std::printf("%s %s: %s\n", passed ? "PASS" : "FAIL", id, detail);
    if (!passed) {
        ++g_failures;
    }
}

bool RunLeafFrame() {
    alignas(16) std::array<std::uint8_t, 0x400> stack{};
    const DWORD64 rsp = AlignUp16(Address(stack.data() + 0x80)) + 8;
    Store64(rsp, kReturnMarker);

    CONTEXT context{};
    InitializeContext(context, Address(&UnwindLeafBody), rsp);
    context.Rbp = kSavedRbp;
    context.Rbx = kSavedRbx;

    return ApplyNativeVirtualUnwind(Address(&UnwindLeafBody), context, false) &&
           context.Rip == kReturnMarker &&
           context.Rsp == rsp + sizeof(DWORD64) &&
           context.Rbp == kSavedRbp &&
           context.Rbx == kSavedRbx;
}

struct BasicStack {
    alignas(16) std::array<std::uint8_t, 0x1000> bytes{};
    DWORD64 bodyRsp = 0;
    DWORD64 callerRsp = 0;

    BasicStack() {
        bodyRsp = AlignUp16(Address(bytes.data() + 0x100));
        callerRsp = bodyRsp + 0x58;
        Store64(bodyRsp + 0x48, kSavedRbx);
        Store64(bodyRsp + 0x50, kSavedRbp);
        Store64(callerRsp, kReturnMarker);
    }
};

bool RunBasicBodyFrame() {
    BasicStack stack;
    CONTEXT context{};
    InitializeContext(context, Address(&UnwindBasicBody), stack.bodyRsp);
    context.Rbp = stack.bodyRsp + 0x20;
    context.Rbx = kBadRegister;

    return ApplyNativeVirtualUnwind(Address(&UnwindBasicBody), context, true) &&
           ParentFrameMatches(context, stack.callerRsp, kReturnMarker,
                              kSavedRbp, kSavedRbx);
}

bool RunBasicControlPc(const BasicStack& stack, DWORD64 controlPc, DWORD64 currentRsp,
                       DWORD64 currentRbp, DWORD64 currentRbx) {
    CONTEXT context{};
    InitializeContext(context, controlPc, currentRsp);
    context.Rbp = currentRbp;
    context.Rbx = currentRbx;

    return ApplyNativeVirtualUnwind(controlPc, context, true) &&
           ParentFrameMatches(context, stack.callerRsp, kReturnMarker,
                              kSavedRbp, kSavedRbx);
}

bool ContainsUnwindOpcode(PRUNTIME_FUNCTION entry, DWORD64 imageBase,
                          std::uint8_t wantedOpcode) {
    if (entry == nullptr) {
        return false;
    }

    const auto* info = reinterpret_cast<const std::uint8_t*>(
        static_cast<std::uintptr_t>(imageBase + entry->UnwindData));
    if ((info[0] & 0x07u) != 1u) {
        return false;
    }

    const std::size_t count = info[2];
    std::size_t slotIndex = 0;
    bool found = false;
    while (slotIndex < count) {
        std::uint16_t slot = 0;
        std::memcpy(&slot, info + 4 + slotIndex * sizeof(slot), sizeof(slot));
        const std::uint8_t opcode = static_cast<std::uint8_t>((slot >> 8) & 0x0Fu);
        const std::uint8_t opInfo = static_cast<std::uint8_t>((slot >> 12) & 0x0Fu);
        if (opcode == wantedOpcode) {
            found = true;
        }

        std::size_t slotsUsed = 1;
        switch (opcode) {
        case 1: // UWOP_ALLOC_LARGE
            slotsUsed = opInfo == 0 ? 2 : 3;
            break;
        case 4: // UWOP_SAVE_NONVOL
        case 8: // UWOP_SAVE_XMM128
            slotsUsed = 2;
            break;
        case 5: // UWOP_SAVE_NONVOL_FAR
        case 9: // UWOP_SAVE_XMM128_FAR
            slotsUsed = 3;
            break;
        default:
            slotsUsed = 1;
            break;
        }

        if (slotIndex + slotsUsed > count) {
            return false;
        }
        slotIndex += slotsUsed;
    }
    return found;
}

bool RunComplexFrame() {
    // Keep this >1-MiB synthetic guest stack on the heap, not the process stack.
    std::vector<std::uint8_t> stack(0x112000);
    const DWORD64 bodyRsp = AlignUp16(Address(stack.data() + 0x100));
    const DWORD64 callerRsp = bodyRsp + 0x110018;

    const M128A savedXmm6{0x0123456789ABCDEFull,
                          static_cast<LONGLONG>(0x1029384756ABCDEFll)};
    const M128A savedXmm7{0xFEDCBA9876543210ull,
                          static_cast<LONGLONG>(0x8877665544332211ull)};

    Store64(bodyRsp + 0x100, kSavedR12);
    Store64(bodyRsp + 0x80000, kSavedR13);
    StoreM128(bodyRsp + 0x300, savedXmm6);
    StoreM128(bodyRsp + 0x100000, savedXmm7);
    Store64(bodyRsp + 0x110008, kSavedRbx);
    Store64(bodyRsp + 0x110010, kSavedRbp);
    Store64(callerRsp, kReturnMarker);

    CONTEXT context{};
    InitializeContext(context, Address(&UnwindComplexBody), bodyRsp);
    context.Rbp = bodyRsp + 0x20;
    context.Rbx = kBadRegister;
    context.R12 = kBadRegister;
    context.R13 = kBadRegister;

    DWORD64 imageBase = 0;
    PRUNTIME_FUNCTION entry =
        RtlLookupFunctionEntry(Address(&UnwindComplexBody), &imageBase, nullptr);
    if (entry == nullptr) {
        return false;
    }

    const bool opcodePush = ContainsUnwindOpcode(entry, imageBase, 0);
    const bool opcodeAllocLarge = ContainsUnwindOpcode(entry, imageBase, 1);
    const bool opcodeSetFrame = ContainsUnwindOpcode(entry, imageBase, 3);
    const bool opcodeSaveNear = ContainsUnwindOpcode(entry, imageBase, 4);
    const bool opcodeSaveFar = ContainsUnwindOpcode(entry, imageBase, 5);
    const bool opcodeXmmNear = ContainsUnwindOpcode(entry, imageBase, 8);
    const bool opcodeXmmFar = ContainsUnwindOpcode(entry, imageBase, 9);
    const bool opcodeCoverage = opcodePush && opcodeAllocLarge && opcodeSetFrame &&
        opcodeSaveNear && opcodeSaveFar && opcodeXmmNear && opcodeXmmFar;

    const bool nativeUnwindInvoked =
        ApplyNativeVirtualUnwind(Address(&UnwindComplexBody), context, true);
    const bool parentFrameOk = nativeUnwindInvoked &&
        ParentFrameMatches(context, callerRsp, kReturnMarker, kSavedRbp, kSavedRbx);
    const bool savedGprsOk = context.R12 == kSavedR12 && context.R13 == kSavedR13;
    const bool savedXmmsOk =
        context.FltSave.XmmRegisters[6].Low == savedXmm6.Low &&
        context.FltSave.XmmRegisters[6].High == savedXmm6.High &&
        context.FltSave.XmmRegisters[7].Low == savedXmm7.Low &&
        context.FltSave.XmmRegisters[7].High == savedXmm7.High;

    // ALLOC_SMALL is emitted by the basic frame; the other operations above
    // are inspected in the large frame's actual .xdata records.
    BasicStack basic;
    DWORD64 basicImageBase = 0;
    PRUNTIME_FUNCTION basicEntry =
        RtlLookupFunctionEntry(Address(&UnwindBasicBody), &basicImageBase, nullptr);
    const bool smallAllocationOpcode =
        ContainsUnwindOpcode(basicEntry, basicImageBase, 2);

    std::printf("UNW03 detail: push=%u alloc_large=%u set_frame=%u save_near=%u save_far=%u xmm_near=%u xmm_far=%u native_unwind=%u parent=%u gprs=%u xmms=%u alloc_small=%u\n",
        opcodePush, opcodeAllocLarge, opcodeSetFrame, opcodeSaveNear, opcodeSaveFar,
        opcodeXmmNear, opcodeXmmFar, nativeUnwindInvoked, parentFrameOk,
        savedGprsOk, savedXmmsOk, smallAllocationOpcode);

    return opcodeCoverage && nativeUnwindInvoked && parentFrameOk &&
        savedGprsOk && savedXmmsOk && smallAllocationOpcode;
}

bool RunPrologAndEpilogCases() {
    BasicStack stack;
    const DWORD64 body = stack.bodyRsp;
    const DWORD64 caller = stack.callerRsp;

    const bool entry = RunBasicControlPc(stack, Address(&UnwindBasicStart), caller,
                                         kSavedRbp, kSavedRbx);
    const bool afterPushRbp = RunBasicControlPc(stack, Address(&UnwindBasicAfterPushRbp),
                                                caller - 8, kBadRegister, kSavedRbx);
    const bool afterPushRbx = RunBasicControlPc(stack, Address(&UnwindBasicAfterPushRbx),
                                                caller - 16, kBadRegister, kBadRegister);
    const bool afterAllocation = RunBasicControlPc(stack, Address(&UnwindBasicAfterAlloc),
                                                   body, kBadRegister, kBadRegister);
    const bool bodyCase = RunBasicControlPc(stack, Address(&UnwindBasicBody),
                                            body, body + 0x20, kBadRegister);
    const bool epilogStart = RunBasicControlPc(stack, Address(&UnwindBasicEpilogStart),
                                               body, body + 0x20, kBadRegister);
    const bool afterAdd = RunBasicControlPc(stack, Address(&UnwindBasicAfterAdd),
                                            body + 0x48, body + 0x20, kBadRegister);
    const bool afterPopRbx = RunBasicControlPc(stack, Address(&UnwindBasicAfterPopRbx),
                                               body + 0x50, body + 0x20, kSavedRbx);
    const bool afterPopRbp = RunBasicControlPc(stack, Address(&UnwindBasicAfterPopRbp),
                                               body + 0x58, kSavedRbp, kSavedRbx);

    std::printf("UNW04 detail: entry=%u after_push_rbp=%u after_push_rbx=%u after_alloc=%u body=%u epilog_start=%u after_add=%u after_pop_rbx=%u after_pop_rbp=%u\n",
        entry, afterPushRbp, afterPushRbx, afterAllocation, bodyCase,
        epilogStart, afterAdd, afterPopRbx, afterPopRbp);
    return entry && afterPushRbp && afterPushRbx && afterAllocation &&
           bodyCase && epilogStart && afterAdd && afterPopRbx && afterPopRbp;
}


// Dynamic native x64 function-table fixtures for chain and handler metadata.
// These are test-oracle records only; no guest function table is installed.
class DynamicUnwindFixture {
public:
    static constexpr std::size_t kImageSize = 0x1000;
    static constexpr ULONG kPrimaryUnwindRva = 0x200;
    static constexpr ULONG kChainUnwindRva = 0x220;
    static constexpr ULONG kSecondChainUnwindRva = 0x280;
    static constexpr ULONG kExceptionUnwindRva = 0x240;
    static constexpr ULONG kTerminationUnwindRva = 0x260;
    static constexpr ULONG kExceptionHandlerRva = 0x500;
    static constexpr ULONG kTerminationHandlerRva = 0x510;
    static constexpr DWORD kExceptionLanguageData = 0xE11ECAFEu;
    static constexpr DWORD kTerminationLanguageData = 0x7E2A1A7Eu;
    std::uint8_t* image = nullptr;
    std::array<RUNTIME_FUNCTION, 5> entries{};
    bool registered = false;

    DynamicUnwindFixture() = default;
    DynamicUnwindFixture(const DynamicUnwindFixture&) = delete;
    DynamicUnwindFixture& operator=(const DynamicUnwindFixture&) = delete;
    ~DynamicUnwindFixture() {
        if (registered) (void)RtlDeleteFunctionTable(entries.data());
        if (image != nullptr) (void)VirtualFree(image, 0, MEM_RELEASE);
    }

    static void WriteHandlerRecord(std::uint8_t* record, std::uint8_t flags,
                                   ULONG handlerRva, DWORD languageData) {
        record[0] = static_cast<std::uint8_t>(0x01u | (flags << 3));
        record[1] = 0; record[2] = 0; record[3] = 0;
        std::memcpy(record + 4, &handlerRva, sizeof(handlerRva));
        std::memcpy(record + 8, &languageData, sizeof(languageData));
    }

    bool Initialize() {
        image = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr, kImageSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
        if (image == nullptr) return false;
        std::memset(image, 0x90, kImageSize);
        image[0x10F] = 0xC3; image[0x12F] = 0xC3;
        image[0x14F] = 0xC3; image[0x16F] = 0xC3;
        image[kExceptionHandlerRva] = 0xC3;
        image[kTerminationHandlerRva] = 0xC3;

        entries[0] = {0x100, 0x110, kPrimaryUnwindRva};
        entries[1] = {0x120, 0x130, kChainUnwindRva};
        entries[2] = {0x130, 0x140, kSecondChainUnwindRva};
        entries[3] = {0x140, 0x150, kExceptionUnwindRva};
        entries[4] = {0x160, 0x170, kTerminationUnwindRva};

        std::uint8_t* primary = image + kPrimaryUnwindRva;
        primary[0] = 0x01; primary[1] = 1; primary[2] = 1; primary[3] = 0;
        primary[4] = 1; primary[5] = 0x30; // UWOP_PUSH_NONVOL RBX.

        std::uint8_t* chained = image + kChainUnwindRva;
        chained[0] = static_cast<std::uint8_t>(0x01u | (UNW_FLAG_CHAININFO << 3));
        chained[1] = 0; chained[2] = 0; chained[3] = 0;
        std::memcpy(chained + 4, &entries[0], sizeof(RUNTIME_FUNCTION));

        std::uint8_t* chainedTwice = image + kSecondChainUnwindRva;
        chainedTwice[0] = static_cast<std::uint8_t>(0x01u | (UNW_FLAG_CHAININFO << 3));
        chainedTwice[1] = 0; chainedTwice[2] = 0; chainedTwice[3] = 0;
        std::memcpy(chainedTwice + 4, &entries[1], sizeof(RUNTIME_FUNCTION));

        WriteHandlerRecord(image + kExceptionUnwindRva, UNW_FLAG_EHANDLER,
                           kExceptionHandlerRva, kExceptionLanguageData);
        WriteHandlerRecord(image + kTerminationUnwindRva, UNW_FLAG_UHANDLER,
                           kTerminationHandlerRva, kTerminationLanguageData);
        registered = RtlAddFunctionTable(
            entries.data(), static_cast<DWORD>(entries.size()), Address(image)) != FALSE;
        return registered;
    }
};

bool RunChainedInfo() {
    DynamicUnwindFixture fixture;
    if (!fixture.Initialize()) return false;
    alignas(16) std::array<std::uint8_t, 0x100> stack{};
    const DWORD64 callerRsp = AlignUp16(Address(stack.data() + 0x40));
    const DWORD64 currentRsp = callerRsp - sizeof(DWORD64);
    Store64(currentRsp, kSavedRbx);
    Store64(callerRsp, kReturnMarker);
    const DWORD64 controlPc = Address(fixture.image + 0x135);
    DWORD64 imageBase = 0;
    PRUNTIME_FUNCTION entry = RtlLookupFunctionEntry(controlPc, &imageBase, nullptr);
    const bool lookupOk = entry != nullptr && imageBase == Address(fixture.image) &&
        entry->BeginAddress == fixture.entries[2].BeginAddress &&
        entry->EndAddress == fixture.entries[2].EndAddress &&
        entry->UnwindData == fixture.entries[2].UnwindData;
    CONTEXT context{};
    InitializeContext(context, controlPc, currentRsp);
    context.Rbx = kBadRegister; context.Rbp = kSavedRbp;
    PVOID handlerData = nullptr;
    DWORD64 establisherFrame = 0;
    if (lookupOk) {
        (void)RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, controlPc,
                               entry, &context, &handlerData, &establisherFrame, nullptr);
    }
    const bool passed = lookupOk && handlerData == nullptr &&
        context.Rip == kReturnMarker && context.Rsp == callerRsp + sizeof(DWORD64) &&
        context.Rbx == kSavedRbx && context.Rbp == kSavedRbp;
    std::printf("UNW05 detail: lookup=%u unwind=%u handler_data_null=%u rbx_restored=%u rsp_restored=%u\n",
        lookupOk, passed, handlerData == nullptr,
        context.Rbx == kSavedRbx, context.Rsp == callerRsp + sizeof(DWORD64));
    return passed;
}

bool RunOneHandlerMetadataCase(DynamicUnwindFixture& fixture, std::size_t entryIndex,
                               DWORD64 controlOffset, ULONG handlerRva,
                               DWORD expectedLanguageData, DWORD handlerFlag) {
    alignas(16) std::array<std::uint8_t, 0x100> stack{};
    const DWORD64 currentRsp = AlignUp16(Address(stack.data() + 0x40));
    Store64(currentRsp, kReturnMarker);
    const DWORD64 controlPc = Address(fixture.image + controlOffset);
    DWORD64 imageBase = 0;
    PRUNTIME_FUNCTION entry = RtlLookupFunctionEntry(controlPc, &imageBase, nullptr);
    const bool entryOk = entry != nullptr && imageBase == Address(fixture.image) &&
        entry->BeginAddress == fixture.entries[entryIndex].BeginAddress;
    CONTEXT context{};
    InitializeContext(context, controlPc, currentRsp);
    PVOID handlerData = nullptr;
    DWORD64 establisherFrame = 0;
    PEXCEPTION_ROUTINE handler = nullptr;
    if (entryOk) {
        handler = RtlVirtualUnwind(handlerFlag, imageBase, controlPc,
                                   entry, &context, &handlerData, &establisherFrame, nullptr);
    }
    DWORD actualLanguageData = 0;
    if (handlerData != nullptr) {
        std::memcpy(&actualLanguageData, handlerData, sizeof(actualLanguageData));
    }
    const ULONG expectedUnwindRva = entryIndex == 3
        ? DynamicUnwindFixture::kExceptionUnwindRva
        : DynamicUnwindFixture::kTerminationUnwindRva;
    return entryOk &&
        Address(reinterpret_cast<const void*>(handler)) == Address(fixture.image + handlerRva) &&
        handlerData == fixture.image + expectedUnwindRva + 8 &&
        actualLanguageData == expectedLanguageData &&
        context.Rip == kReturnMarker && context.Rsp == currentRsp + sizeof(DWORD64);
}

bool RunHandlerMetadataCases() {
    DynamicUnwindFixture fixture;
    if (!fixture.Initialize()) return false;
    const bool exceptionHandler = RunOneHandlerMetadataCase(
        fixture, 3, 0x145, DynamicUnwindFixture::kExceptionHandlerRva,
        DynamicUnwindFixture::kExceptionLanguageData, UNW_FLAG_EHANDLER);
    const bool terminationHandler = RunOneHandlerMetadataCase(
        fixture, 4, 0x165, DynamicUnwindFixture::kTerminationHandlerRva,
        DynamicUnwindFixture::kTerminationLanguageData, UNW_FLAG_UHANDLER);
    std::printf("UNW06 detail: ehandler=%u uhandler=%u\n",
                exceptionHandler, terminationHandler);
    return exceptionHandler && terminationHandler;
}


// Bounded test-only validators exercise metadata rejection paths. They do not
// perform stack walking or dispatch handlers and are not the guest unwinder.
bool IsNonvolatileGprForUnwind(unsigned reg) {
    return reg == 3 || reg == 5 || reg == 6 || reg == 7 ||
           (reg >= 12 && reg <= 15);
}

bool ValidateUnwindV1Shape(const std::uint8_t* bytes, std::size_t size,
                           std::size_t functionLength, std::size_t imageSize) {
    if (bytes == nullptr || size < 4) return false;
    const std::uint8_t version = bytes[0] & 0x07u;
    const std::uint8_t flags = bytes[0] >> 3;
    if (version != 1 || (flags & ~0x07u) != 0 ||
        ((flags & UNW_FLAG_CHAININFO) != 0 &&
         (flags & (UNW_FLAG_EHANDLER | UNW_FLAG_UHANDLER)) != 0)) {
        return false;
    }

    const std::size_t prologSize = bytes[1];
    const std::size_t countOfCodes = bytes[2];
    const std::uint8_t frameRegister = bytes[3] & 0x0Fu;
    const std::uint8_t frameOffset = bytes[3] >> 4;
    if (prologSize > functionLength ||
        (frameRegister == 0 && frameOffset != 0) ||
        (frameRegister != 0 && !IsNonvolatileGprForUnwind(frameRegister))) {
        return false;
    }

    const std::size_t alignedSlots = (countOfCodes + 1u) & ~std::size_t(1u);
    const std::size_t suffixOffset = 4u + alignedSlots * sizeof(USHORT);
    if (suffixOffset > size) return false;

    std::size_t slotIndex = 0;
    unsigned previousCodeOffset = 0x100u;
    while (slotIndex < countOfCodes) {
        const std::size_t index = 4u + slotIndex * sizeof(USHORT);
        const std::uint8_t codeOffset = bytes[index];
        const std::uint8_t opAndInfo = bytes[index + 1u];
        const unsigned opcode = opAndInfo & 0x0Fu;
        const unsigned opInfo = opAndInfo >> 4;
        if (codeOffset == 0 || codeOffset > prologSize ||
            codeOffset >= previousCodeOffset) return false;
        previousCodeOffset = codeOffset;

        std::size_t slotsUsed = 1;
        switch (opcode) {
        case 0: // UWOP_PUSH_NONVOL
            if (!IsNonvolatileGprForUnwind(opInfo)) return false;
            break;
        case 1: // UWOP_ALLOC_LARGE
            if (opInfo == 0) slotsUsed = 2;
            else if (opInfo == 1) slotsUsed = 3;
            else return false;
            break;
        case 2: // UWOP_ALLOC_SMALL
            break;
        case 3: // UWOP_SET_FPREG
            if (opInfo != 0 || frameRegister == 0) return false;
            break;
        case 4: // UWOP_SAVE_NONVOL
        case 5: // UWOP_SAVE_NONVOL_FAR
            if (!IsNonvolatileGprForUnwind(opInfo)) return false;
            slotsUsed = opcode == 4 ? 2 : 3;
            break;
        case 8: // UWOP_SAVE_XMM128
        case 9: // UWOP_SAVE_XMM128_FAR
            if (opInfo < 6 || opInfo > 15) return false;
            slotsUsed = opcode == 8 ? 2 : 3;
            break;
        case 10: // UWOP_PUSH_MACHFRAME
            if (opInfo > 1) return false;
            break;
        default:
            return false; // Reserved or non-v1 opcode.
        }
        if (slotsUsed > countOfCodes - slotIndex) return false;
        slotIndex += slotsUsed;
    }

    if ((flags & UNW_FLAG_CHAININFO) != 0) {
        if (suffixOffset + sizeof(RUNTIME_FUNCTION) > size) return false;
        RUNTIME_FUNCTION chained{};
        std::memcpy(&chained, bytes + suffixOffset, sizeof(chained));
        if (chained.BeginAddress >= chained.EndAddress ||
            chained.EndAddress > imageSize ||
            chained.UnwindData >= imageSize ||
            (chained.UnwindData & 0x03u) != 0) return false;
    } else if ((flags & (UNW_FLAG_EHANDLER | UNW_FLAG_UHANDLER)) != 0) {
        if (suffixOffset + sizeof(ULONG) > size) return false;
        ULONG handlerRva = 0;
        std::memcpy(&handlerRva, bytes + suffixOffset, sizeof(handlerRva));
        if (handlerRva == 0 || handlerRva >= imageSize) return false;
    }
    return true;
}

bool ValidateRuntimeFunctionTable(const RUNTIME_FUNCTION* entries,
                                  std::size_t count, std::size_t imageSize) {
    if (entries == nullptr || count == 0) return false;
    for (std::size_t i = 0; i < count; ++i) {
        const RUNTIME_FUNCTION& entry = entries[i];
        if (entry.BeginAddress >= entry.EndAddress ||
            entry.EndAddress > imageSize ||
            entry.UnwindData >= imageSize ||
            (entry.UnwindData & 0x03u) != 0) return false;
        if (i != 0) {
            const RUNTIME_FUNCTION& previous = entries[i - 1];
            if (previous.BeginAddress >= entry.BeginAddress ||
                previous.EndAddress > entry.BeginAddress) return false;
        }
    }
    return true;
}

bool ValidateChainGraph(const std::uint8_t* image, std::size_t imageSize,
                        const RUNTIME_FUNCTION* entries, std::size_t count) {
    if (image == nullptr ||
        !ValidateRuntimeFunctionTable(entries, count, imageSize)) return false;

    for (std::size_t start = 0; start < count; ++start) {
        std::vector<bool> visited(count, false);
        std::size_t current = start;
        for (std::size_t depth = 0; depth <= count; ++depth) {
            if (visited[current]) return false;
            visited[current] = true;
            const RUNTIME_FUNCTION& entry = entries[current];
            const std::size_t unwindRva = entry.UnwindData;
            if (!ValidateUnwindV1Shape(image + unwindRva,
                    imageSize - unwindRva, entry.EndAddress - entry.BeginAddress,
                    imageSize)) return false;

            const std::uint8_t flags = image[unwindRva] >> 3;
            if ((flags & UNW_FLAG_CHAININFO) == 0) break;

            const std::size_t suffixOffset =
                4u + (((image[unwindRva + 2u] + 1u) & ~1u) * sizeof(USHORT));
            RUNTIME_FUNCTION target{};
            std::memcpy(&target, image + unwindRva + suffixOffset, sizeof(target));
            std::size_t next = count;
            for (std::size_t i = 0; i < count; ++i) {
                if (entries[i].BeginAddress == target.BeginAddress &&
                    entries[i].EndAddress == target.EndAddress &&
                    entries[i].UnwindData == target.UnwindData) {
                    next = i;
                    break;
                }
            }
            if (next == count) return false;
            current = next;
            if (depth == count) return false;
        }
    }
    return true;
}

bool RunMalformedMetadataCases() {
    const std::uint8_t validPush[] = {0x01, 0x01, 0x01, 0x00, 0x01, 0x30, 0x00, 0x00};
    const std::uint8_t badVersion[] = {0x00, 0x01, 0x01, 0x00, 0x01, 0x30, 0x00, 0x00};
    const std::uint8_t truncatedCode[] = {0x01, 0x01, 0x01, 0x00, 0x01};
    const std::uint8_t truncatedLargeAlloc[] = {0x01, 0x01, 0x02, 0x00, 0x01, 0x11, 0x00, 0x00};
    const std::uint8_t reservedOpcode[] = {0x01, 0x01, 0x01, 0x00, 0x01, 0x06, 0x00, 0x00};
    const std::uint8_t handlerWithoutRva[] = {0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    const std::uint8_t handlerOutsideImage[] = {0x09, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00};
    const std::uint8_t shortChain[] = {0x21, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
    const std::uint8_t validHandler[] = {0x09, 0x00, 0x00, 0x00, 0x50, 0x00, 0x00, 0x00};

    const bool validAccepted =
        ValidateUnwindV1Shape(validPush, sizeof(validPush), 1, 0x1000) &&
        ValidateUnwindV1Shape(validHandler, sizeof(validHandler), 1, 0x1000);
    const bool badVersionRejected =
        !ValidateUnwindV1Shape(badVersion, sizeof(badVersion), 1, 0x1000);
    const bool truncatedHeaderRejected =
        !ValidateUnwindV1Shape(validPush, 3, 1, 0x1000);
    const bool truncatedCodeRejected =
        !ValidateUnwindV1Shape(truncatedCode, sizeof(truncatedCode), 1, 0x1000);
    const bool truncatedOperandRejected =
        !ValidateUnwindV1Shape(truncatedLargeAlloc, sizeof(truncatedLargeAlloc), 1, 0x1000);
    const bool reservedOpcodeRejected =
        !ValidateUnwindV1Shape(reservedOpcode, sizeof(reservedOpcode), 1, 0x1000);
    const bool handlerRvaRejected =
        !ValidateUnwindV1Shape(handlerWithoutRva, sizeof(handlerWithoutRva), 1, 0x1000);
    const bool handlerBoundsRejected =
        !ValidateUnwindV1Shape(handlerOutsideImage, sizeof(handlerOutsideImage), 1, 0x1000);
    const bool chainBoundsRejected =
        !ValidateUnwindV1Shape(shortChain, sizeof(shortChain), 1, 0x1000);

    const RUNTIME_FUNCTION validTable[] = {{0x100, 0x110, 0x200}, {0x120, 0x130, 0x220}};
    const RUNTIME_FUNCTION reversedRange[] = {{0x110, 0x100, 0x200}};
    const RUNTIME_FUNCTION outOfImage[] = {{0x100, 0x1200, 0x200}};
    const RUNTIME_FUNCTION overlapping[] = {{0x100, 0x130, 0x200}, {0x120, 0x140, 0x220}};
    const RUNTIME_FUNCTION unsorted[] = {{0x120, 0x130, 0x220}, {0x100, 0x110, 0x200}};
    const RUNTIME_FUNCTION unalignedUnwind[] = {{0x100, 0x110, 0x201}};
    const bool validTableAccepted = ValidateRuntimeFunctionTable(validTable, 2, 0x1000);
    const bool reversedRejected = !ValidateRuntimeFunctionTable(reversedRange, 1, 0x1000);
    const bool outOfImageRejected = !ValidateRuntimeFunctionTable(outOfImage, 1, 0x1000);
    const bool overlapRejected = !ValidateRuntimeFunctionTable(overlapping, 2, 0x1000);
    const bool unsortedRejected = !ValidateRuntimeFunctionTable(unsorted, 2, 0x1000);
    const bool unalignedRejected = !ValidateRuntimeFunctionTable(unalignedUnwind, 1, 0x1000);

    std::array<std::uint8_t, 0x400> chainImage{};
    chainImage[0x200] = 0x01; // Primary version-1 record, no operations.
    chainImage[0x220] = static_cast<std::uint8_t>(0x01u | (UNW_FLAG_CHAININFO << 3));
    const RUNTIME_FUNCTION graphTable[] = {{0x100, 0x110, 0x200}, {0x120, 0x130, 0x220}};
    std::memcpy(chainImage.data() + 0x224, &graphTable[0], sizeof(RUNTIME_FUNCTION));
    const bool validChainAccepted =
        ValidateChainGraph(chainImage.data(), chainImage.size(), graphTable, 2);

    std::array<std::uint8_t, 0x400> cycleImage{};
    cycleImage[0x200] = static_cast<std::uint8_t>(0x01u | (UNW_FLAG_CHAININFO << 3));
    cycleImage[0x220] = static_cast<std::uint8_t>(0x01u | (UNW_FLAG_CHAININFO << 3));
    const RUNTIME_FUNCTION cycleTable[] = {{0x100, 0x110, 0x200}, {0x120, 0x130, 0x220}};
    std::memcpy(cycleImage.data() + 0x204, &cycleTable[1], sizeof(RUNTIME_FUNCTION));
    std::memcpy(cycleImage.data() + 0x224, &cycleTable[0], sizeof(RUNTIME_FUNCTION));
    const bool cycleRejected = !ValidateChainGraph(
        cycleImage.data(), cycleImage.size(), cycleTable, 2);

    std::printf("UNW08 detail: valid=%u bad_version=%u short_header=%u short_code=%u short_operand=%u reserved_opcode=%u bad_handler=%u handler_bounds=%u short_chain=%u valid_table=%u reversed=%u out_of_image=%u overlapping=%u unsorted=%u unaligned=%u valid_chain=%u cycle=%u\n",
        validAccepted, badVersionRejected, truncatedHeaderRejected, truncatedCodeRejected,
        truncatedOperandRejected, reservedOpcodeRejected, handlerRvaRejected,
        handlerBoundsRejected, chainBoundsRejected, validTableAccepted, reversedRejected,
        outOfImageRejected, overlapRejected, unsortedRejected, unalignedRejected,
        validChainAccepted, cycleRejected);

    return validAccepted && badVersionRejected && truncatedHeaderRejected &&
        truncatedCodeRejected && truncatedOperandRejected && reservedOpcodeRejected &&
        handlerRvaRejected && handlerBoundsRejected && chainBoundsRejected &&
        validTableAccepted && reversedRejected && outOfImageRejected &&
        overlapRejected && unsortedRejected && unalignedRejected &&
        validChainAccepted && cycleRejected;
}

} // namespace

int main() {
    static_assert(sizeof(void*) == 8, "The unwind reference must be native x64.");
    std::printf("P1 native x64 unwind reference corpus\n");
    std::printf("mode=native-virtual-unwind-oracle-only; pointer_bits=%zu\n",
                sizeof(void*) * 8);

    Check("UNW-01", RunLeafFrame(),
          "leaf-frame unwind restores caller RIP/RSP without a function-table entry");
    Check("UNW-02", RunBasicBodyFrame(),
          "nonleaf frame restores RBP/RBX and stack allocation from PE32+ unwind metadata");
    Check("UNW-03", RunComplexFrame(),
          "actual xdata contains required unwind opcodes and restores GPR/XMM save locations");
    Check("UNW-04", RunPrologAndEpilogCases(),
          "native unwind matches nine prolog/body/epilog control-PC states");
    Check("UNW-05", RunChainedInfo(),
          "native virtual unwind follows two linked UNW_FLAG_CHAININFO records");
    Check("UNW-06", RunHandlerMetadataCases(),
          "native virtual unwind returns EHANDLER/UHANDLER routines and language data");
    Check("UNW-08", RunMalformedMetadataCases(),
          "test-only bounded v1 shape checks reject malformed records, ranges and chain cycles");

    std::printf("summary: passed=%u failed=%u total=7\n", 7u - g_failures, g_failures);
    return g_failures == 0 ? 0 : 1;
}
