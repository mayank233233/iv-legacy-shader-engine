# GTA V x86 Compatibility Layer — Roadmap

**Branch:** `iv-gta-v-x86-compat`  
**Current milestone:** M0.1 specification and design review  
**Implementation status:** No implementation committed

## Milestones

| Milestone | Scope | Status |
|---|---|---|
| M0.1-A | Guest address model | Specified; exact Windows x64 user-range policy unresolved |
| M0.1-B | Region and page indexing | Proposed; not implemented/tested |
| M0.1-C | Lifecycle and protection | Specified conceptually; not implemented/tested |
| M0.1-D | Concurrency and reclamation | Revised single-worker/exclusive-gate design recorded; proposed, not implemented/tested |
| M0.1-E | Host resource accounting | Requirements specified; measurements pending |
| M0.1-F | Executable-memory coherence | Requirements specified; not implemented/tested |
| M0.1-G | Memory access semantics | Requirements specified; atomic subset/fault contract need resolution |
| M0.1-H | Host address-space feasibility | Test plan specified; measurements pending |
| M0.2 | Independent memory-manager prototype | Blocked on M0.1 decisions |

## M0.1-D design direction

The revised M0.2 baseline is deliberately single-worker:
- One host worker executes one guest thread at a time.
- Each translated block holds the address-space gate exclusively.
- Mapping changes, protection changes, code invalidation, and reclamation use the same gate after a safe point.
- Cached host pointers cannot escape the protected execution interval.
- Shared guest execution and lock-free reclamation are deferred until a correctness baseline and stress tests exist.
- This gate protects mapping lifetime; it does not replace instruction-correct x86 atomic semantics.

See [M0.1-D Concurrency Review](M0.1-D-CONCURRENCY-REVIEW.md) for the complete protocol, limitations, open decisions, and test matrix.

## Next actions

1. Review the single-worker gate, safe-point signaling, lock ordering, Windows lock primitive, and teardown behavior in M0.1-D.
2. Define supported atomic operations and the structured guest fault contract between memory manager and CPU engine.
3. Resolve the Windows x64 guest user VA policy.
4. Establish target-host VA limits and measurement methodology.
5. Implement a standalone memory manager and concurrency harness only after these decisions are documented.

## Important boundary

A successful M0.2 memory-manager prototype would not run GTA V. CPU translation, PE32+ loading, Win64 runtime/API compatibility, and graphics translation remain separate major milestones.
