# Project Status — GTA V x86 Compatibility Layer

**Last updated:** 2026-11-29  
**Repository:** `mayank233233/iv-legacy-shader-engine`  
**Working branch:** `iv-gta-v-x86-compat`  
**Base branch:** `main`  
**Current phase:** M0.2-H host probe, bounded VM-01–VM-05 tests, scoped C++ heap metadata, VM API error-injection, SRWLOCK/event/shutdown tests, Interlocked/CPUID/disassembly validation, report parity, static Windows API import-surface audit, and runtime deployment checks implemented and CI-validated; target-host execution pending

## Verified repository actions

- Working branch `iv-gta-v-x86-compat` exists and was created from `main`.
- Base commit at branch creation: `107a010f2f305a664aad29451695df5938693ac5`.
- Project changes are confined to the working branch; `main` has not been intentionally modified.
- `docs/gta-v-x86-compat/M0.2-H-HOST-HARNESS-DESIGN.md` defines the standalone x86 host probe, bounded VM tests, accounting, concurrency/atomic tests, report schema, acceptance matrix, and implementation order.
- `docs/gta-v-x86-compat/M0.2-H-TARGET-HOST-RUNBOOK.md` documents artifact download, safe target-host commands, report locations, and interpretation limits. It does not claim the target PC has been tested.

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
- The opt-in `--sync-test` mode runs `SYNC-01` SRWLOCK mutual-exclusion, `SYNC-02` quiescent stop/resume, `SYNC-03` shutdown/worker-early-exit, and `ATOM-01` Interlocked tests. The new `--all` option runs both test suites after the read-only probe, producing an explicit complete-suite coverage result.
- The text report now preserves the JSON report's run metadata, OS/process/PE identity, system-memory counters, address-space aggregates, per-test details/errors, per-test timing, and structured allocation ledgers. Its summary separately counts FAIL, ABORTED, SKIP, and NOT_RUN records, with CI parity assertions against the JSON records.
- `ReportWriter.cpp` calculates `test_coverage` from exact test-ID multiplicity. The report says `PASS` only when the probe, VM suite, and sync/atomic suite are all complete exactly once and every test is PASS. Partial modes are explicitly `INCOMPLETE`; failures/aborts produce `FAIL`.
- Report-pair failure atomicity: NOT IMPLEMENTED. `ReportWriter.cpp` currently writes JSON and then text directly to their final paths. If creation or writing of the second file fails, the first may already have been replaced, leaving a partial or mismatched pair. Transactional staging/rollback or generation-marked report publication remains an engineering gap.
- `MEM-01` is an accounting summary of the VM-02 lifecycle; its timing interval intentionally mirrors VM-02 rather than measuring only summary-row serialization.
- `MEM-05` deliberately passes an invalid zero-sized `VirtualAlloc` request and an invalid `VirtualFree(MEM_RELEASE)` size. It verifies the originating `ERROR_INVALID_PARAMETER` code, that the failed release preserves the reservation, that invariant mismatches map to `ERROR_INVALID_DATA`, and that cleanup returns the ledger to zero.
- `SYNC-01` runs two workers for 20,000 protected increments each; it verifies a final count of 40,000, exactly one simultaneous lock owner, and joined threads.
- `SYNC-02` runs eight stop/quiescent/resume cycles using a manual-reset quiescent event and an auto-reset resume event. It injects 48 deterministic scheduler delays across stop publication, park, and resume handoff, and verifies eight resume acknowledgements.
- `SYNC-03` verifies shutdown while active, parked, and between work units; detects and joins an injected worker early exit; and injects a closed work-event handle to verify `ERROR_INVALID_HANDLE` (6), worker exit/error reporting, and event-handle cleanup. `ResetEvent`/`SetEvent` API failures and event-handle close failures are reflected in the test result.
- `ATOM-01` verifies 32-bit and 64-bit compare-exchange, two-worker contention with 40,000 final 32/64-bit increments, and CPUID `CMPXCHG8B` support. The CI build's `DUMPBIN /DISASM` step independently confirms that the x86 executable contains `lock cmpxchg8b` instructions.
- GitHub Actions run `46248716998` completed successfully on 2026-11-29 for the guarded VM-02 commit/touch lifecycle, structured zeroed allocation ledger, three VM-04 repeatability cycles, and existing probe/VM checks.
- GitHub Actions run `46248804705` completed successfully for VM-05 small-block page backing: four separated 4-KiB pages committed by one-byte requests, reserved gaps verified, and all VM-05 ledger counters returned to zero.
- Final combined harness CI run `46248886328` passed on commit `d21256a2043f881cfbead7a0b327e3502481fb98`. It validated VM-02 through VM-05, including full-arena cleanup, the 68-MiB threshold, the zeroed VM-02/VM-05 ledgers, three repeatability cycles, and the VM-05 page-backing check.
- Static Win32 API import-surface audit: `build/verify_host_feasibility_imports.py` parses PE32 import descriptors and named thunks, then requires an exact match to `build/host_feasibility_win81_imports.json`. The checked artifact contains 103 named imports from `KERNEL32.dll` only; unlisted DLLs, symbols, missing entries, and ordinal imports fail CI. Run `46258973405` passed this check. This detects static import drift; it does not test dynamic `GetProcAddress` lookups or prove Windows 8.1 runtime behavior.
- The harness now links with `/MT` (static MSVC/UCRT runtime). CI run `46258857746` passed the x86 build, PE32/LAA checks, complete suite, JSON/text parity, and dependency scan. `DUMPBIN /DEPENDENTS` reported only `KERNEL32.dll`; no dynamic VCRUNTIME, MSVCP, UCRTBASE, or API-set CRT DLL dependency was found. A standalone harness therefore does not require installing the Visual C++ redistributable for those runtimes. This does not by itself prove every Windows 8.1 API dependency is available; the target run remains necessary.
- Latest host harness artifact `host-feasibility-x86` was uploaded by run `46258973405` (artifact ID `15309576298`, ZIP SHA-256 `70b25f4a93aaa12a267776b9e2e3a887c0b59dd43db75f60aa773e5d8bc473e0`). It expires 2026-12-13 at 11:48:03 UTC. It includes `--probe`, `--vm-test`, `--sync-test`, and `--all`; the binary's static imports match the 103-name manifest. The matching separate Windows x86 build workflow also passed on the same source revision (run `46258857685`).
- GitHub Actions run `46256211884` passed the complete x86 harness build, PE32/I386/LAA checks, probe, all bounded VM tests, MEM-02, MEM-03, MEM-04, JSON/text semantic parity for both `--vm-test` and `--probe`, and executable artifact upload.
- Latest combined run `46256739048` passed after the VM API error-provenance refactor. It repeated the x86 build, PE32/LAA checks, bounded tests, MEM-02/03/04, JSON/text parity for both modes, and artifact upload. No compiler warnings were reported.
- GitHub Actions run `46258857746` passed after the latest shutdown/error-handling and wait-failure changes. It verified `test_coverage.probe_complete`, `vm_tests_complete`, `sync_tests_complete`, and `complete_suite` are all true; all required test IDs occur exactly once; every test is PASS; the overall report status is PASS; JSON/text parity matches for `build\\full-output`; test-status totals are consistent; and the standalone executable is uploaded.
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
- Harness build: CI BUILD PASS with `/MT`; `DUMPBIN /DEPENDENTS` confirms only `KERNEL32.dll` imported; exact 103-symbol static import-manifest check PASS (`46258973405`); target Windows 8.1 x86 build/run NOT VERIFIED.
- Target-host process/VA measurements: NOT COLLECTED.
- Available-commit stop threshold: IMPLEMENTED for VM-02 (64-MiB headroom plus 4-MiB request); MEM-02 decision logic PASS in CI (`46249127514`).
- Structured logical allocation ledger: IMPLEMENTED for all VM-01–VM-05 virtual-memory allocations; CI PASS.
- C++ heap metadata tracking: PARTIAL but implemented for global `new`/`new[]` and the explicit counting allocator used by harness vectors, strings, and string streams. MEM-03 and MEM-04 PASS in CI run `46256211884`; raw `malloc` outside the allocator, `HeapAlloc`, `VirtualAlloc`, allocator overhead, OS heap overhead, and report serialization/file buffers are excluded.
- VM API error provenance: IMPLEMENTED for VM-01–VM-05 and MEM-05; MEM-05 deliberately forces zero-size `VirtualAlloc` and invalid-size `VirtualFree` errors and verifies cleanup. Latest x86 CI PASS (`46258857746`); target-host API behavior remains unverified.
- `SYNC-02` scheduler stress: 8 event cycles and 48 deterministic scheduling delays; latest CI PASS (`46258857746`).
- `ATOM-01` emitted instruction evidence: x86 `DUMPBIN /DISASM` identifies `lock cmpxchg8b`; runtime CPUID reports support on the hosted runner and both CAS paths pass.
- Run-level report timing: IMPLEMENTED for UTC start/end and elapsed milliseconds; CI PASS (`46249646240`). Per-test UTC start/end and monotonic QPC elapsed milliseconds: IMPLEMENTED for probe and VM test records. Full JSON/text semantic parity, including timing, VirtualAlloc ledgers, and C++ heap metadata, passed for both `--vm-test` and `--probe` in run `46256211884`.
- Commit-budget decision logic: IMPLEMENTED and unit-tested for unknown, below-threshold, exact-threshold, and above-threshold inputs; CI PASS.
- Synchronization and atomic tests: IMPLEMENTED and CI PASS (`46258857746`); generated x86 `CMPXCHG8B` independently checked by DUMPBIN.
- VM small-block backing and three repeatability cycles: IMPLEMENTED; CI PASS.
- `--sync-test` is an independently selectable command-line mode; it runs SRWLOCK, event, shutdown, and atomic tests without mixing them into the VM test phase.
- `--all` is the explicit integrated mode; it runs the probe plus all VM/C++ heap/error and sync/atomic tests, and is CI-validated as a complete passing suite (`46258857746`).
- SRWLOCK mutual exclusion: IMPLEMENTED; `SYNC-01` CI PASS (`46258857746`).
- Stop/quiescent/resume event protocol: IMPLEMENTED; eight cycles and 48 scheduling delays CI PASS (`46258857746`).
- Shutdown and worker early-exit handling: IMPLEMENTED for active, parked, between-work-unit, injected early-exit, and invalid-work-event states. The invalid event produced `worker_exit=6` and `worker_error=6`, the worker was joined, all event handles were closed, and cleanup error was 0; `SYNC-03` CI PASS (`46258857746`).
- Interlocked 32/64-bit atomics: IMPLEMENTED; `ATOM-01` CPUID/contention CI PASS (`46258857746`).
- x86 64-bit CAS instruction evidence: `DUMPBIN /DISASM` found `lock cmpxchg8b` in the executable; CI PASS (`46258857746`). This verifies the emitted intrinsic path on the CI binary, not every possible runtime/helper path on every target OS.
- Complete-suite CI status: PASS on GitHub Windows runner (`46258857746`); this is not the M0.2 target-host gate.
- Static runtime deployment check: CI PASS (`46258857746`): harness built with `/MT`, import table reports only `KERNEL32.dll`, no dynamic Visual C++/UCRT runtime DLL imports.
- Static Win32 API import drift check: CI PASS (`46258973405`): 103 named imports in `KERNEL32.dll` exactly matched the checked-in manifest; dynamic imports and real Windows 8.1 execution remain separate gates.
- M0.2 feasibility gate: NOT PASSED. All current PASS results are from GitHub-hosted Windows runners, not the target Windows 8.1 x86 PC.
- GTA V launch/gameplay and 30-FPS result: NOT ACHIEVED / NOT MEASURED.

## Next engineering actions

1. Download the latest `HostFeasibility.exe` artifact `15309576298` from Actions run `46258973405`; run `HostFeasibility.exe --probe --output C:\HostFeasibility\probe`, then `HostFeasibility.exe --all --output C:\HostFeasibility\all` on the actual Windows 8.1 x86 PC. Preserve both JSON and text reports.
2. Review the target report for user-mode VA size, largest free region, 68-MiB commit guard behavior, C++ requested-payload counters, target CPU `CMPXCHG8B` support, synchronization timeouts, and cleanup. Hosted-runner support is not target-CPU evidence.
3. Keep the C++ heap tracker explicitly scoped; do not equate requested payload bytes with allocator overhead, commit charge, or physical memory.
4. Evaluate M0.2 only after target-host measurements are collected; do not start the guest-memory prototype before the host gate passes.

## Integrity rules

- Do not claim implementation, test success, or GTA V compatibility without source code and repeatable evidence.
- A passing harness validates only its measured host prerequisites. It does not establish x64 execution, PE32+ loading, Win64 API compatibility, graphics compatibility, GTA V launch, or 30 FPS.
- Target-host gates remain NOT RUN until actual measurements are collected from the user's Windows 8.1 x86 machine.
