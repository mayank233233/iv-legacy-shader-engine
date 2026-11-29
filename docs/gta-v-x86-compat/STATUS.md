# Project Status — GTA V x86 Compatibility Layer

**Last updated:** 2026-11-29  
**Repository:** `mayank233233/iv-legacy-shader-engine`  
**Working branch:** `iv-gta-v-x86-compat`  
**Base branch:** `main`  
**Current phase:** M0.2-H host probe, bounded VM-01–VM-05 tests, scoped C++ heap metadata instrumentation, VM API error provenance, and JSON/text report parity implemented and CI-validated; target-host execution pending

## Verified repository actions

- Working branch `iv-gta-v-x86-compat` exists and was created from `main`.
- Base commit at branch creation: `107a010f2f305a664aad29451695df5938693ac5`.
- Project changes are confined to the working branch; `main` has not been intentionally modified.
- `docs/gta-v-x86-compat/M0.2-H-HOST-HARNESS-DESIGN.md` defines the standalone x86 host probe, bounded VM tests, accounting, concurrency/atomic tests, report schema, acceptance matrix, and implementation order.

## Current engineering state

- M0.1 guest-memory, address-range, fault, atomic-operation, and execution-gate designs are documented.
- M0.2 host-feasibility stop/go criteria are documented in `M0.2-HOST-FEASIBILITY-GATE.md`.
- The standalone Win32/x86 harness is under `src/host_feasibility/`; build and run scripts are under `build/`.
- Implemented read-only probe: OS identity via `RtlGetVersion`, process/native `SYSTEM_INFO`, WOW64 query, PE32/I386 and actual LAA-bit inspection, `VirtualQuery` range aggregation, and JSON/text report output.
- Implemented opt-in `--vm-test`: 1/4/16-MiB reserve/release probes; a 4-MiB commit, page-touch, decommit, and release lifecycle guarded by a 68-MiB available-pagefile threshold; and process/system memory snapshots at VM lifecycle checkpoints.
- VM-03 creates a contiguous 16-MiB arena using 256 exact-address 64-KiB reservations, releases alternating slots, verifies the largest free run is 64 KiB, rejects a 128-KiB exact-address allocation across a reserved boundary, and now verifies the entire arena is free after cleanup.
- VM-04 performs three reserve/commit/touch/decommit/release repeatability cycles (64-KiB reservation, 16-KiB commit per cycle).
- VM-05 requests one byte of commit in four separated pages, verifies one committed page per request and reserved gaps, then verifies cleanup.
- VM-01A/B/C, VM-02, VM-03, VM-04, and VM-05 expose structured logical allocation ledgers in JSON; successful/skipped tests require all ledger counters to return to zero. VM-02 and VM-05 track commit/touch details; VM-03 tracks each of its 256 reservations.
- The current maximum test-owned VA remains below the 32-MiB design cap; maximum committed/touched memory remains 4 MiB. Tests are opt-in; default invocation is read-only.
- The VM ledger covers all VM-01 through VM-05 virtual-memory reservations and commit/touch counters. A separate C++ allocation tracker now counts requested payload bytes and allocation counts for global `new`/`new[]` plus the explicit `CppTrackingAllocator` used by harness vectors, strings, and string streams. It deliberately excludes raw `malloc` elsewhere, `HeapAlloc`, `VirtualAlloc`, allocator header/slack bytes, OS heap overhead, and report file buffers/serialization after the final snapshot. This is not a complete process-wide heap profiler.
- `MEM-03` tests an 8-KiB global `new[]`, a 4-KiB tracked vector, a 4,096-character tracked string, and a tracked string stream; each allocation is observed and each cleanup restores the prior live-byte/allocation-count baseline.
- `MEM-04` tests the ordinary throwing scalar `operator new` path with an 8-byte allocation, verifies 8-byte pointer alignment, exact accounting deltas, and cleanup restoration.
- C++ heap metadata is captured after all tests and before report serialization, then written to both JSON and text reports. The report explicitly identifies the measurement boundary and excluded allocation sources.
- VM-01–VM-05 now capture `VirtualAlloc`, `VirtualFree`, and `VirtualQuery` errors at each API call. Multi-step tests preserve the first relevant failure; successful APIs followed by an incorrect state use `ERROR_INVALID_DATA` rather than a stale last-error value.
- Synchronization/event/shutdown and Interlocked/CPU tests remain unimplemented.
- The text report now preserves the JSON report's run metadata, OS/process/PE identity, system-memory counters, address-space aggregates, per-test details/errors, per-test timing, and structured allocation ledgers.
- `MEM-01` is an accounting summary of the VM-02 lifecycle; its timing interval intentionally mirrors VM-02 rather than measuring only summary-row serialization.
- GitHub Actions run `46248716998` completed successfully on 2026-11-29 for the guarded VM-02 commit/touch lifecycle, structured zeroed allocation ledger, three VM-04 repeatability cycles, and existing probe/VM checks.
- GitHub Actions run `46248804705` completed successfully for VM-05 small-block page backing: four separated 4-KiB pages committed by one-byte requests, reserved gaps verified, and all VM-05 ledger counters returned to zero.
- Final combined harness CI run `46248886328` passed on commit `d21256a2043f881cfbead7a0b327e3502481fb98`. It validated VM-02 through VM-05, including full-arena cleanup, the 68-MiB threshold, the zeroed VM-02/VM-05 ledgers, three repeatability cycles, and the VM-05 page-backing check.
- Latest host harness artifact `host-feasibility-x86` was uploaded by run `46256739048` (artifact ID `15307524161`, SHA-256 `cc72b672796f75aad3fc80468cb4da1c240ba3158eaaf2bd1b2b0d1100cdb17c`). It expires 2026-12-13. This makes a target-PC run possible without installing the MSVC build toolchain.
- GitHub Actions run `46256211884` passed the complete x86 harness build, PE32/I386/LAA checks, probe, all bounded VM tests, MEM-02, MEM-03, MEM-04, JSON/text semantic parity for both `--vm-test` and `--probe`, and executable artifact upload.
- Latest combined run `46256739048` passed after the VM API error-provenance refactor. It repeated the x86 build, PE32/LAA checks, bounded tests, MEM-02/03/04, JSON/text parity for both modes, and artifact upload. No compiler warnings were reported.
- These CI results are hosted-runner validation only. They are not measurements from the target Windows 8.1 x86 PC.

