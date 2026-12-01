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

    std::printf("UNW03 detail: push=%u alloc_large=%u set_frame=%u save_near=%u save_far=%u xmm_near=%u xmm_far=%u native_unwind=%u parent=%u gprs=%u xmms=%u alloc_small=%u\\n",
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

    std::printf("UNW04 detail: entry=%u after_push_rbp=%u after_push_rbx=%u after_alloc=%u body=%u epilog_start=%u after_add=%u after_pop_rbx=%u after_pop_rbp=%u\\n",
        entry, afterPushRbp, afterPushRbx, afterAllocation, bodyCase,
        epilogStart, afterAdd, afterPopRbx, afterPopRbp);
    return entry && afterPushRbp && afterPushRbx && afterAllocation &&
           bodyCase && epilogStart && afterAdd && afterPopRbx && afterPopRbp;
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

    std::printf("summary: passed=%u failed=%u total=4\n", 4u - g_failures, g_failures);
    return g_failures == 0 ? 0 : 1;
}
