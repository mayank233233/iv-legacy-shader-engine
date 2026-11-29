# Project Status — GTA V x86 Compatibility Layer

**Last updated:** 2026-11-29  
**Repository:** `mayank233233/iv-legacy-shader-engine`  
**Working branch:** `iv-gta-v-x86-compat`  
**Base branch:** `main`  
**Current phase:** M0.2-H read-only probe CI-validated; bounded VM and process/system memory snapshot slice implemented and CI-validated; target-host execution pending; target-host execution pending

## Verified repository actions

- Working branch `iv-gta-v-x86-compat` exists and was created from `main`.
- Base commit at branch creation: `107a010f2f305a664aad29451695df5938693ac5`.
- No files on `main` were changed by this project work.
- Added `docs/gta-v-x86-compat/M0.2-H-HOST-HARNESS-DESIGN.md` defining the standalone x86 host probe, bounded VM tests, accounting, concurrency/atomic tests, report schema, acceptance matrix, and implementation order.

## Current engineering state

- M0.1 guest-memory, address-range, fault, atomic-operation, and execution-gate designs are documented.
- M0.2 host-feasibility stop/go criteria are documented in `M0.2-HOST-FEASIBILITY-GATE.md`.
- M0.2-H design is documented. A first read-only source slice now exists under `src/host_feasibility/`, with dedicated build/run scripts under `build/`.
- Implemented read-only slice: shared result structures, CLI validation, RtlGetVersion OS identity, process/native `SYSTEM_INFO`, WOW64 query, PE32/I386 and actual LAA-bit inspection, `VirtualQuery` range aggregation, and JSON/text report output. Added opt-in `--vm-test` with independent 1/4/16-MiB reserve/release probes, a 4-MiB commit/touch/decommit/release lifecycle, and a 256 × 64-KiB reserve/release fragmentation pattern. The commit/touch/decommit phase also samples process `PrivateUsage`, working set, page faults, and system available physical/page-file values before reserve and after reserve, touch, decommit, and release.
- Added an isolated Windows x86 CI workflow. Run `46243578001` completed successfully on 2026-11-29: x86 compilation, PE32/I386/LAA verification, help/unknown-option exit behavior, actual read-only probe execution, and JSON schema/runtime self-checks all passed on the GitHub Windows runner.
- The harness is specified as an independent Win32/x86 executable, built with `/LARGEADDRESSAWARE` and independently checking its own PE header.
- Default invocation remains read-only. `--vm-test` is opt-in and caps test-owned VA at 17 MiB in its largest phase and committed/touched memory at 4 MiB; no retry loops are used. The first process/system memory accounting snapshots are implemented; stop thresholds, logical allocation ledgers, and synchronization tests remain unimplemented.
- The design distinguishes process VA, reserved VA, committed/private bytes, working set, system commit, and harness-owned logical allocation counts.
- The event test follows the manual-reset quiescent / auto-reset resume protocol already documented for M0.1-D.
- CI may compile and run synthetic/report tests, but CI measurements cannot substitute for the target PC's Windows 8.1 x86 measurements.

## Known host constraints

- Windows 8.1 x86, 32-bit process.
- Intel Pentium Dual-Core E5200; Intel 64 capable, no VT-x.
- 3 GB installed RAM.
- Intel GMA 3100 integrated graphics.
- These constraints make a complete GTA V compatibility solution highly speculative; the memory subsystem is only one prerequisite.

## Evidence state

- Read-only probe source: IMPLEMENTED; x86 CI compile and synthetic runtime validation: PASS (GitHub Windows runner, run `46243578001`).
- Bounded VM reserve/commit/decommit/fragmentation slice and lifecycle memory snapshots: IMPLEMENTED; GitHub Windows runner CI PASS (`46244058848`). Full repeatability/small-block subtests, stop thresholds/logical allocation ledgers, concurrency, and atomic test modules: NOT IMPLEMENTED.
- Harness build: CI BUILD PASS (GitHub Windows runner); not yet built on target Windows 8.1 x86 PC.
- Target-host process/VA measurements: NOT COLLECTED.
- Allocation/fragmentation tests: GitHub CI PASS (`46244058848`); target-host tests NOT RUN.
- Process/system lifecycle memory snapshots: GitHub CI PASS (`46244058848`); target-host accounting NOT RUN.
- SRWLOCK/event/shutdown tests: NOT RUN.
- Interlocked code-generation and CPU-path verification: NOT RUN.
- M0.2 feasibility gate: NOT PASSED.
- GTA V launch/gameplay and 30-FPS result: NOT ACHIEVED / NOT MEASURED.

## Next engineering actions

1. Review the CI-generated JSON/text report behavior and harden error handling/edge cases.
2. Add bounded reserve/commit/decommit/release and fragmentation tests with verified cleanup.
3. Add process/system memory accounting and conservative page-touch tests.
4. Add SRWLOCK/event/shutdown/failure-injection and atomic tests.
5. Extend synthetic validation for each new test module; CI results remain distinct from target-host evidence.
6. Run the executable on the actual Windows 8.1 x86 host when that becomes possible; only then evaluate M0.2 pass/fail.

## Integrity rules

- Do not claim implementation, test success, or GTA V compatibility without source code and repeatable evidence.
- A passing harness validates only its measured host prerequisites. It does not establish x64 execution, PE32+ loading, Win64 API compatibility, graphics compatibility, GTA V launch, or 30 FPS.
- The user currently cannot run tests on the target PC. Source and CI work may proceed, but target-host gates remain NOT RUN until actual measurements exist.
