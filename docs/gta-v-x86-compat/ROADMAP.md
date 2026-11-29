# GTA V x86 Compatibility Layer — Roadmap

**Branch:** `iv-gta-v-x86-compat`  
**Current milestone:** M0.2-H host feasibility harness design  
**Implementation status:** Design complete; harness source not yet implemented

## Milestones

| Milestone | Scope | Status |
|---|---|---|
| M0.1-A | Guest address model | 48-bit canonical / Windows 8.1 128-TB user VA profile documented; exact application endpoints pending |
| M0.1-B | Region and page indexing | Proposed; not implemented/tested |
| M0.1-C | Lifecycle and protection | Specified conceptually; not implemented/tested |
| M0.1-D | Concurrency and reclamation | Revised single-worker/exclusive-gate design recorded; proposed, not implemented/tested |
| M0.1-E | Host resource accounting | Requirements specified; measurements pending |
| M0.1-F | Executable-memory coherence | Requirements specified; not implemented/tested |
| M0.1-G | Memory access semantics | Structured fault contract and restricted atomic-operation profile documented; implementation/tests pending |
| M0.1-H | Host address-space feasibility | Test plan specified; measurements pending |
| M0.2 | Host feasibility gate | Gate criteria documented; harness design now specified; source and measurements pending |
| M1 | Minimal guest memory-manager prototype | Blocked on M0.2 host-feasibility pass |

## M0.1-D design direction

The revised M0.2 baseline is deliberately single-worker:
- One host worker executes one guest thread at a time.
- Each translated block holds the address-space gate exclusively.
- Mapping changes, protection changes, code invalidation, and reclamation use the same gate after a safe point.
- Cached host pointers cannot escape the protected execution interval.
- Shared guest execution and lock-free reclamation are deferred until a correctness baseline and stress tests exist.
- This gate protects mapping lifetime; it does not replace instruction-correct x86 atomic semantics.

See [M0.1-D Concurrency Review](M0.1-D-CONCURRENCY-REVIEW.md) for the complete protocol, limitations, open decisions, and test matrix.

## M0.2-H host harness design

The detailed design is recorded in [M0.2-H Host Probe and Allocation Harness Design](M0.2-H-HOST-HARNESS-DESIGN.md).

The standalone executable is planned under `src/host_feasibility/`, with a dedicated x86 build script and no dependency on the GTA IV D3D9 probe or ASI. It will provide:

1. Read-only process/OS/PE32/LAA/VA probe.
2. Bounded reserve, commit, decommit, release, and fragmentation tests.
3. Separate private-byte, working-set, system-commit, and logical page-backing accounting.
4. SRWLOCK, stop/quiescent/resume event, shutdown, failure-injection, and Interlocked tests.
5. Canonical JSON report plus a text rendering with per-test statuses and explicit limitations.

Safety defaults: read-only `--probe`; opt-in bounded test modes; a 32-MiB maximum test-owned VA envelope; no more than 4 MiB committed/touched in initial tests; finite timeouts and mandatory cleanup. These are initial design caps, not measured host limits.

### Implementation sequence

1. Result model, CLI, report writer, process/PE probe.
2. Virtual-memory lifecycle and bounded fragmentation tests.
3. Memory accounting and page-touch tests.
4. SRWLOCK/event/shutdown/atomic tests.
5. x86 CI compile and synthetic report validation.
6. Target-host run and M0.2 pass/fail decision.

**Current status:** Design only. No harness code has been committed, built, or executed. The target host has not passed any M0.2 gate.

## Important boundary

A successful M0.2 harness result would justify only consideration of a small M1 guest-memory prototype. It would not run GTA V. CPU translation, PE32+ loading, Win64 runtime/API compatibility, and graphics translation remain separate major milestones. The 30-FPS target remains an aspiration without a measured result.
