# Project Status — GTA V x86 Compatibility Layer

**Last updated:** 2026-11-30  
**Repository:** `mayank233233/iv-legacy-shader-engine`  
**Working branch:** `iv-gta-v-x86-compat`  
**Base branch:** `main`  
**Current phase:** M0.2-H host probe, bounded VM-01–VM-05 tests, scoped C++ heap metadata, VM API error-injection, SRWLOCK/event/shutdown tests, Interlocked/CPUID/disassembly validation, report parity and rollback-protected pair publication, static PE import audit, dynamic `GetProcAddress` source inventory, and runtime deployment checks implemented and CI-validated; target-host execution pending. M0.3 30-FPS feasibility research documented; native x64 ABI-01–ABI-12 reference baseline passed on hosted x64 CI; guest translation remains unimplemented and no M1/renderer work is authorised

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
- SRW timeout failure-path hardening: `ConcurrencyTests.cpp` now reads the non-atomic 64-bit protected counter only after all worker threads have joined. If a worker remains unjoined after timeout/cancellation, the report marks `actual_counter_known=no` instead of racing a live worker. This source-level correction is commit `a65d6f26f688f95d5cab8e396be735ccf98a99ff`; hosted run #154 passed the normal suite, but the timeout branch itself was not dynamically forced.
- The text report now preserves the JSON report's run metadata, OS/process/PE identity, system-memory counters, address-space aggregates, per-test details/errors, per-test timing, and structured allocation ledgers. Its summary separately counts FAIL, ABORTED, SKIP, and NOT_RUN records, with CI parity assertions against the JSON records.
- `ReportWriter.cpp` calculates `test_coverage` from exact test-ID multiplicity. The report says `PASS` only when the probe, VM suite, and sync/atomic suite are all complete exactly once and every test is PASS. Partial modes are explicitly `INCOMPLETE`; failures/aborts produce `FAIL`.
- Report-pair publication: IMPLEMENTED with staged temporary files, backups of pre-existing outputs, sequential `MoveFileExA` publication, and best-effort reverse-order rollback when a publication operation reports failure. `--report-self-test` validates initial pair creation, injected failure on the second replacement, restoration of the previous JSON/text pair, successful replacement, and rejection of a directory at the text-report destination without partially replacing JSON; hosted CI run `46260079683` passed. This is rollback-protected publication, not crash-atomic storage: process termination or power loss between the two final renames can still leave an incomplete pair, concurrent writers are not serialized, and failed rollback/backup cleanup can leave recovery files.
- `MEM-01` is an accounting summary of the VM-02 lifecycle; its timing interval intentionally mirrors VM-02 rather than measuring only summary-row serialization.
- `MEM-05` deliberately passes an invalid zero-sized `VirtualAlloc` request and an invalid `VirtualFree(MEM_RELEASE)` size. It verifies the originating `ERROR_INVALID_PARAMETER` code, that the failed release preserves the reservation, that invariant mismatches map to `ERROR_INVALID_DATA`, and that cleanup returns the ledger to zero.
- `SYNC-01` runs two workers for 20,000 protected increments each; it verifies a final count of 40,000, exactly one simultaneous lock owner, and joined threads.
- `SYNC-02` runs eight stop/quiescent/resume cycles using a manual-reset quiescent event and an auto-reset resume event. It injects 48 deterministic scheduler delays across stop publication, park, and resume handoff, and verifies eight resume acknowledgements.
- `SYNC-03` verifies shutdown while active, parked, and between work units; detects and joins an injected worker early exit; and injects a closed work-event handle to verify `ERROR_INVALID_HANDLE` (6), worker exit/error reporting, and event-handle cleanup. `ResetEvent`/`SetEvent` API failures and event-handle close failures are reflected in the test result.
- `ATOM-01` verifies 32-bit and 64-bit compare-exchange, two-worker contention with 40,000 final 32/64-bit increments, and CPUID `CMPXCHG8B` support. The CI build's `DUMPBIN /DISASM` step independently confirms that the x86 executable contains `lock cmpxchg8b` instructions.
- GitHub Actions run `46248716998` completed successfully on 2026-11-29 for the guarded VM-02 commit/touch lifecycle, structured zeroed allocation ledger, three VM-04 repeatability cycles, and existing probe/VM checks.
- GitHub Actions run `46248804705` completed successfully for VM-05 small-block page backing: four separated 4-KiB pages committed by one-byte requests, reserved gaps verified, and all VM-05 ledger counters returned to zero.
- Final combined harness CI run `46248886328` passed on commit `d21256a2043f881cfbead7a0b327e3502481fb98`. It validated VM-02 through VM-05, including full-arena cleanup, the 68-MiB threshold, the zeroed VM-02/VM-05 ledgers, three repeatability cycles, and the VM-05 page-backing check.
- Static Win32 API import-surface audit: `build/verify_host_feasibility_imports.py` parses PE32 import descriptors and named thunks, then requires an exact match to `build/host_feasibility_win81_imports.json`. The run-151 executable contains 109 named imports from `KERNEL32.dll` only; unlisted DLLs, symbols, missing entries, ordinal imports, malformed PE inputs, non-empty delay-load directories, out-of-bounds data-directory counts, and unreviewed manifest drift are rejected by the parser/CI self-tests. Run `46260310961` passed. This detects static import drift; dynamic lookups are separately inventoried below.
- Dynamic API source inventory: `build/verify_host_feasibility_dynamic_apis.py` scans all harness `.cpp`/`.h` files and exactly matches literal `GetProcAddress` lookups against `build/host_feasibility_win81_dynamic_apis.json`. Run `46260310961` (#151) passed the self-tests and live-source check. The only entries are optional `ntdll.dll!RtlGetVersion` (OS version; P-OS becomes SKIP if unavailable/failing) and optional `kernel32.dll!IsWow64Process` (WOW64 status; `wow64_known` remains false if unavailable/failing). The checker rejects new/unlisted lookups, non-literal symbol names, unsupported module expressions, and unbound module variables. This audits source intent; it does not verify runtime export resolution. Microsoft documents `IsWow64Process` as available from Windows Vista / XP SP2, and `RtlGetVersion` via Ntdll from Windows 2000; `IsWow64Process2` starts at Windows 10 version 1709 and is not an available fallback for this Windows 8.1 target ([IsWow64Process](https://learn.microsoft.com/en-us/windows/win32/api/wow64apiset/nf-wow64apiset-iswow64process), [RtlGetVersion](https://learn.microsoft.com/en-us/windows/win32/devnotes/rtlgetversion), [IsWow64Process2](https://learn.microsoft.com/en-us/windows/win32/api/wow64apiset/nf-wow64apiset-iswow64process2)).
- The harness now links with `/MT` (static MSVC/UCRT runtime). CI run `46260310961` passed the x86 build, PE32/LAA checks, static and dynamic API audits, complete suite, JSON/text parity, and dependency scan. `DUMPBIN /DEPENDENTS` reported only `KERNEL32.dll`; no dynamic VCRUNTIME, MSVCP, UCRTBASE, or API-set CRT DLL dependency was found. A standalone harness therefore does not require installing the Visual C++ redistributable for those runtimes. This does not by itself prove every Windows 8.1 API dependency is available; the target run remains necessary.
- Latest host harness artifact `host-feasibility-x86` was uploaded by successful workflow run `46294275252` (#154), built from source `a65d6f26f688f95d5cab8e396be735ccf98a99ff` (artifact ID `15323347308`, ZIP SHA-256 `1a515d2b99d3950f9c1f923250de164a46e692100a6117483c885a0e9b9d3f5d`). It expires 2026-12-13 at 18:16:58 UTC. The ZIP checksum was independently verified after download; its 328,192-byte executable is PE32/I386 and LARGE_ADDRESS_AWARE. It includes `--probe`, `--vm-test`, `--sync-test`, `--all`, and `--report-self-test`; the executable is PE32/I386, LARGE_ADDRESS_AWARE, with 109 static imports from `KERNEL32.dll`.
- GitHub Actions run `46256211884` passed the complete x86 harness build, PE32/I386/LAA checks, probe, all bounded VM tests, MEM-02, MEM-03, MEM-04, JSON/text semantic parity for both `--vm-test` and `--probe`, and executable artifact upload.
- Latest combined run `46256739048` passed after the VM API error-provenance refactor. It repeated the x86 build, PE32/LAA checks, bounded tests, MEM-02/03/04, JSON/text parity for both modes, and artifact upload. No compiler warnings were reported.
- GitHub Actions run `46260079683` passed after report-pair rollback, directory-target rejection, and Win32 error-capture hardening.
- Separate full repository Windows x86 build: PASS on the same source revision `c6f8427f5b4c744f1de60e29531cb1bb5cacda1e` (Actions run `46260079662`, workflow run #574). This validates the repository's existing Windows x86 build pipeline. It is separate from the host-feasibility harness workflow and does not establish Windows 8.1 target-host compatibility.
- Separate existing repository Windows x86 build: PASS on source `a65d6f26f688f95d5cab8e396be735ccf98a99ff` (Actions run `46294275286`, workflow run #580). Its SM2 shader compilation, x86 D3D9 probe, GTA IV telemetry ASI build, and D3D9 hook smoke test passed. This is the existing GTA IV pipeline, not a GTA V compatibility test.
- Separate repository Windows x86 build: PASS on source `3ca867f80735ca767696ee7a3e9cb1051cea0dbb` (Actions run `46447209317`, workflow run #583). This verifies the existing Windows x86 build pipeline; it is not GTA V compatibility evidence.
- These CI results are hosted-runner validation only. They are not measurements from the target Windows 8.1 x86 PC.

## Known target-host constraints

- Windows 8.1 x86, 32-bit process.
- Intel Pentium Dual-Core E5200; Intel 64 capable, no VT-x.
- 3 GB installed RAM.
- Intel GMA 3100 integrated graphics.
- These constraints make a complete GTA V compatibility solution highly speculative; passing host memory tests would establish only a limited prerequisite.

## M0.3 feasibility research

- Research document: [M0.3 — 30 FPS Feasibility Research](M0.3-30FPS-FEASIBILITY-RESEARCH.md). This is a research-only milestone; no runtime, renderer, game files, or shared implementation code were changed.
- Rockstar's published GTA V Legacy minimum is Windows 10 64-bit, Intel Core 2 Quad Q6600 (4 CPUs), 4 GB RAM, and a GeForce 9800 GT / Radeon HD 4870 class GPU (DirectX 10/10.1/11). This target PC is below those published minimums in OS, CPU core count, memory, and graphics capability ([Rockstar requirements](https://support.rockstargames.com/articles/lMQXeP2Z1mN3g9oZiBZFR/grand-theft-auto-v-pc-system-requirements)).
- Intel documents GMA 3100 as DirectX 9.0c / Shader Model 2.0-class graphics; it does not meet the published DX10/10.1/11 GPU class ([Intel G31 specifications](https://www.intel.com/Assets/PDF/prodspec/DG31PR-tps.pdf), [Microsoft feature-level table](https://learn.microsoft.com/en-us/windows/win32/direct3d11/overviews-direct3d-11-devices-downlevel-intro)).
- CPU/OS distinction: the E5200 is Intel 64-capable; the current x64-native execution blocker is Windows 8.1 x86, not a 32-bit-only CPU. Intel lists VT support for the E6000 series, not E5000, so this E5200 lacks VT-x; that rules out a VT-x VM path but does not make software DBT impossible. See the added subsection and Intel/Microsoft references in M0.3.
- No defensible local FPS estimate exists because there is no x64 execution path, Win64 API coverage, graphics path, game launch, or target gameplay benchmark. 30 FPS at 640×400 remains an aspiration, not a forecast. Remote rendering is a separate mode and must not be reported as local performance.
- M0.3 includes a research-only P1 x64 execution preflight and a separate [ABI/unwind conformance matrix](M0.3-P1-X64-ABI-CONFORMANCE-MATRIX.md). Native x64 reference fixtures for ABI-01 through ABI-12 passed hosted workflow run #3; the matrix records their exact scope and uncovered sub-cases. ABI-13–15, guest-state, and unwind cases remain untested. No DBT or loader code was started; exact game/dependency versions still need to be pinned before conditional ABI and instruction requirements can be classified.
- M0.3 authorises no renderer, optimisation layer, broad x64 translation, or M1 work. The actual Windows 8.1 x86 M0.2 target-host report remains the immediate stop/go dependency.

## Evidence state

- Native x64 ABI reference baseline: hosted workflow run #3 (ID `46447209388`) passed the 12 concrete ABI-01–ABI-12 fixtures on Windows Server 2022 x64 with MSVC 14.44.35207 / Visual Studio 17.14.45 / Windows SDK 10.0.26100.0. Artifact ID `15391638895`, archive SHA-256 `2d96b284e0c6d342d670230959b02e91a7da02f5000f6a2a2408e8952327a086`, expires 2026-12-14 15:10:44 UTC. This is native-reference evidence only; it is not guest-translator or target-PC validation.
- Read-only process/OS/PE/VA probe: IMPLEMENTED; latest hosted x86 CI PASS (run 46294275252, #154); target Windows 8.1 x86 measurements NOT COLLECTED.
- Bounded VM-01–VM-05 reserve/commit/decommit/fragmentation/repeatability/small-block tests and zeroed VM allocation ledgers: IMPLEMENTED; hosted-runner CI PASS (run 46260079683); target-host behavior remains unmeasured.
- Process/system memory lifecycle snapshots and the 68-MiB VM-02 commit stop threshold: IMPLEMENTED and CI-validated; target host must independently report whether this threshold permits or skips the bounded page-touch phase.
- C++ heap metadata tracking: SCOPED implementation for global new/new[] and explicit tracked vector/string/string-stream allocators; MEM-03/MEM-04 CI PASS. It measures requested payload only and excludes raw malloc outside the tracked allocator, HeapAlloc, VirtualAlloc, allocation overhead, OS heap overhead, and report serialization/file buffers. It is not a complete process-wide profiler.
- VM API error provenance: VM-01–VM-05 capture originating API failures; MEM-05 error-injection and cleanup/recovery CI PASS (run 46260079683).
- Synchronization: SYNC-01 SRWLOCK mutual exclusion, SYNC-02 eight stop/resume cycles with 48 scheduling-delay injections, and SYNC-03 shutdown/early-exit/invalid-event cleanup are implemented and CI PASS (run 46260079683).
- Atomics: ATOM-01 32/64-bit CAS and contention tests plus CPUID CMPXCHG8B check implemented; the CI PE32 binary contains the expected lock cmpxchg8b instruction. Hosted-runner result is not evidence of the E5200's runtime result.
- Windows 8.1 static import audit: run-151 PE32 binary's 109 named imports from KERNEL32 match the reviewed manifest (run 46260310961). Parser self-tests and negative drift tests pass; dynamic API source inventory also passed in the same run. Neither audit validates actual target Windows 8.1 loading.
- Complete --all suite: hosted Windows runner PASS (run 46294275252, #154); all coverage flags true, every required test appears exactly once, every test record PASS, JSON/text parity and the dynamic API audit passed.
- Target-host executable artifact: host-feasibility-x86, Actions run 46294275252 (#154), artifact ID 15323347308, archive SHA-256 1a515d2b99d3950f9c1f923250de164a46e692100a6117483c885a0e9b9d3f5d, expires 2026-12-13 18:16:58 UTC.
- Target-host process/VA, memory-pressure, synchronization, and E5200 atomic measurements: NOT COLLECTED.
- M0.2 feasibility gate: NOT PASSED; all current PASS results are hosted-runner results.
- Minimal guest memory manager, x64 DBT, PE32+ loader, Win64 API compatibility, and graphics path: NOT IMPLEMENTED.
- GTA V launch/gameplay and 30-FPS result: NOT ACHIEVED / NOT MEASURED.

## Next engineering actions

1. On the actual Windows 8.1 x86 PC, download artifact 15323347308 from [Actions run 46294275252](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/46294275252), then follow docs/gta-v-x86-compat/M0.2-H-TARGET-HOST-RUNBOOK.md: run --probe first and --all second. Preserve the original JSON and text reports.
2. Review target-host VA range/largest-free-region data, VM-02 commit guard outcome, memory snapshots, C++ requested-payload counters, E5200 CMPXCHG8B support, synchronization outcomes, complete-suite coverage, and zeroed cleanup ledgers.
3. Do not start the M1 guest-memory prototype until the actual target-host report satisfies the M0.2 stop/go gate. Keep hosted CI and target-host evidence separate.
4. Expand native x64 reference coverage for the remaining ABI-01–ABI-12 sub-cases, then prepare native unwind-oracle fixtures for UNW-01 through UNW-04. Do not call these guest tests; translated-guest execution remains blocked until the execution engine and required gates are authorised.

## Integrity rules

- Do not claim implementation, test success, or GTA V compatibility without source code and repeatable evidence.
- A passing harness validates only its measured host prerequisites. It does not establish x64 execution, PE32+ loading, Win64 API compatibility, graphics compatibility, GTA V launch, or 30 FPS.
- Target-host gates remain NOT RUN until actual measurements are collected from the user's Windows 8.1 x86 machine.
