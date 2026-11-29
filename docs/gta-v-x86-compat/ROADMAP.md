# GTA V x86 Compatibility Layer — Roadmap

**Branch:** `iv-gta-v-x86-compat`  
**Current milestone:** M0.1 specification  
**Implementation status:** No implementation committed

## Milestones

| Milestone | Scope | Status |
|---|---|---|
| M0.1-A | Guest address model | Specified; not implemented/tested |
| M0.1-B | Region and page indexing | Proposed; not implemented/tested |
| M0.1-C | Lifecycle and protection | Specified conceptually; not implemented/tested |
| M0.1-D | Concurrency and reclamation | Requirements specified; design open |
| M0.1-E | Host resource accounting | Requirements specified; measurements pending |
| M0.1-F | Executable-memory coherence | Requirements specified; not implemented/tested |
| M0.1-G | Memory access semantics | Requirements specified; not implemented/tested |
| M0.1-H | Host address-space feasibility | Test plan specified; measurements pending |
| M0.2 | Independent memory-manager prototype | Blocked on M0.1 decisions |

## Next actions

1. Resolve the guest Windows x64 user-address policy.
2. Define the execution-thread model and safe-point contract.
3. Define the memory access/fault interface between memory manager and CPU engine.
4. Establish target-host VA limits and measurement methodology.
5. Implement a standalone memory manager only after these decisions are documented.

## Important boundary

A successful M0.2 memory-manager prototype would not run GTA V. CPU translation, PE32+ loading, Win64 runtime/API compatibility, and graphics translation remain separate major milestones.
