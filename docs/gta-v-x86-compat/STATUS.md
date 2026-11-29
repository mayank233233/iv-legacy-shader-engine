# Project Status — GTA V x86 Compatibility Layer

**Last updated:** 2026-11-29  
**Repository:** `mayank233233/iv-legacy-shader-engine`  
**Working branch:** `iv-gta-v-x86-compat`  
**Base branch:** `main`  
**Current phase:** M0.2 host-feasibility gate definition; implementation and measurements pending

## Verified repository actions

- Working branch `iv-gta-v-x86-compat` exists and was created from `main`.
- Base commit at branch creation: `107a010f2f305a664aad29451695df5938693ac5`.
- No files on `main` were changed by this project work.
- Added `docs/gta-v-x86-compat/M0.1-D-CONCURRENCY-REVIEW.md` with a proposed conservative execution, invalidation, and reclamation protocol.

## Current engineering state

- M0.1 specification drafted in `docs/gta-v-x86-compat/M0.1-SPEC.md`.
- Roadmap recorded in `docs/gta-v-x86-compat/ROADMAP.md`.
- M0.1-D design review revised: M0.2 will use one host execution worker, one guest thread active at a time, and an exclusive address-space gate for translated blocks and mutations.
- The earlier shared-execution proposal was rejected for the first prototype because mapping lifetime protection alone does not define concurrent guest data-memory semantics.
- Multi-threaded guest execution is deferred; x86 atomic semantics and precise fault behavior remain required even in the single-worker prototype.
- No code has been implemented.
- No acceptance tests have been run.
- No host memory feasibility measurements have been collected.
- The M0.1-D design is proposed, not yet validated by implementation or stress tests.

## Known host constraints

- Windows 8.1 x86, 32-bit host process.
- Intel Pentium Dual-Core E5200; Intel 64 capable, no VT-x.
- 3 GB installed RAM.
- Intel GMA 3100 integrated graphics.
- These constraints make a complete GTA V compatibility solution highly speculative; the memory subsystem is only one prerequisite.

## Next engineering actions

1. Review the revised M0.1-D single-worker profile; choose and verify the Windows 8.1 x86 exclusive lock primitive, safe-point request mechanism, lock order, and teardown behavior.
2. Define the supported atomic-operation subset and structured guest fault contract shared by the CPU engine and memory manager.
3. Resolve the Windows x64 guest user-address policy in M0.1-A.
4. Establish host VA ceiling and fragmentation measurement methodology for M0.1-H.
5. Implement a standalone memory-manager/concurrency harness only after these decisions are documented.

## Integrity rules

- Do not claim implementation, test success, or GTA V compatibility without source code and repeatable evidence.
- A memory-manager prototype passing its tests would validate only that subsystem, not the x64 execution, Windows API, or graphics layers.


## M0.1-G update — 2026-11-29

- Added `M0.1-G-GUEST-MEMORY-FAULT-CONTRACT.md`.
- Defined the separation between memory-manager fault reporting, CPU/DBT architectural interpretation, and guest exception delivery.
- Distinguished guest memory faults from runtime failures.
- Specified guest fault metadata, cross-page/partial-progress rules, guard-page handling boundary, atomic-operation requirements, and protected backing-pointer lifetime.
- Added a minimum acceptance-test matrix. All tests remain NOT RUN.
- No executable implementation or host measurements were added.


## M0.1 atomic-operation update — 2026-11-29

- Added `M0.1-ATOMIC-OPERATIONS.md` with a restricted initial 32-bit/64-bit aligned, page-contained operation profile.
- Selected Windows InterlockedCompareExchange and InterlockedCompareExchange64 as candidate host primitives; the 64-bit API requires 8-byte alignment and provides a full memory barrier.
- Defined compare-exchange retry loops as the proposed implementation basis for selected RMW families; successful CAS is the linearization point.
- Required inspection of generated x86 code and runtime CPU capability before accepting the host path.
- Explicitly deferred byte/word forms, CMPXCHG16B, misaligned and page-crossing operands, and other unimplemented forms.
- Clarified that valid but unsupported guest instructions are runtime coverage gaps, not guest #UD or memory faults.
- Updated the M0.1-G fault contract with this distinction.
- No implementation, generated-code inspection, benchmark, or tests have been completed.


## M0.1-A address-range policy update — 2026-11-29

- Added `M0.1-WINDOWS-X64-ADDRESS-RANGE-POLICY.md`.
- Microsoft documents up to 128 TB of user-mode virtual address space for an x64 process on Windows 8.1; Windows 8 and earlier are listed at 8 TB.
- Selected 48-bit canonical addressing and the lower canonical half as the initial Windows 8.1 x64 user-mode candidate range.
- Kept exact Windows application minimum/maximum endpoints and boundary reservations open pending version-specific verification. Canonicality does not mean every address is allocatable.
- Required guest `GetSystemInfo` to expose guest-profile application bounds, never the 32-bit host bounds.
- No implementation or tests were run; host VA feasibility remains a separate unresolved milestone.


## M0.1-G guard-page research update — 2026-11-29

- Verified Microsoft's Windows desktop guard-page contract: `PAGE_GUARD` is a one-shot modifier, cannot be combined with `PAGE_NOACCESS`, raises `STATUS_GUARD_PAGE_VIOLATION` on access, and is cleared when the exception is raised.
- Later accesses are governed by the underlying page protection unless the guard bit is re-established; a guard exception during a system service typically causes that service to fail.
- Updated the fault contract and M0.1 specification with the state-transition rule.
- Implementation, exact guest exception-context behavior, and all tests remain pending.


## M0.1-D execution-gate research update — 2026-11-29

- Added `M0.1-D-EXECUTION-GATE-AND-SAFEPOINT.md`.
- Selected Windows `SRWLOCK` exclusive mode as the initial gate candidate. Microsoft documents SRW APIs as supported from Windows Vista, covering the Windows 8.1 host.
- Accounted for non-recursive ownership and lack of FIFO/fairness: one mutation coordinator, an interlocked stop request, worker-quiescent/resume events, and bounded translated-block safe points.
- Updated the concurrency review and M0.1 specification.
- No source implementation, x86 code-generation inspection, stress test, or benchmark has been completed.


## M0.1-D event protocol correction — 2026-11-29

- Reviewed the safe-point event cycle for back-to-back mutations.
- Specified a manual-reset worker-quiescent event (reset before each stop request) and an auto-reset resume event (never manually reset between cycles).
- This prevents a subsequent mutation from clearing a resume signal before the worker consumes it.
- Updated the execution-gate and concurrency-review documents. This is a documentation-level correctness refinement; no event implementation or stress test has run.


## M0.2 host-feasibility gate — 2026-11-29

- Added `M0.2-HOST-FEASIBILITY-GATE.md` as the next engineering gate before a general memory-manager implementation.
- Defined staged checks for the exact x86 process VA envelope, fragmentation, backing-memory accounting, SRWLOCK/event stress, Interlocked code generation, and a minimal end-to-end guest-memory prototype.
- Added explicit stop/go criteria. M1 implementation is authorized by the engineering plan only after the host feasibility gates pass; a failed gate is a valid stop decision.
- Defined a 30-FPS measurement contract: sustained frame-time and percentile reporting in repeatable gameplay. Low resolution alone is not treated as a solution to CPU, API, memory, or graphics bottlenecks.
- Current host VA measurements, harness, stress tests, memory measurements, DBT, loader, API layer, graphics path, GTA V launch, and 30-FPS result remain absent.
- This change is documentation only. No code was implemented and no tests were run.
