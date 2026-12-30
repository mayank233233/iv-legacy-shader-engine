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


## Legacy renderer optimization branch

The renderer branch adds conservative CPU-side horizontal chunk-frustum rejection before issuing legacy OpenGL client-array draws. It uses the existing camera yaw, the 45-degree vertical field-of-view projection, the current viewport aspect ratio, and a 16x16 chunk half-diagonal padding term. The padding is intentionally conservative: chunks intersecting the view boundary should remain visible. No OpenGL API newer than 1.1 is introduced.

The window title now reports `DrawChunks` and `Culled` counts for the most recent rendered frame interval's last frame. These counters are diagnostic counts, not timing measurements.

### Validation status

- No before/after FPS improvement is claimed yet.
- No E5200 / GMA 3100 benchmark has been run from this environment.
- The Windows x86 workflow must compile this branch before the change is considered build-verified.
- Compare the same seed, player position, yaw, pitch, resolution and render distance before/after. Record average FPS, 1% low, frame-time percentiles, visible chunk count, culled chunk count and total draw calls.
- The culling test must include looking north/east/south/west, diagonal views, chunk-boundary positions and a low render distance. Verify there are no missing terrain strips at the screen edges.
