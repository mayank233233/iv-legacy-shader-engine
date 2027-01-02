# VoxelCraft 0.5.3 — asynchronous chunk streaming

VoxelCraft is an independently authored C++17 voxel sandbox engine. Minecraft Java Edition 26.4.1 is the behavioural and registry reference; VoxelCraft does not contain copied Minecraft source code or bundled proprietary assets.

## Graphics API and hardware target

- Native Windows x86 application using Win32 + WGL.
- **OpenGL 1.1 is the enforced minimum.** The renderer currently calls only OpenGL 1.1 entry points: fixed-function state, immediate-mode UI geometry, and client-side vertex/texture-coordinate arrays.
- **OpenGL 1.4 is used when available for chunk submission.** The renderer packs chunk meshes into one world-space client-side vertex array and uses the OpenGL 1.4 `glMultiDrawArrays` entry point to submit visible chunk ranges in one call. If the driver is older or the entry point cannot be loaded, it uses the OpenGL 1.1 `glDrawArrays` fallback. The window title reports GL version, vendor, renderer, and active submission path. Press F3 to switch between the 1.4 multi-draw path and the 1.1 per-range path when multi-draw is available, allowing an in-game A/B comparison. The title reports separate average frame and render milliseconds plus sample counts for each path; press F5 to reset only the currently selected path's measurement bucket, preserving the other path's results for direct comparison. Frame time includes simulation, streaming, lighting, mesh rebuild and rendering, while render time covers the render call including buffer swap. This is a CPU/driver-call reduction strategy, not a claim of measured FPS improvement; target-PC benchmarking is still required. No VBOs, shaders, or OpenGL 2+ APIs are introduced.
- No GLSL, programmable shaders, VBOs, VAOs, FBOs, compute shaders, Vulkan, or modern OpenGL loader.
- Intended physical target: Windows 8.1 32-bit, Pentium Dual-Core E5200, 3 GB RAM, Intel GMA 3100. CI builds are not physical-hardware runtime or FPS verification.

The root repository README describes the separate GTA IV / Direct3D 9 project. This file documents the VoxelCraft engine.

## Implemented engine systems

- 16×16 horizontal chunks divided into 16³ sections, compact 16-bit block IDs, and packed sky/block-light arrays.
- Deterministic multi-biome terrain with plains, forests, deserts, snowy regions and mountains; caves, beaches, water/ice, desert cactus patches, desert wells, oak/spruce trees, and coal/iron/copper ore.
- Bounded nearest-first chunk streaming with one background terrain-generation worker, an eight-chunk in-flight cap, and stale-view cancellation; CPU greedy meshing, neighbour-aware face suppression, mesh caching, and render-distance controls.
- CPU texture atlas, UV mapping, PNG loading, optional licensed texture-pack import, and placeholder-colour fallback.
- Player movement, mouse look, jumping, gravity, AABB collision, and voxel DDA targeting.
- 36 inventory slots, nine-slot hotbar, stack limits, stack splitting, slot swapping, equipment slots, and durability storage/use for supported tools.
- Checksummed player saves with version migrations; checksummed chunk saves; checksummed world seed and generator-version metadata in `worlds/default/world.vxmeta`; separate checksummed dropped-item saves in `worlds/default/entities.vxe`.
- Dropped-item gravity, floor collision, rotation, pickup delay, partial-stack pickup, and persistence.
- Seven crafting recipes exposed through an in-game crafting panel: oak planks, sticks, crafting table, torches, chest, paper, and bread.
- Survival health, hunger, selected-food consumption, saturation, starvation/regeneration rules, and creative mode.
- Head, chest, legs, feet, and offhand equipment slots; armor points and toughness calculations.
- Basic sheep, pig, and cow entities with deterministic spawning and simple idle/wander behaviour.
- Core regression tests for asynchronous streaming cancellation and deterministic output, Win32 x86 build workflow, and Windows GUI launch-and-capture workflow.

Terrain population runs on one isolated worker thread. The worker builds a private chunk and never touches the live world or renderer. Completed chunks are inserted into the world by the game thread; chunk-file loading/saving, lighting and mesh rebuilding remain on the game thread. Queued and completed work outside the current render window is discarded, and the total scheduled generation window is capped at eight chunks. This reduces synchronous terrain-generation stalls; it does not establish a measured FPS gain on the target PC.

## Item registry: important distinction

The generated Java Edition 26.4.1 catalogue contains **1,686 item identifiers** (IDs 0–1685), English display names, translation keys, stack limits, durability where supplied, rarity, category, and feature flags. See [docs/ITEM_CATALOG.md](docs/ITEM_CATALOG.md).

