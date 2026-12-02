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
| M0.3 | 30-FPS feasibility research | Research/native-reference only; ABI-01–ABI-12 and native unwind checks UNW-01–UNW-06/UNW-08 passed three identical hosted x64 runs; guest translator, guest unwinder and renderer remain unimplemented; target remains unproven |
| M1 | Minimal guest memory-manager prototype | BLOCKED until actual target-host M0.2 gates pass |

## M0.2 current evidence

The standalone x86 host-feasibility harness is implemented under `src/host_feasibility/`, with build/run scripts under `build/`. It includes read-only process/OS/PE/VA inspection, bounded VM tests, scoped C++ allocation accounting, synchronization/atomic tests, report validation and API import/source audits.

Hosted Windows CI workflow run #154 ([run ID 46294275252](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/46294275252)) passed the complete `--all` suite and uploaded artifact `15323347308`. These results validate the harness on the hosted runner only.

**Not verified:** execution on the actual Windows 8.1 x86 PC, target process VA envelope, target memory/commit behavior, E5200 runtime atomic behavior, and target synchronization behavior.

**M0.2 remains NOT PASSED** until the target-host runbook is followed and the actual report satisfies the documented acceptance criteria. Do not treat hosted CI as target-PC evidence.

## M0.3 research

See [M0.3 — 30 FPS Feasibility Research](M0.3-30FPS-FEASIBILITY-RESEARCH.md) and the separate [P1 x64 ABI/unwind conformance matrix](M0.3-P1-X64-ABI-CONFORMANCE-MATRIX.md).

The document evaluates Sodium, Lithium, FerriteCore, ImmediatelyFast, Krypton, Entity Culling, ModernFix and lessons from Pinnacle as architectural analogies. It also records adaptive workload control, profile-guided translation, state shadowing, conservative visibility, reduced render graphs and remote rendering as a separate mode.

M0.3 remains feasibility research and native-reference testing only. Native ABI-01–ABI-12, unwind UNW-01–UNW-06, and bounded test-only UNW-08 metadata-shape checks have passed three identical hosted runs. UNW-05 covers one chained-record link; UNW-06 checks handler metadata retrieval but does not invoke handlers or deliver a real exception; UNW-08 is not a PE parser. Multi-hop chains, actual handler dispatch, UNW-07/09, and guest translation remain untested. No guest translator, PE32+ process loader, or guest unwinder has been tested. This does not authorise renderer, game-engine-hook, simulation-throttling, or broad x64-translation implementation. The game has not been launched through this compatibility layer and there is no valid FPS baseline.

## Native x64 reference checkpoints

Hosted Windows x64 workflow run #9 ([run ID 46465884091](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/46465884091)) passed the expanded ABI-01–ABI-12 reference corpus three times with byte-identical textual output. It uploaded artifact `15399659213` (SHA-256 `65625fae015f7804395de210fea83b7caaaaab2307970d4e2fb8705a5818255c`). The artifact was downloaded and independently checked against the published digest; all packaged-file hashes matched its SHA256 manifest and all three result files were byte-identical, each reporting 12/12. This validates only the native x64 reference side. ABI-13–15, STATE-01–04, UNW-07, UNW-09, multi-hop chain behavior, handler invocation/dispatch, and all translated-guest behavior remain untested.

Hosted Windows x64 workflow run #6 ([run ID 46633729323](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/46633729323)) passed UNW-01–UNW-04 three times with byte-identical textual output. It uploaded artifact `15480756713` (SHA-256 `7b7ccfef8bd2416f456fbf39392a70eb5e65e22a5bcb6f9b1e9c857ef8e23f58`). The ZIP digest was verified against GitHub; all 11 packaged manifest entries matched, the executable is PE32+ AMD64, and the three output files were byte-identical. The tests exercise the native Windows unwinder only; they do not test a guest unwind implementation or inject a real GTA V exception.

Hosted Windows x64 workflow run #9 ([run ID 46872743493](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/46872743493)) passed UNW-01–UNW-06 and bounded test-only UNW-08 checks three times with byte-identical textual output. Artifact `15599527426` reports ZIP SHA-256 `9fe73adfddeab759601c933252d562f9b0331313c604176c511a48766f15732d` and expires 2026-12-16 11:36:06 UTC. UNW-05 checks one native dynamic-table chain link; UNW-06 checks native handler pointer/language-data retrieval only, not handler invocation or exception dispatch; UNW-08 exercises a test-only shape/table validator, not a PE parser. No guest unwind implementation, multi-hop chain traversal, or real application exception has been tested.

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
