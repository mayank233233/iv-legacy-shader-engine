#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <xmmintrin.h>
#include <mmintrin.h>
#include <malloc.h>

#pragma warning(disable : 4190) // C linkage pins MASM symbol names for UDT fixture functions.

struct Pod1 { std::uint8_t a; };
struct Pod2 { std::uint16_t a; };
struct Pod4 { std::uint32_t a; };
struct Pod8 { std::uint32_t a, b; };
struct Pod12 { std::uint32_t a, b, c; };

struct NarrowCapture {
    std::int64_t signed8;
    std::uint64_t unsigned16;
    std::int64_t signed32;
    std::uint64_t unsigned64;
};
struct PointerCapture { std::uint64_t address, value; };
struct ArrayCapture { std::uint64_t address; std::uint32_t values[3]; };
struct Capture4 { std::uint64_t values[4]; };
struct MixedCapture {
    std::uint64_t integer0;
    std::uint64_t double1;
    std::uint64_t integer2;
    std::uint32_t float3;
    std::uint32_t padding;
};
struct Capture8 { std::uint64_t values[8]; };
struct MixedStackCapture {
    std::uint64_t integer0, double1Bits, integer2;
    std::uint32_t float3Bits, padding0;
    std::uint64_t integer4, double5Bits, integer6;
    std::uint32_t float7Bits, padding1;
};
struct StackCapture {
    std::uint64_t entryRspMod16;
    std::uint64_t fifthArgument;
    std::uint64_t returnAddress;
};
struct VarArgCapture {
    std::uint64_t gp[4];
    std::uint64_t xmm1Bits;
    std::uint64_t xmm3Bits;
    std::uint64_t stackArg5;
    std::uint64_t stackArg6Bits;
};

extern "C" void CaptureFourU64(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t, Capture4*);
extern "C" void CaptureNarrow(std::int8_t, std::uint16_t, std::int32_t, std::uint64_t, NarrowCapture*);
extern "C" void CapturePointer(const std::uint64_t*, PointerCapture*);
extern "C" void CaptureArray3(const std::uint32_t values[3], ArrayCapture*);
extern "C" void CaptureMixed(std::uint64_t, double, std::uint64_t, float, MixedCapture*);
extern "C" void CaptureEightU64(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                                std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                                Capture8*);
extern "C" void CaptureEightMixed(std::uint64_t, double, std::uint64_t, float,
                                  std::uint64_t, double, std::uint64_t, float,
                                  MixedStackCapture*);
extern "C" void CaptureHomeSpace(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t, Capture4*);
extern "C" void CaptureHomeSpaceOne(std::uint64_t, Capture4*);
extern "C" void CaptureStackLayout(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                                   std::uint64_t, StackCapture*);
extern "C" void ProbeNestedStackLayout(std::uint64_t, StackCapture*);
extern "C" void CaptureVarArgs(std::uint64_t first, ...);
extern "C" void CapturePod1(Pod1, Pod1*);
extern "C" void CapturePod2(Pod2, Pod2*);
extern "C" void CapturePod4(Pod4, Pod4*);
extern "C" void CaptureM64(__m64, std::uint64_t*);
extern "C" void CapturePod8(Pod8, Pod8*);
extern "C" void CapturePod12(Pod12, Pod12*, std::uint32_t*);
extern "C" void CaptureM128(__m128, __m128*, std::uint32_t*);
extern "C" Pod1 ReturnPod1(Pod1);
extern "C" Pod2 ReturnPod2(Pod2);
extern "C" Pod4 ReturnPod4(Pod4);
extern "C" __m64 ReturnM64(__m64);
extern "C" const std::uint64_t* ReturnPointer(const std::uint64_t*);
extern "C" std::uint64_t ReturnU64(std::uint64_t);
extern "C" Pod8 ReturnPod8(Pod8);
extern "C" Pod12 ReturnPod12(std::uint32_t);
extern "C" std::uint64_t ProbeReturnPod12(std::uint32_t, Pod12*);
extern "C" float ReturnFloat(float);
extern "C" double ReturnDouble(double);
extern "C" __m128 ReturnM128(__m128);
extern "C" std::uint32_t ProbeGprPreservation();
extern "C" std::uint32_t ProbeXmmPreservation();
extern "C" std::uint32_t ProbeExtendedControlState();
extern "C" std::uint32_t ProbeDirectionFlag();