## Known target-host constraints

- Windows 8.1 x86, 32-bit process.
- Intel Pentium Dual-Core E5200; Intel 64 capable, no VT-x.
- 3 GB installed RAM.
- Intel GMA 3100 integrated graphics.
- These constraints make a complete GTA V compatibility solution highly speculative; passing host memory tests would establish only a limited prerequisite.

## Evidence state

- Read-only process/OS/PE/VA probe: IMPLEMENTED; PE header reads are bounds/protection checked; latest GitHub x86 CI PASS (`46249802063`).
- Bounded reserve/release, guarded commit/touch/decommit/release, full-arena fragmentation cleanup, three-cycle repeatability, small-block page backing, commit-budget decision tests, and VM-01–VM-05 structured ledgers: IMPLEMENTED; latest GitHub Windows runner CI PASS (`46249419932`); target-host run pending.
- Process/system lifecycle memory snapshots: IMPLEMENTED; GitHub Windows runner CI PASS (`46246899332`); target-host accounting NOT RUN.
- Harness build: CI BUILD PASS; target Windows 8.1 x86 build/run NOT VERIFIED.
- Target-host process/VA measurements: NOT COLLECTED.
- Available-commit stop threshold: IMPLEMENTED for VM-02 (64-MiB headroom plus 4-MiB request); MEM-02 decision logic PASS in CI (`46249127514`).
- Structured logical allocation ledger: IMPLEMENTED for all VM-01–VM-05 virtual-memory allocations; CI PASS.
- C++ heap metadata tracking: PARTIAL but implemented for global `new`/`new[]` and the explicit counting allocator used by harness vectors, strings, and string streams. MEM-03 and MEM-04 PASS in CI run `46256211884`; raw `malloc` outside the allocator, `HeapAlloc`, `VirtualAlloc`, allocator overhead, OS heap overhead, and report serialization/file buffers are excluded.
- VM API error provenance: IMPLEMENTED for VM-01–VM-05; latest x86 harness build/report tests PASS in `46256739048`. Target-host failure behavior and deliberate failure-injection tests remain unverified.
- Run-level report timing: IMPLEMENTED for UTC start/end and elapsed milliseconds; CI PASS (`46249646240`). Per-test UTC start/end and monotonic QPC elapsed milliseconds: IMPLEMENTED for probe and VM test records. Full JSON/text semantic parity, including timing, VirtualAlloc ledgers, and C++ heap metadata, passed for both `--vm-test` and `--probe` in run `46256211884`.
- Commit-budget decision logic: IMPLEMENTED and unit-tested for unknown, below-threshold, exact-threshold, and above-threshold inputs; CI PASS.
- VM small-block backing and three repeatability cycles: IMPLEMENTED; CI PASS.
- SRWLOCK/event/shutdown tests: NOT IMPLEMENTED.
- Interlocked code-generation and CPU-path verification: NOT IMPLEMENTED.
- M0.2 feasibility gate: NOT PASSED.
- GTA V launch/gameplay and 30-FPS result: NOT ACHIEVED / NOT MEASURED.

## Next engineering actions

1. Run the uploaded `HostFeasibility.exe` on the actual Windows 8.1 x86 PC with `--probe` and `--vm-test`; upload both reports back into the project evidence.
2. Keep C++ heap accounting explicitly scoped; add further allocation APIs only when they can be instrumented without confusing requested bytes, allocator overhead, commit charge, and physical memory.
3. Add deliberate failure-injection tests for VirtualAlloc/VirtualFree cleanup and error propagation, then implement SRWLOCK, stop/quiescent/resume event, shutdown/failure-injection, and Interlocked tests.
4. Evaluate M0.2 only after target-host measurements are collected.

## Integrity rules

- Do not claim implementation, test success, or GTA V compatibility without source code and repeatable evidence.
- A passing harness validates only its measured host prerequisites. It does not establish x64 execution, PE32+ loading, Win64 API compatibility, graphics compatibility, GTA V launch, or 30 FPS.
- Target-host gates remain NOT RUN until actual measurements are collected from the user's Windows 8.1 x86 machine.
