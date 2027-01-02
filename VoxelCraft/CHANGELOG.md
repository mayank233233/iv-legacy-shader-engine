# Changelog

## 0.5.3 — asynchronous chunk streaming — January 2, 2027
- Moved seeded terrain population to one isolated background worker while keeping live-world insertion, lighting, meshing and disk persistence on the game thread.
- Bounded queued, active and ready generation work to eight chunks and to available world capacity.
- Cancelled queued work and discarded completed results outside the player's latest desired render window.
- Added generation queue/ready telemetry and regression tests for rapid travel, stale-result rejection and block-for-block deterministic output.
- Retained the OpenGL 1.1 fallback and existing gameplay/persistence formats.


## Integrated renderer and gameplay — January 2, 2027
- Combined the VoxelCraft gameplay systems with the legacy OpenGL renderer optimization branch.
- Retained per-chunk mesh caching, driver-tested VBO/MultiDraw paths, frustum culling and renderer benchmarking.
- Integrated expanded inventory cursor operations, crafting, equipment, food/status effects, hostile and passive entities, entity saves, world catalogue and checksummed world seed/generator metadata, five biomes, desert cactus patches and desert wells.
- Kept the OpenGL 1.1 fixed-function renderer; no pixel-shader path was added.
- This is a CI integration build. Physical Windows 8.1 / Intel GMA 3100 performance and compatibility still require testing on the target PC.


## 0.5.2 — usable inventory screen
- Added an in-game 36-slot inventory overlay, opened with E and closed with E or Escape.
- Added click-select then click-destination slot swapping, including movement between hotbar and main inventory.
- Pauses player movement while the inventory is open and prevents world block interaction from inventory clicks.
- Added bounds-checked inventory slot swapping and unit coverage.

## 0.5.1 — legacy OpenGL runtime fallback
- Lowered the runtime minimum to OpenGL 1.1 because the current renderer uses only OpenGL 1.1 fixed-function entry points; OpenGL 1.4+ remains recommended for the target GMA 3100.
- Added an automated Windows GUI launch-and-capture smoke test for changes on the isolated VoxelCraft branch.
- Corrected architecture and hardware documentation to match the implemented lighting and OpenGL paths.

## 0.3.2 — chunk persistence and resource-pack texture pipeline
- Added independently checksummed per-chunk files with atomic replacement and transactional loading.
- Added incremental edited-chunk autosave and safe eviction/reload after persistence.
- Added chunk edit-state tracking, so generated terrain is re-generatable while player edits survive streaming.
- Added dirty-neighbor invalidation when chunks are loaded as well as unloaded.
- Added fixed-function OpenGL texture-coordinate rendering and a CPU texture-atlas packer with a 16×16 repeated-tile region, preserving block texture repetition across greedy-merged quads.
- Added Windows Imaging Component PNG loading, with 16×16 normalization and placeholder fallback.
- Added optional CurseForge 26.4.1 texture-pack import instructions; original assets are not redistributed.
- Added tests for persistence round-trip, CRC corruption, edit recovery, atlas UV mapping and transactional load behavior.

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


## 0.4.0 — incremental lighting and block inventory

- Added a bounded multi-phase relight pipeline: clear stale arrays, seed vertical skylight, seed emitting blocks, find skylight frontiers, and propagate across resident chunk boundaries.
- World revisions invalidate lighting after edits and chunk loads/unloads. Completed passes rebuild meshes.
- Greedy-meshed faces now use sky/block light for vertex-color shading while retaining fixed-function OpenGL.
- Added a 36-slot stack-based block inventory and nine-slot hotbar.
- Added number-key and mouse-wheel selection, block pickup on mining, stack-consuming placement, and a visible hotbar.
- Added regression tests for bounded execution, light occlusion/removal, glowstone propagation/removal, cross-chunk propagation and inventory stacks.
- Full inventory UI, crafting, survival progression, entities and multiplayer remain incomplete.


## 0.5.0 — expanded terrain, crafting and survival core

- Expanded the block catalogue with oak logs/leaves/planks, sand, water and coal ore.
- Terrain generator now carves deterministic 3D cave pockets, places coal ore, builds lowland beaches/water and scatters oak trees with a global-grid method that preserves features across chunk borders.
- Added atomic item removal/counting and two crafting recipes (log to planks; planks to sticks).
- Added health/hunger simulation, food consumption, regeneration, starvation, creative-mode rules and respawn-state reset.
- Added a versioned CRC-protected player save file for position, inventory, hotbar selection, item stacks and survival state.
- Added game controls: C craft planks, V craft sticks, F eat apple, G toggle creative, R respawn, Shift sprint.
- Added tests for deterministic terrain features, crafting, survival and transactional player saves.

- Added passive animal entities (sheep/pig/cow-style variants) with deterministic chunk spawning, idle/wander AI, grass-surface checks and unload cleanup.
- Added a low-cost fixed-function block model renderer for ambient animals.