__declspec(noinline) std::uint32_t DynamicStackProbe(std::size_t bytes, std::uint32_t seed) {
    volatile std::uint8_t* storage = static_cast<volatile std::uint8_t*>(_alloca(bytes));
    for (std::size_t offset = 0; offset < bytes; offset += 4096) {
        storage[offset] = static_cast<std::uint8_t>(seed + (offset / 4096));
    }
    std::uint32_t sum = 0;
    for (std::size_t offset = 0; offset < bytes; offset += 4096) {
        sum += storage[offset];
    }
    return sum;
}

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

    // ABI-01: integer/pointer positions, declared-width interpretation, and typed pointer dereference.
    {
        Capture4 out{};
        CaptureFourU64(0x1111222233334444ull, 0x5555666677778888ull,
                       0x9999AAAABBBBCCCCull, 0xDDDDEEEEFFFF0001ull, &out);
        NarrowCapture narrow{};
        CaptureNarrow(static_cast<std::int8_t>(-7), 0xBEEFu,
                      static_cast<std::int32_t>(-0x1234567), 0xCAFEBABE12345678ull, &narrow);
        std::uint64_t payload = 0xA1B2C3D4E5F60718ull;
        PointerCapture pointer{};
        CapturePointer(&payload, &pointer);
        const bool registersOk = out.values[0] == 0x1111222233334444ull &&
                                 out.values[1] == 0x5555666677778888ull &&
                                 out.values[2] == 0x9999AAAABBBBCCCCull &&
                                 out.values[3] == 0xDDDDEEEEFFFF0001ull;
        const bool widthsOk = narrow.signed8 == -7 && narrow.unsigned16 == 0xBEEFu &&
                              narrow.signed32 == -0x1234567 &&
                              narrow.unsigned64 == 0xCAFEBABE12345678ull;
        const bool pointerOk = pointer.address == reinterpret_cast<std::uint64_t>(&payload) &&
                               pointer.value == payload;
        Check("ABI-01", registersOk && widthsOk && pointerOk,
              "four GP slots, signed/unsigned 8/16/32/64-bit values, and typed 64-bit pointer");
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

    // ABI-03: integer and mixed integer/floating stack arguments five through eight.
    {
        Capture8 out{};
        CaptureEightU64(0x10ull, 0x20ull, 0x30ull, 0x40ull,
                        0x50ull, 0x60ull, 0x70ull, 0x80ull, &out);
        bool integerOk = true;
        for (std::size_t i = 0; i < 8; ++i) {
            integerOk = integerOk && out.values[i] == ((i + 1) * 0x10ull);
        }

        MixedStackCapture mixed{};
        const double d1 = 2.25, d5 = -3.75;
        const float f3 = 6.5f, f7 = 8.25f;
        std::uint64_t d1Bits = 0, d5Bits = 0;
        std::uint32_t f3Bits = 0, f7Bits = 0;
        std::memcpy(&d1Bits, &d1, sizeof(d1));
        std::memcpy(&d5Bits, &d5, sizeof(d5));
        std::memcpy(&f3Bits, &f3, sizeof(f3));
        std::memcpy(&f7Bits, &f7, sizeof(f7));
        CaptureEightMixed(0x10ull, d1, 0x30ull, f3,
                          0x50ull, d5, 0x70ull, f7, &mixed);
        const bool mixedOk = mixed.integer0 == 0x10ull && mixed.double1Bits == d1Bits &&
            mixed.integer2 == 0x30ull && mixed.float3Bits == f3Bits &&
            mixed.integer4 == 0x50ull && mixed.double5Bits == d5Bits &&
            mixed.integer6 == 0x70ull && mixed.float7Bits == f7Bits;
        Check("ABI-03", integerOk && mixedOk,
              "register slots and stack positions 5-8 captured for integer and mixed arguments");
    }
    // ABI-04: four-register callee and shorter callee can both use home space.
    {
        Capture4 out{}, shortOut{};
        CaptureHomeSpace(0xABCDEF01ull, 0xABCDEF02ull, 0xABCDEF03ull, 0xABCDEF04ull, &out);
        CaptureHomeSpaceOne(0xABCDEF05ull, &shortOut);
        const bool fourArgOk = out.values[0] == 0xABCDEF01ull &&
                               out.values[1] == 0xABCDEF02ull &&
                               out.values[2] == 0xABCDEF03ull &&
                               out.values[3] == 0xABCDEF04ull;
        const bool shortCalleeOk = shortOut.values[0] == 0xABCDEF05ull &&
                                   shortOut.values[1] != 0 &&
                                   shortOut.values[2] == 0x3333333333333333ull &&
                                   shortOut.values[3] == 0x4444444444444444ull;
        Check("ABI-04", fourArgOk && shortCalleeOk,
              "home slots writable/reloadable for four-argument and two-argument callees");
    }
    // ABI-05: callee-entry stack alignment, fifth argument, and a nested stack-argument call.
    {
        StackCapture out{}, nested{};
        CaptureStackLayout(1, 2, 3, 4, 0xFEDCBA9876543210ull, &out);
        ProbeNestedStackLayout(0x1234FEDCBA987654ull, &nested);
        const bool directOk = out.entryRspMod16 == 8 &&
                              out.fifthArgument == 0xFEDCBA9876543210ull &&
                              out.returnAddress != 0;
        const bool nestedOk = nested.entryRspMod16 == 8 &&
                              nested.fifthArgument == 0x1234FEDCBA987654ull &&
                              nested.returnAddress != 0;
        Check("ABI-05", directOk && nestedOk,
              "entry RSP alignment and fifth-argument offsets hold for direct and nested calls");
    }
    // ABI-06: variadic float promotion, duplicated GP/XMM values, and stack varargs.
    {
        VarArgCapture out{};
        const float promoted = 4.1f;
        const float stackPromoted = 3.1f;
        CaptureVarArgs(0x1111222233334444ull, 2.5, 0x5555666677778888ull,
                       promoted, 0xABCDEF0123456789ull, stackPromoted, &out);
        std::uint64_t expected25 = 0, expectedPromoted = 0, expectedStackPromoted = 0;
        const double a = 2.5;
        const double b = static_cast<double>(promoted);
        const double c = static_cast<double>(stackPromoted);
        std::memcpy(&expected25, &a, sizeof(a));
        std::memcpy(&expectedPromoted, &b, sizeof(b));
        std::memcpy(&expectedStackPromoted, &c, sizeof(c));
        const bool ok = out.gp[0] == 0x1111222233334444ull &&
                        out.gp[1] == expected25 &&
                        out.gp[2] == 0x5555666677778888ull &&
                        out.gp[3] == expectedPromoted &&
                        out.xmm1Bits == expected25 &&
                        out.xmm3Bits == expectedPromoted &&
                        out.stackArg5 == 0xABCDEF0123456789ull &&
                        out.stackArg6Bits == expectedStackPromoted;
        Check("ABI-06", ok,
              "vararg float promotion, GP/XMM duplication, and fifth/sixth stack arguments");
    }
    // ABI-07: small integer-sized PODs, larger indirect aggregates, __m64 and __m128 alignment.
    {
        Pod1 in1{0xA5u}, out1{};
        Pod2 in2{0xBEEF}, out2{};
        Pod4 in4{0xA1B2C3D4u}, out4{};
        Pod8 in8{0x11223344u, 0x55667788u}, out8{};
        Pod12 in12{0xA1B2C3D4u, 0x10293847u, 0xDEADBEEFu}, out12{};
        std::uint32_t pod12Aligned = 0;
        const std::uint32_t arrayValues[3] = {0x11223344u, 0x55667788u, 0x90ABCDEFu};
        ArrayCapture arrayCapture{};
        CapturePod1(in1, &out1);
        CapturePod2(in2, &out2);
        CapturePod4(in4, &out4);
        CapturePod8(in8, &out8);
        CapturePod12(in12, &out12, &pod12Aligned);
        CaptureArray3(arrayValues, &arrayCapture);

        std::uint64_t m64Bits = 0x123456789ABCDEF0ull, outM64 = 0;
        __m64 inM64{};
        std::memcpy(&inM64, &m64Bits, sizeof(m64Bits));
        CaptureM64(inM64, &outM64);

        alignas(16) float inputLanes[4] = {1.0f, -2.0f, 3.5f, 8.0f};
        alignas(16) float outputLanes[4] = {};
        const __m128 vector = _mm_load_ps(inputLanes);
        std::uint32_t vectorAligned = 0;
        CaptureM128(vector, reinterpret_cast<__m128*>(outputLanes), &vectorAligned);

        const bool ok = out1.a == in1.a && out2.a == in2.a && out4.a == in4.a &&
                        out8.a == in8.a && out8.b == in8.b &&
                        out12.a == in12.a && out12.b == in12.b && out12.c == in12.c &&
                        pod12Aligned == 1 &&
                        arrayCapture.address == reinterpret_cast<std::uint64_t>(arrayValues) &&
                        arrayCapture.values[0] == arrayValues[0] &&
                        arrayCapture.values[1] == arrayValues[1] &&
                        arrayCapture.values[2] == arrayValues[2] &&
                        outM64 == m64Bits &&
                        std::memcmp(inputLanes, outputLanes, sizeof(inputLanes)) == 0 &&
                        vectorAligned == 1;
        Check("ABI-07", ok,
              "1/2/4/8-byte PODs, 12-byte indirect POD, array pointer, __m64, and 16-byte alignment");
    }
    // ABI-08: scalar, small-POD, floating/vector and hidden-pointer aggregate returns.
    {
        const Pod1 in1{0xA5u};
        const Pod2 in2{0xBEEFu};
        const Pod4 in4{0xA1B2C3D4u};
        const Pod1 out1 = ReturnPod1(in1);
        const Pod2 out2 = ReturnPod2(in2);
        const Pod4 out4 = ReturnPod4(in4);
        const std::uint64_t scalar = ReturnU64(0xCAFEBABE12345678ull);
        std::uint64_t pointerPayload = 0x1234FEDCBA987654ull;
        const std::uint64_t* pointerReturn = ReturnPointer(&pointerPayload);
        const Pod8 in8{0x12345678u, 0x90ABCDEFu};
        const Pod8 out8 = ReturnPod8(in8);
        Pod12 out12{};
        const std::uint32_t pod12Value = 0x13579BDFu;
        const std::uint64_t hiddenReturn = ProbeReturnPod12(pod12Value, &out12);
        const float outFloat = ReturnFloat(2.5f);
        const double outDouble = ReturnDouble(6.25);

        std::uint64_t m64Bits = 0x0FEDCBA987654321ull;
        __m64 inM64{};
        std::memcpy(&inM64, &m64Bits, sizeof(m64Bits));
        const __m64 returnedM64 = ReturnM64(inM64);
        std::uint64_t returnedM64Bits = 0;
        std::memcpy(&returnedM64Bits, &returnedM64, sizeof(returnedM64Bits));

        alignas(16) float inputLanes[4] = {-1.0f, 0.25f, 7.0f, 16.0f};
        alignas(16) float outputLanes[4] = {};
        const __m128 vector = _mm_load_ps(inputLanes);
        const __m128 returned = ReturnM128(vector);
        _mm_store_ps(outputLanes, returned);

        const bool ok = out1.a == in1.a && out2.a == in2.a && out4.a == in4.a &&
                        scalar == 0xCAFEBABE12345678ull &&
                        pointerReturn == &pointerPayload &&
                        out8.a == in8.a && out8.b == in8.b &&
                        out12.a == pod12Value &&
                        out12.b == (pod12Value ^ 0x5A5A1234u) &&
                        out12.c == pod12Value + 1u &&
                        hiddenReturn == reinterpret_cast<std::uint64_t>(&out12) &&
                        outFloat == 2.5f && outDouble == 6.25 && returnedM64Bits == m64Bits &&
                        std::memcmp(inputLanes, outputLanes, sizeof(inputLanes)) == 0;
        Check("ABI-08", ok,
              "RAX/XMM0 and typed pointer returns, POD1/2/4/8, __m64, hidden pointer in RAX");
    }
    // ABI-09: nonvolatile GPR preservation across a callee that clobbers volatile GPRs.
    {
        const std::uint32_t mask = ProbeGprPreservation();
        Check("ABI-09", mask == 0x3FFu,
              "nonvolatile GPR preservation plus caller-saved volatile R10/R11 values");
    }

    // ABI-10: nonvolatile XMM6-XMM15 low lanes, MXCSR controls, and x87 control word.
    {
        const std::uint32_t xmmMask = ProbeXmmPreservation();
        const std::uint32_t controlMask = ProbeExtendedControlState();
        Check("ABI-10", xmmMask == 0xFFFFu && controlMask == 0x3u,
              "XMM6-XMM15 preserved; volatile XMM0-XMM5 caller-spilled; MXCSR/x87 controls preserved");
    }

    // ABI-11: 20-KiB stack allocation touches one byte per page; compiler must emit stack probing.
    {
        const std::uint32_t fixedSum = LargeStackProbe(7);
        const std::uint32_t dynamicSum = DynamicStackProbe(0x5000u, 7);
        const std::uint32_t expectedSum = 7u + 8u + 9u + 10u + 11u;
        Check("ABI-11", fixedSum == expectedSum && dynamicSum == expectedSum,
              "fixed and dynamic 20-KiB stack allocations probe and touch five pages");
    }

    // ABI-12: a simulated guest callee returns with DF set; the host service boundary must clear it.
    {
        const std::uint32_t df = ProbeDirectionFlag();
        Check("ABI-12", df == 0x2u,
              "DF is set on guest return and clear after the host service-call boundary");
    }

    std::printf("summary: passed=%u failed=%u total=12\n", 12u - g_failures, g_failures);
    return g_failures == 0 ? 0 : 1;
}
