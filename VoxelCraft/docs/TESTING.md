# Testing — 0.2.0

## Automated coverage

- Nibble-packed sky/block light storage.
- Chunk section indexing, block storage and invalid bounds.
- Negative world-coordinate conversion, including INT32_MIN.
- Dirty invalidation across chunk borders.
- Maximum resident chunk enforcement.
- Empty and single-block meshes.
- Greedy merge of a solid 16³ section: 1536 visible unit faces become 6 quads.
- Greedy merge of adjacent blocks.
- Neighbor-aware section boundary suppression.
- Per-chunk meshing suppresses faces between two loaded adjacent chunks.
- Chunk meshing suppresses faces across vertically adjacent 16-block sections.
- Chunk mesh vertices remain local to the chunk for model-view translation.
- Adjacent transparent-block face suppression.
- Player gravity and floor collision.
- Player horizontal wall collision.
- Voxel DDA block raycast with previous-cell and face-normal result.
- World save/load round trip, light preservation, CRC corruption rejection and transactional load behavior.

## Verification levels

- Source authored: yes.
- Windows x86 MSVC build: passed in GitHub Actions.
- Previous core tests: passed; physics and persistence tests are in the next CI run.
- Linux headless build and smoke test: added to CI; pending.
- Windows 8.1 runtime: not tested.
- E5200 / GMA 3100 runtime: not tested.
- Actual target-hardware performance: not measured.

CI success is not target-hardware certification.

## Latest CI verification — 2026-12-27

- Windows 2022 / MSVC Win32 configuration and Release compilation: passed.
- Windows core test suite: passed.
- Windows x86 application and source ZIP packaging: passed.
- Linux / GCC headless core build: passed.
- Linux core tests: passed.
- Headless world/meshing smoke test: passed.
- Downloaded executable inspection: PE32, Intel i386.
- Physical Windows 8.1 / Pentium E5200 / GMA 3100 runtime and performance: not tested.

Workflow run: https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/52108513658
