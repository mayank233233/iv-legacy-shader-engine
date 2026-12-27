# Performance baseline

## Instrumentation currently present

The Win32 prototype reports once per second in its window title:

- Average FPS over the title-update interval.
- Process working-set RAM reported by Windows.
- Total greedy mesh quads across resident meshes.
- Number of resident chunk meshes.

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
