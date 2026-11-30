# GTA V x86 Compatibility Layer — Roadmap

**Branch:** `iv-gta-v-x86-compat`  
**Current gate:** M0.2 target-host validation  
**Research track:** M0.3 30-FPS feasibility research documented; no optimisation implementation authorised  
**Target:** Windows 8.1 x86, E5200, 3 GB RAM, GMA 3100

## Milestones

| Milestone | Scope | Status |
|---|---|---|
| M0.1-A | Guest address model | Design documented; exact host/runtime limits still require validation |
| M0.1-B | Region and page indexing | Design documented; not implemented as a guest memory manager |
| M0.1-C | Lifecycle and protection | Design documented; guest runtime implementation pending |
| M0.1-D | Concurrency and reclamation | Single-worker/exclusive-gate design documented; guest runtime implementation pending |
| M0.1-E | Host resource accounting | Requirements documented; target-host measurements pending |
| M0.1-F | Executable-memory coherence | Requirements documented; runtime implementation pending |
| M0.1-G | Memory access semantics | Structured fault contract and restricted atomic profile documented; guest runtime implementation pending |
| M0.1-H | Host address-space feasibility | Test plan documented; target-host measurements pending |
| M0.2 | Host feasibility harness and stop/go gate | Harness implemented and hosted Windows x86 CI-validated; actual Windows 8.1 target-host run pending; M0.2 NOT PASSED |
| M0.3 | 30-FPS feasibility research | Research-only; twelve native ABI-01–ABI-12 fixtures passed three consecutive identical hosted x64 runs; no guest translator or renderer implementation; target remains unproven |
| M1 | Minimal guest memory-manager prototype | BLOCKED until actual target-host M0.2 gates pass |

## M0.2 current evidence

The standalone x86 host-feasibility harness is implemented under `src/host_feasibility/`, with build/run scripts under `build/`. It includes read-only process/OS/PE/VA inspection, bounded VM tests, scoped C++ allocation accounting, synchronization/atomic tests, report validation and API import/source audits.

Hosted Windows CI workflow run #154 ([run ID 46294275252](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/46294275252)) passed the complete `--all` suite and uploaded artifact `15323347308`. These results validate the harness on the hosted runner only.

**Not verified:** execution on the actual Windows 8.1 x86 PC, target process VA envelope, target memory/commit behavior, E5200 runtime atomic behavior, and target synchronization behavior.

**M0.2 remains NOT PASSED** until the target-host runbook is followed and the actual report satisfies the documented acceptance criteria. Do not treat hosted CI as target-PC evidence.

## M0.3 research

See [M0.3 — 30 FPS Feasibility Research](M0.3-30FPS-FEASIBILITY-RESEARCH.md) and the separate [P1 x64 ABI/unwind conformance matrix](M0.3-P1-X64-ABI-CONFORMANCE-MATRIX.md).

The document evaluates Sodium, Lithium, FerriteCore, ImmediatelyFast, Krypton, Entity Culling, ModernFix and lessons from Pinnacle as architectural analogies. It also records adaptive workload control, profile-guided translation, state shadowing, conservative visibility, reduced render graphs and remote rendering as a separate mode.

M0.3 is documentation and hypothesis triage only. The native x64 reference corpus passed twelve concrete baseline fixtures in three consecutive identical executions, but the P1 matrix is not complete and no guest translator has been tested. This does not authorise implementation of a renderer, game-engine hooks, simulation throttling, or broad x64 translation. The game has not been launched through this compatibility layer and there is no valid FPS baseline.

## Native x64 ABI reference checkpoint

Hosted Windows x64 workflow run #5 ([run ID 46448242573](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/46448242573)) passed twelve concrete ABI-01–ABI-12 baseline fixtures in three consecutive executions with identical textual output. It uploaded artifact `15392098371` (SHA-256 `325ffc7bbce74f630ce60ce8f8f5d7edb7ac12b19a3868ec1d2bedc5d1c2e7cf`). This is only the native reference side; the x86-hosted guest side, ABI-13–15, guest-state and unwind tests remain unimplemented/unrun.

## Required sequence

1. Run the M0.2 read-only `--probe` on the actual Windows 8.1 x86 host.
2. Run the bounded `--all` suite only as specified by `M0.2-H-TARGET-HOST-RUNBOOK.md`; retain the raw reports.
3. Review every host gate. Stop if any required test fails, is skipped, or violates cleanup/resource limits.
4. Only after M0.2 passes, decide whether a small M1 guest-memory prototype is justified.
5. Establish x64 execution, PE32+ loading, Win64 API coverage and a minimal graphics path as separate gates.
6. Only after a repeatable GTA V launch and gameplay baseline exists, begin isolated performance experiments.
7. Claim 30 genuine FPS only after repeatable gameplay frame-time measurements, including 1% lows and p95/p99 frame times.

## Non-negotiable boundary

A successful M0.2 harness run does not run GTA V. A memory-manager prototype does not establish x64 execution. x64 execution does not establish Win64 API compatibility. API compatibility does not establish graphics compatibility. A working graphics path does not establish playable performance.

Thirty FPS at 640×400 remains an aspiration, not a forecast or guarantee. Do not weaken correctness gates or substitute synthetic/hosted tests for target gameplay measurements.
