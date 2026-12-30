# Performance baseline — 0.5.1

## Instrumentation currently present

The Win32 prototype reports once per second in its window title:

- Average FPS over the title-update interval.
- Process working-set RAM reported by Windows.
- Total greedy mesh quads across resident meshes.
- Number of resident chunks.
- Selected render distance.
- Total mesh quad count.

The measurement path uses Win32 performance counters and process memory information. It does not currently report 1% low FPS, per-frame CPU time, GPU time, draw-call count, or chunk build duration.

## Verified measurements

No numerical FPS or RAM benchmark is published yet. The application has been compiled for Win32, but has not been executed on the target Pentium Dual-Core E5200 / 3 GB RAM / Intel GMA 3100 / Windows 8.1 x86 machine. CI results are build and test verification only; they are not performance results.

## Required target-hardware record

When the target machine is available, record:

- Windows edition/build and graphics driver version.
- OpenGL vendor, renderer and version strings.
- Resolution and graphics settings.
- Average FPS, 1% low and frame-time distribution.
- Process working set and peak RAM.
- Loaded chunk count, rendered chunk count, quad count and draw calls.
- Chunk generation and mesh rebuild times.

Do not compare performance across runs unless the same world seed, camera position, resolution and settings are used.

## Streaming guardrails

- The app's resident chunk manager is capped at 81 chunks.
- Chunk block IDs and nibble lights occupy approximately 48 KiB per chunk with four 16-block sections, before object/mesh overhead.
- Edited chunks are autosaved at a one-chunk-per-frame maximum in the current app and may then be evicted.
- The default render distance is 2 chunks (a 5×5 square); the range is 1–4 chunks.
- At most one new chunk is generated per frame in the current Win32 app loop.
- Generated chunks outside the active radius may be unloaded. Chunks modified through the player edit API are pinned to prevent data loss. They can consume resident capacity until per-chunk persistence is implemented.
- These are design limits, not measured target-PC performance results.


## Windows CI GUI smoke telemetry — 2026-12-30

A GitHub-hosted Windows 2022 runner launched the Win32 executable and captured a visible rendered scene. At capture time the window title reported approximately 365 FPS, 18 MB process working set, 25 resident chunks, 3 passive entities and 3983 greedy mesh quads at a 2-chunk render distance. The screenshot was 976×579.

These values are smoke-test telemetry from a hosted CI machine, not a controlled benchmark and not a prediction of E5200 / GMA 3100 performance. No target-hardware FPS, 1% lows or frame-time distribution have been measured.
