#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <xmmintrin.h>

#pragma warning(disable : 4190) // C linkage pins MASM symbol names for UDT fixture functions.

struct Pod8 { std::uint32_t a, b; };
struct Pod12 { std::uint32_t a, b, c; };

struct Capture4 { std::uint64_t values[4]; };
struct MixedCapture {
    std::uint64_t integer0;
    std::uint64_t double1;
    std::uint64_t integer2;
    std::uint32_t float3;
    std::uint32_t padding;
};
struct Capture8 { std::uint64_t values[8]; };
struct StackCapture {
    std::uint64_t entryRspMod16;
    std::uint64_t fifthArgument;
    std::uint64_t returnAddress;
};
struct VarArgCapture {
    std::uint64_t gp[4];
    std::uint64_t xmm1Bits;
    std::uint64_t xmm3Bits;
};

extern "C" void CaptureFourU64(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t, Capture4*);
extern "C" void CaptureMixed(std::uint64_t, double, std::uint64_t, float, MixedCapture*);
extern "C" void CaptureEightU64(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                                std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                                Capture8*);
extern "C" void CaptureHomeSpace(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t, Capture4*);
extern "C" void CaptureStackLayout(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                                   std::uint64_t, StackCapture*);
extern "C" void CaptureVarArgs(std::uint64_t first, ...);
extern "C" void CapturePod8(Pod8, Pod8*);
extern "C" void CapturePod12(Pod12, Pod12*);
extern "C" void CaptureM128(__m128, __m128*);
extern "C" std::uint64_t ReturnU64(std::uint64_t);
extern "C" Pod8 ReturnPod8(Pod8);
extern "C" Pod12 ReturnPod12(std::uint32_t);
extern "C" double ReturnDouble(double);
extern "C" __m128 ReturnM128(__m128);
extern "C" std::uint32_t ProbeGprPreservation();
extern "C" std::uint32_t ProbeXmmPreservation();
extern "C" std::uint32_t ProbeExtendedControlState();
extern "C" std::uint32_t ProbeDirectionFlag();

__declspec(noinline) std::uint32_t LargeStackProbe(std::uint32_t seed) {
    volatile std::uint8_t storage[0x5000];
    for (std::size_t offset = 0; offset < sizeof(storage); offset += 4096) {
        storage[offset] = static_cast<std::uint8_t>(seed + (offset / 4096));
    }
    std::uint32_t sum = 0;
    for (std::size_t offset = 0; offset < sizeof(storage); offset += 4096) {
        sum += storage[offset];
    }
    return sum;
}

static unsigned g_failures = 0;

static void Check(const char* id, bool passed, const char* detail) {
    std::printf("%s %s: %s\n", passed ? "PASS" : "FAIL", id, detail);
    if (!passed) ++g_failures;
}

