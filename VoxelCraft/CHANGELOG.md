# Changelog

## 0.3.0 — deterministic terrain and bounded chunk streaming
- Added seeded multi-scale value-noise terrain generation for new chunks.
- Added nearest-first chunk streaming with a bounded per-update generation budget.
- Added configurable render distance from 1 to 4 chunks, with square distance culling.
- Added safe eviction of generated chunks and mesh invalidation for unloaded neighbors.
- Player-edited chunks are pinned and cannot be silently evicted; a resident-cap backpressure state is reported.
- Added tests for deterministic terrain, streaming bounds, edit preservation and neighbor invalidation.

# Changelog

## 0.2.1 — section-aware chunk rendering and verified x86 release
- Added `ChunkMesher` to combine vertical section meshes while sampling loaded neighboring chunks.
- Added per-chunk mesh caching in the Win32 renderer; edits rebuild only dirty chunks and loaded boundary neighbors.
- Replaced the greedy mesher's temporary heap-allocated face mask with a fixed-size stack array.
- Added automated tests for adjacent chunk suppression and vertical section boundaries.
- Corrected release archive labels to match version 0.2.1.
- Added chunk-count and total-quad telemetry to the window title.

## 0.2.0 — native engine rebuild
- Added C++17 core and Win32 x86 CMake target.
- Added chunk sections, compact block storage and nibble light storage.
- Added bounded chunk manager, negative-coordinate mapping and dirty-neighbor tracking.
- Added CPU greedy meshing and transparent-face rules.
- Added a fixed-function OpenGL visual prototype with GL 1.4 runtime check.
- Added FPS, working-set and mesh-quad telemetry.
- Added automated tests and Windows x86 CI.
- Verified MSVC Win32 Release compilation and core tests in GitHub Actions.
- Verified the packaged PE executable uses the I386 machine type.
- Physical Windows 8.1 / GMA 3100 verification remains outstanding.
