# Testing — 0.5.1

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
- Chunk unload refuses to discard player-edited chunks and dirties neighboring mesh entries.
- Terrain height generation is repeatable for a fixed seed.
- Render-distance streaming fills a 3×3 chunk region over bounded update budgets.
- Streaming preserves edited chunks when the player moves away.
- Streamer reports capacity backpressure without exceeding the resident chunk limit.
- Per-chunk file round-trip preserves blocks, sky light, block light and player-edited flag.
- Per-chunk CRC corruption is rejected without mutating the destination chunk.
- Streaming writes edited chunks, unloads them, and reloads edits when the player returns.
- Texture atlas packs equal-size RGBA tiles into a bounded power-of-two texture.
- Texture IDs map to distinct UV rectangles; greedy mesh vertices use those UV rectangles.
- World save/load round trip, light preservation, CRC corruption rejection and transactional load behavior.

## Verification levels

- Source authored: yes.
- Windows x86 MSVC build: passed in GitHub Actions.
- Windows x86 and Linux core test suites: passed, including physics, streaming, lighting, texture atlas, crafting, survival and persistence tests.
- Linux headless build and world/meshing smoke test: passed.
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

## 0.3.0 verification

CI run [52120596996](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/52120596996) completed successfully on commit `705497fd31434dcb06853adef17e5a787d3f427a`:
- Windows 2022 / MSVC Win32 configure and Release compile: passed.
- Windows core test suite: passed.
- Windows x86 application and source ZIP packaging: passed.
- Ubuntu 22.04 / GCC headless build: passed.
- Linux core tests: passed.
- Headless terrain/meshing smoke test: passed.

Physical Windows 8.1 / Pentium E5200 / GMA 3100 runtime and performance remain unverified.

## 0.3.2 verification

CI run [52123540823](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/52123540823) completed successfully on commit `0c40603493e83f7b222425fce34b434b70f780a3`:
- Windows 2022 / MSVC Win32 configure and Release build: passed.
- Windows core tests: passed.
- Windows x86 executable and source ZIP packaging: passed.
- Linux / GCC core build: passed.
- Linux core tests: passed.
- Headless terrain/meshing smoke test: passed.
- Extracted source ZIP rebuilt locally with GCC 14.2; CTest passed and the headless executable completed.

WIC PNG decoding and OpenGL texture upload are compile-verified, not yet runtime-verified on GMA 3100 hardware. The external CurseForge archive is not included in CI or the release.


## 0.5.1 verification — legacy OpenGL fallback

- Commit before version bump: `a14a352a8e10db613009d51720eab89604aff2c6`.
- Windows x86 MSVC build and core tests: passed in GitHub Actions run [52711301910](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/52711301910).
- Linux / GCC core build, CTest and headless smoke test: passed in the same run.
- Windows GUI launch test: passed in run [52711295016](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/52711295016); the process remained alive, a visible game window was captured, and the title reported 25 chunks, 3 animals and 3983 mesh quads.
- The runner's legacy OpenGL 1.1 path rendered the scene after the minimum-version correction. This validates the fallback on the CI runner only.
- Physical Windows 8.1 / Pentium E5200 / GMA 3100 runtime and performance: not tested.