int main() {
    static_assert(sizeof(void*) == 8, "This fixture must be built as native x64.");
    std::printf("P1 native x64 ABI reference corpus\n");
    std::printf("mode=native-reference-only; host_pointer_bits=%zu\n", sizeof(void*) * 8);

    // ABI-01: four integer/pointer argument positions.
    {
        Capture4 out{};
        CaptureFourU64(0x1111222233334444ull, 0x5555666677778888ull,
                       0x9999AAAABBBBCCCCull, 0xDDDDEEEEFFFF0001ull, &out);
        const bool ok = out.values[0] == 0x1111222233334444ull &&
                        out.values[1] == 0x5555666677778888ull &&
                        out.values[2] == 0x9999AAAABBBBCCCCull &&
                        out.values[3] == 0xDDDDEEEEFFFF0001ull;
        Check("ABI-01", ok, "RCX/RDX/R8/R9 captured without 64-bit truncation");
    }

    // ABI-02: register assignment is positional across mixed integer/floating types.
    {
        MixedCapture out{};
        CaptureMixed(0x1020304050607080ull, 2.5, 0x8877665544332211ull, 4.5f, &out);
        std::uint64_t expectedDouble = 0;
        std::uint32_t expectedFloat = 0;
        const double d = 2.5;
        const float f = 4.5f;
        std::memcpy(&expectedDouble, &d, sizeof(d));
        std::memcpy(&expectedFloat, &f, sizeof(f));
        const bool ok = out.integer0 == 0x1020304050607080ull &&
                        out.double1 == expectedDouble &&
                        out.integer2 == 0x8877665544332211ull &&
                        out.float3 == expectedFloat;
        Check("ABI-02", ok, "int/double/int/float mapped to RCX/XMM1/R8/XMM3");
    }

    // ABI-03: stack argument positions five through eight.
    {
        Capture8 out{};
        CaptureEightU64(0x10ull, 0x20ull, 0x30ull, 0x40ull,
                        0x50ull, 0x60ull, 0x70ull, 0x80ull, &out);
        bool ok = true;
        for (std::size_t i = 0; i < 8; ++i) {
            ok = ok && out.values[i] == ((i + 1) * 0x10ull);
        }
        Check("ABI-03", ok, "first four register arguments and four stack arguments captured");
    }

    // ABI-04: callee spills register arguments into the mandatory home area.
    {
        Capture4 out{};
        CaptureHomeSpace(0xABCDEF01ull, 0xABCDEF02ull, 0xABCDEF03ull, 0xABCDEF04ull, &out);
        const bool ok = out.values[0] == 0xABCDEF01ull &&
                        out.values[1] == 0xABCDEF02ull &&
                        out.values[2] == 0xABCDEF03ull &&
                        out.values[3] == 0xABCDEF04ull;
        Check("ABI-04", ok, "callee wrote and reloaded all four 8-byte home slots");
    }

    // ABI-05: callee-entry RSP and fifth argument position.
    {
        StackCapture out{};
        CaptureStackLayout(1, 2, 3, 4, 0xFEDCBA9876543210ull, &out);
        const bool ok = out.entryRspMod16 == 8 &&
                        out.fifthArgument == 0xFEDCBA9876543210ull &&
                        out.returnAddress != 0;
        Check("ABI-05", ok, "entry RSP is 8 mod 16; fifth argument at [RSP+28h]");
    }

    // ABI-06: variadic floating values are duplicated into the matching GP registers.
    {
        VarArgCapture out{};
        CaptureVarArgs(0x1111222233334444ull, 2.5, 0x5555666677778888ull, 4.5, &out);
        std::uint64_t expected25 = 0, expected45 = 0;
        const double a = 2.5, b = 4.5;
        std::memcpy(&expected25, &a, sizeof(a));
        std::memcpy(&expected45, &b, sizeof(b));
        const bool ok = out.gp[0] == 0x1111222233334444ull &&
                        out.gp[1] == expected25 &&
                        out.gp[2] == 0x5555666677778888ull &&
                        out.gp[3] == expected45 &&
                        out.xmm1Bits == expected25 &&
                        out.xmm3Bits == expected45;
        Check("ABI-06", ok, "variadic double values appear in both positional GP and XMM registers");
    }

    // ABI-07: by-value aggregate passing.
    {
        Pod8 in8{0x11223344u, 0x55667788u}, out8{};
        CapturePod8(in8, &out8);
        Pod12 in12{0xA1B2C3D4u, 0x10293847u, 0xDEADBEEFu}, out12{};
        CapturePod12(in12, &out12);

        alignas(16) float inputLanes[4] = {1.0f, -2.0f, 3.5f, 8.0f};
        alignas(16) float outputLanes[4] = {};
        const __m128 vector = _mm_load_ps(inputLanes);
        CaptureM128(vector, reinterpret_cast<__m128*>(outputLanes));

        const bool ok = out8.a == in8.a && out8.b == in8.b &&
                        out12.a == in12.a && out12.b == in12.b && out12.c == in12.c &&
                        std::memcmp(inputLanes, outputLanes, sizeof(inputLanes)) == 0;
        Check("ABI-07", ok, "8-byte POD register value; 12-byte POD and __m128 indirect payloads");
    }

    // ABI-08: scalar, vector, and aggregate returns.
    {
        const std::uint64_t scalar = ReturnU64(0xCAFEBABE12345678ull);
        const Pod8 in8{0x12345678u, 0x90ABCDEFu};
        const Pod8 out8 = ReturnPod8(in8);
        const Pod12 out12 = ReturnPod12(0x13579BDFu);
        const double outDouble = ReturnDouble(6.25);

        alignas(16) float inputLanes[4] = {-1.0f, 0.25f, 7.0f, 16.0f};
        alignas(16) float outputLanes[4] = {};
        const __m128 vector = _mm_load_ps(inputLanes);
        const __m128 returned = ReturnM128(vector);
        _mm_store_ps(outputLanes, returned);

        const bool ok = scalar == 0xCAFEBABE12345678ull &&
                        out8.a == in8.a && out8.b == in8.b &&
                        out12.a == 0x13579BDFu &&
                        out12.b == (0x13579BDFu ^ 0x5A5A1234u) &&
                        out12.c == 0x13579BE0u &&
                        outDouble == 6.25 &&
                        std::memcmp(inputLanes, outputLanes, sizeof(inputLanes)) == 0;
        Check("ABI-08", ok, "RAX, XMM0, direct small-POD and hidden-result-pointer returns");
    }

    // ABI-09: nonvolatile GPR preservation across a callee that clobbers volatile GPRs.
    {
        const std::uint32_t mask = ProbeGprPreservation();
        Check("ABI-09", mask == 0xFFu, "RBX/RBP/RDI/RSI/R12-R15 preserved across call");
    }

    // ABI-10: nonvolatile XMM6-XMM15 low lanes, MXCSR controls, and x87 control word.
    {
        const std::uint32_t xmmMask = ProbeXmmPreservation();
        const std::uint32_t controlMask = ProbeExtendedControlState();
        Check("ABI-10", xmmMask == 0x3FFu && controlMask == 0x3u,
              "XMM6-XMM15, MXCSR control bits, and x87 control word preserved");
    }

    // ABI-11: 20-KiB stack allocation touches one byte per page; compiler must emit stack probing.
    {
        const std::uint32_t sum = LargeStackProbe(7);
        Check("ABI-11", sum == (7u + 8u + 9u + 10u + 11u),
              "large stack frame safely probed and touched across five pages");
    }

    // ABI-12: direction flag is clear after a call boundary.
    {
        const std::uint32_t df = ProbeDirectionFlag();
        Check("ABI-12", df == 0u, "DF is clear after the service-call boundary");
    }

    std::printf("summary: passed=%u failed=%u total=12\n", 12u - g_failures, g_failures);
    return g_failures == 0 ? 0 : 1;
}