That is complete registry coverage for the source dataset, **not complete gameplay support for all 1,686 items**. Most entries are catalogue metadata only. The current world has a small block implementation and only a small subset of items can be placed, mined, consumed, equipped, or crafted. The current block-item mapping covers nineteen terrain/building block types; the recipe list has seven entries. Item-specific icons, use actions, effects, attributes, enchantments, and many item behaviours remain unfinished. Do not describe this build as full Minecraft item parity.

## Known gameplay and compatibility gaps

- The current block registry and world simulation are a small prototype subset, not the complete Java 26.4.1 block/state catalogue.
- Item metadata fields do not yet model every vanilla component or attribute; a registry entry does not imply its behaviour is implemented.
- Seven recipes are not the full crafting recipe catalogue; there is no complete recipe-book/3×3 crafting-grid implementation.
- Many items still use generic placeholder inventory swatches rather than authentic per-item icons.
- Creature AI is limited to three passive animal kinds and basic wandering; it is not full vanilla entity AI.
- World generation is original multi-biome prototype terrain, not seed-compatible vanilla terrain.
- Full vanilla food effects, status effects, enchantments, potion behaviour, item animations, sound, weather, redstone, fluids, hostile creature simulation, multiplayer, and reference-version differential verification are not complete.
- Dropped items persist separately from player and chunk saves. A save/load unit test is not a substitute for a manual restart test on the target PC.
- No physical Windows 8.1 / GMA 3100 playtest or target-PC FPS measurement has been established by hosted CI.

Compatibility claims are tracked in [docs/VANILLA_COMPATIBILITY.md](docs/VANILLA_COMPATIBILITY.md). Hardware constraints are documented in [docs/HARDWARE_COMPATIBILITY.md](docs/HARDWARE_COMPATIBILITY.md).

## Build on Windows

Install Visual Studio with the Desktop development with C++ workload and CMake.

```bat
cmake -S VoxelCraft -B build -A Win32
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

The resulting application is `build/Release/VoxelCraft.exe`.

## Controls

- W / A / S / D: move; mouse: look; Space: jump.
- `[` / `]`: decrease / increase render distance (1–4 chunks).
- F3: toggle OpenGL 1.4 multi-draw versus OpenGL 1.1 per-range submission when supported; F5: reset the active path's performance measurements.
- E: open/close inventory; click two slots to move, merge, or swap stacks; secondary click splits a stack.
- Number keys 1–9 / mouse wheel: select the hotbar slot (when inventory is closed).
- C: open/close crafting panel; Up/Down select a recipe; Enter or click a recipe to craft.
- F: consume the selected food item when allowed.
- Z: equip the selected supported item; X: move equipped items back into free inventory slots.
- Q: drop one selected item; Shift+Q: drop the selected stack.
- G: toggle creative mode; R: respawn after death; Shift: move faster.
- F8: toggle VBO use when the driver passes the VBO operation test.
- F9: toggle the combined MultiDraw path when the driver passes its operation test; it is off by default pending visual/A-B validation.
- F10: start/stop a per-frame renderer benchmark CSV capture (`renderer_benchmark.csv`).
- Left mouse: break the targeted block and collect it (6-block reach).
- Right mouse: place the selected block and consume one item.
- Escape: close the active panel, or quit when no panel is open.

## Renderer A/B test procedure

1. Use the same world, standing position, display resolution, and render distance for both runs.
2. Wait until the title reports `Light READY` and `Pending 0`; avoid moving or opening inventory during the sample.
3. Select the OpenGL 1.1 path with F3 when necessary, press F5, and let the scene run untouched for at least 30 seconds. Record the 1.1 average frame and render milliseconds and its sample count from the title.
4. Press F3 to select OpenGL 1.4 multi-draw, press F5 to reset only that path, and repeat the same 30-second sample.
5. Repeat the pair at least three times. Compare average frame time first, then render time. Lower is better. Treat tiny differences as noise; do not claim a win unless the difference is repeatable.

The frame-time average includes simulation, streaming, lighting, mesh rebuilding, and rendering. Render time includes the render call and buffer swap. This is an in-process diagnostic, not a substitute for an external frame-time profiler. The physical E5200/GMA 3100 machine is required for a valid hardware conclusion.

## Verification

The current branch's latest known commit is checked by its matching GitHub Actions runs. CI evidence establishes compilation, automated core tests, and a hosted Windows GUI launch/capture only. It does not establish compatibility, visual correctness, or performance on the physical E5200/GMA 3100 system.
