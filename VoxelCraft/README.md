# VoxelCraft 0.5.2 — terrain features, crafting and survival core

VoxelCraft is an independently authored C++17 voxel sandbox engine prototype. It is not a Minecraft mod, launcher, embedded client, or a reimplementation based on copied Minecraft source.

## Current implementation

- Native Windows x86 / Win32 target.
- Win32 window and WGL context with a fixed-function OpenGL 1.1 minimum runtime check (OpenGL 1.4+ recommended); no shaders, VBOs, VAOs, FBOs or Vulkan.
- Compact 16×16 horizontal chunks composed of 16³ sections with 16-bit block IDs.
- Packed 4-bit sky-light and block-light arrays with a budgeted relight engine.
- Bounded chunk manager, negative-coordinate mapping, neighbor dirty tracking and safe eviction of unedited generated chunks.
- Deterministic seeded terrain with 3D cave carving, coal ore, lowland sand/water, and cross-chunk oak trees.
- Per-chunk binary persistence with CRC validation, atomic replacement and transactional loading.
- Dirty edited chunks autosave incrementally and can be evicted/reloaded without losing player edits.
- CPU texture atlas with UV mapping and a built-in Windows Imaging Component PNG loader.
- Optional 26.4.1 CurseForge texture import; six current block textures are loaded when found.
- Incremental chunk streaming, nearest-first generation budget and configurable render distance (1–4 chunks).
- CPU greedy mesher with per-face texture IDs, propagated-light shading and neighbor-aware transparent-block boundaries.
- Section-aware chunk mesher that samples loaded neighbor chunks and adjacent vertical sections.
- Per-chunk mesh cache; block edits rebuild only dirty chunks, including loaded edge-neighbors.
- 36-slot item inventory, nine-slot hotbar, atomic stack handling, mining drops and stack-consuming placement.
- In-game 36-slot inventory overlay with click-to-select and click-to-swap slot management; inventory pauses player movement.
- Two tested crafting recipes: logs to planks, and planks to sticks.
- Survival health/hunger simulation, food consumption, regeneration, starvation and creative-mode rules.
- Basic passive animal entities with deterministic chunk spawning, idle/wander decisions and grass-ground checks.
- Versioned, checksummed player save file for position, inventory selection, item stacks, and survival state.
- Player AABB collision, gravity, jumping and voxel DDA block raycasting.
- Live prototype controls connected to the player core: WASD movement, mouse look, Space jump, left-click break, right-click place.
- Versioned binary world saves with CRC32 validation, size limits and atomic replacement.
- FPS, process working-set, loaded mesh count and total mesh-quad telemetry in the Windows title bar.
- Automated core tests, Windows x86 and Linux headless CI jobs.

This is an early engine prototype, not complete Minecraft gameplay. The visual application now streams original deterministic terrain around the player and culls meshes outside the selected square render distance. Generated chunks outside the active area can be evicted; chunks containing player edits are deliberately pinned in memory so they cannot silently disappear. Edited chunks are saved to `worlds/default/chunks` and may be evicted after a successful save. A save failure keeps the edited chunk resident and reports an error rather than discarding it. Placeholder block colors remain the fallback when optional PNG files are absent. The CurseForge pack is not bundled; see `docs/CURSEFORGE_TEXTURE_PACK.md` for the licensed import procedure. Stack splitting, drag-and-drop, item names/count labels, broad crafting recipes, equipment, damage sources, hostile mobs, full animal behaviors, entities persistence and multiplayer are still unfinished. The current survival rules and two recipes are a limited sandbox foundation, not complete Minecraft survival. Lighting is recomputed in bounded batches after world changes; this is not yet an optimized per-edit removal/addition solver. The world-save and physics modules are tested; the application does not yet expose save/load menus.

## Vanilla compatibility workbench

The long-term reference is Minecraft: Java Edition 26.4.1. Compatibility claims are tracked separately as specified, implemented, unit-tested, differentially verified, or hardware verified. See [docs/VANILLA_COMPATIBILITY.md](docs/VANILLA_COMPATIBILITY.md).

A deterministic chunk fingerprint utility is built as `voxelcraft_worldgen_fingerprint`. It records reproducible outputs from the current prototype generator; it does **not** imply that the current terrain matches vanilla. Run `build/voxelcraft_worldgen_fingerprint [seed [chunk_x [chunk_z]]]` to capture a fingerprint for later fixture comparison.

## Build on Windows

Install Visual Studio 2022 with the Desktop development with C++ workload and CMake.

    cmake -S VoxelCraft -B build -A Win32
    cmake --build build --config Release --parallel 2
    ctest --test-dir build -C Release --output-on-failure

The resulting application is build/Release/VoxelCraft.exe.

## Build core tests on Linux

    cmake -S VoxelCraft -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel 2
    ctest --test-dir build --output-on-failure
    ./build/voxelcraft_headless

## Controls

- W / A / S / D: move.
- Mouse: look around.
- Space: jump.
- `[` / `]`: decrease / increase render distance (1–4 chunks).
- E: open/close inventory; click one slot, then another, to swap their contents.
- Number keys 1–9 / mouse wheel: select the hotbar slot (when inventory is closed).
- C: craft four oak planks from one log.
- V: craft four sticks from two planks.
- F: eat an apple when hunger is not full.
- G: toggle creative mode; R: respawn after health reaches zero.
- Shift: move faster.
- F8: toggle VBO use when the driver passes the VBO operation test.
- F9: toggle the combined MultiDraw path when the driver passes its operation test; it is off by default pending visual/A-B validation.
- F10: start/stop a per-frame renderer benchmark CSV capture (`renderer_benchmark.csv`).
- Left mouse: break the targeted block and collect it (6-block reach).
- Right mouse: place the selected block and consume one item.
- Escape: close inventory, or quit when inventory is closed.

## Hardware target

Intended target: Windows 8.1 32-bit, Pentium Dual-Core E5200, 3 GB RAM and Intel GMA 3100. CI confirms an x86 Windows compile; it does not prove runtime compatibility on that physical machine.

No Minecraft source code or proprietary Minecraft assets are included. Current block colors and definitions are original placeholders. User-supplied assets must be appropriately licensed and retain provenance.
