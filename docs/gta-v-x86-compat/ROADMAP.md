# GTA V x86 Compatibility Layer — Roadmap

**Branch:** `iv-gta-v-x86-compat`  
**Current milestone:** M0.2 host-feasibility gate definition  
**Implementation status:** No implementation committed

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
| M0.2 | Host feasibility harness and go/no-go gate | Test plan documented; harness and measurements not implemented |\n| M1 | Minimal guest memory-manager prototype | Blocked on M0.2 host-feasibility pass |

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


## M0.1-G structured fault contract

A proposed contract is now recorded in [M0.1-G Guest Memory Fault Contract](M0.1-G-GUEST-MEMORY-FAULT-CONTRACT.md).

The contract distinguishes guest faults from runtime failures, preserves fault address/access metadata, assigns architectural exception interpretation to the CPU/DBT layer, defines cross-page and partial-progress constraints, and prohibits silent non-atomic fallback for unsupported atomic instructions.

**Status:** Documentation drafted; implementation and all acceptance tests pending.

## Next engineering sequence

1. Review and freeze the result/fault data model.
2. Specify the initial x64 atomic-operation subset and host implementation rules.
3. Verify Windows-compatible guard-page and guest exception behavior against authoritative documentation.
4. Resolve the configured Windows x64 user-address range.
5. Define the Windows 8.1 x86 execution-gate primitive and safe-point/teardown protocol.
6. Only then build the isolated memory-manager prototype and host feasibility harness.


## M0.1 atomic-operation specification

The proposed restricted host/guest operation profile is recorded in [M0.1 Atomic Operations](M0.1-ATOMIC-OPERATIONS.md).

Initial coverage is limited to selected naturally aligned, page-contained 32-bit and 64-bit operations using Windows Interlocked primitives as candidates. Byte/word forms, 128-bit operations, misaligned operands, page-crossing locked operands, and other deferred forms are not claimed as supported.

The design distinguishes an illegal LOCK encoding (guest #UD) from a valid instruction that the current runtime has not implemented (runtime coverage gap). Generated x86 code, CPU capability, EFLAGS behavior, and memory ordering still require implementation-level verification.

**Status:** Specification drafted; no implementation or tests.

## Updated next engineering sequence

1. Review and freeze the initial atomic opcode/form subset and fallback outcome.
2. Verify Windows 8.1 x86 API/toolchain behavior and generated code for 32-bit and 64-bit Interlocked primitives.
3. Resolve Windows x64 user-mode address-range rules.
4. Verify exact Windows guard-page and exception behavior.
5. Select and verify the Windows 8.1 x86 exclusive gate and safe-point/teardown protocol.
6. Design the host VA feasibility harness.
7. Implement the isolated memory-manager prototype only after the above contracts are stable.


## M0.1-A Windows x64 address-range policy

The provisional Windows 8.1 x64 guest policy is recorded in [M0.1 Windows x64 Address-Range Policy](M0.1-WINDOWS-X64-ADDRESS-RANGE-POLICY.md).

The profile uses 48-bit canonical addressing and the lower canonical half as the candidate user-mode range. Microsoft documents up to 128 TB of x64 user-mode VA on Windows 8.1 and later, versus 8 TB on Windows 8 and earlier. Exact Windows application minimum/maximum endpoints and reserved boundary behavior remain to be verified.

**Status:** Policy documented; no code or tests. Host 32-bit VA feasibility is still unresolved.


## M0.1-G Windows guard-page semantics

Microsoft's documented one-shot guard-page behavior is now recorded in [M0.1-G Guest Memory Fault Contract](M0.1-G-GUEST-MEMORY-FAULT-CONTRACT.md): the first qualifying access raises `STATUS_GUARD_PAGE_VIOLATION` and clears `PAGE_GUARD`; subsequent access follows the underlying protection unless the guest re-establishes the guard bit.

**Status:** Semantics documented; implementation and guest exception tests pending.


## M0.1-D Windows execution gate

The candidate exclusive gate and safe-point protocol are recorded in [M0.1-D Execution Gate and Safe-Point Protocol](M0.1-D-EXECUTION-GATE-AND-SAFEPOINT.md).

**Selection:** Windows SRWLOCK in exclusive mode, supported by the Windows Vista+ API baseline and therefore available on Windows 8.1. The protocol accounts for non-recursion and no fairness/FIFO guarantee by using a serialized mutation coordinator, stop-request flag, quiescent/resume events, and bounded translated blocks.

**Status:** API choice documented; actual x86 SDK/compiler and runtime stress verification pending. No implementation or tests.


## M0.2 host-feasibility gate

The staged feasibility plan is recorded in [M0.2 Host Feasibility Gate](M0.2-HOST-FEASIBILITY-GATE.md).

The sequence is now:
1. Measure the exact Windows 8.1 x86 process address-space envelope.
2. Test bounded allocations under realistic fragmentation.
3. Measure memory/commit costs for page backing and metadata.
4. Stress the exclusive execution gate, event protocol, and x86 atomic lowering.
5. Only after those gates pass, implement a minimal independent guest-memory prototype.

**Stop/go rule:** Do not begin broad DBT, PE32+ loader, Win64 API, or graphics implementation if the host feasibility gate fails. A successful M0.2 result validates only the measured host prerequisites, not GTA V compatibility.

**30-FPS target:** Retained as an aspiration. It requires repeatable full-game frame-time measurements; no current result exists. 640x400 output cannot by itself eliminate CPU, memory, API, or graphics bottlenecks.
