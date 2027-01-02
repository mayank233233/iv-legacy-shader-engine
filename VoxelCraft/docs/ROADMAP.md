# Roadmap and implementation status

This roadmap describes the consolidated `voxelcraft/legacy-renderer-optimization` branch. A checked box means the feature exists in this prototype; it does not automatically mean vanilla-compatible or hardware-verified.

## 0.2 — chunk core and playable prototype
- [x] 16×16 horizontal chunks and 16³ sections.
- [x] Compact block IDs and packed nibble light storage.
- [x] Bounded chunk manager, negative-coordinate mapping and dirty tracking.
- [x] CPU greedy meshing, neighbour boundary sampling, and per-chunk mesh cache.
- [x] Win32/WGL renderer using OpenGL 1.1 entry points only.
- [x] Player AABB collision, gravity, jumping and DDA raycasting.
- [x] WASD movement, mouse look and block interaction.
- [x] Versioned, checksummed chunk/world persistence.
- [x] Windows x86 and Linux headless CI compile/tests.
- [ ] Physical Windows 8.1 / GMA 3100 runtime validation.
- [ ] In-game world save/load menu.

## 0.3 — terrain, streaming, lighting and textures
- [x] Deterministic multi-biome terrain: plains, forests, deserts, snowy regions and mountains, with caves, beaches, water/ice, oak/spruce trees, and coal/iron/copper ore.
- [x] Incremental nearest-first chunk streaming and render-distance controls.
- [x] Bounded asynchronous terrain population with stale-view cancellation and main-thread world commits.
- [x] Safe eviction and persistence of edited chunks.
- [x] CPU texture atlas, UV mapping and Windows PNG decode.
- [x] Optional import path for a version-matched, appropriately licensed texture pack.
- [x] Budgeted sky/block-light propagation and edit invalidation.
- [ ] Persist world seed and generator version in world metadata.
- [ ] Animated block textures, texture metadata and resource reload UI.
- [ ] Separate opaque, cutout and translucent mesh queues.
- [ ] Differential verification against vanilla world-generation fixtures.

## 0.4 — inventory, items and survival
- [x] Generated Java 26.4.1 item catalogue: 1,686 unique, sequential registry identifiers with names and baseline metadata.
- [x] 36-slot inventory, nine-slot hotbar, stack limits, merging, moving and splitting.
- [x] Namespaced item identifiers in player saves and older-format migration.
- [x] Supported block placement, mining drops and selected-tool durability.
- [x] Equipment slots and armor/toughness calculations.
- [x] Food selection, hunger, saturation, starvation and regeneration foundations.
- [x] Seven recipe definitions and an in-game crafting panel.
- [x] Dropped-item physics, partial pickup and separate checksummed persistence.
- [x] Basic sheep, pig and cow spawning and wandering.
- [ ] Complete 26.4.1 block registry and block states (18 terrain/building blocks currently implemented), placement and drops.
- [ ] Complete item-component metadata and item-specific use behaviours.
- [ ] Functional support for the full 1,686-item catalogue; catalogue presence alone is not gameplay support.
- [ ] Complete crafting recipe data and full crafting-grid/recipe-book behaviour.
- [ ] Per-item inventory icons, stack-count labels, durability bars and tooltips.
- [ ] Full vanilla food effects, status effects, enchantments, potion behaviour and equipment attributes.
- [ ] Full animal behaviours, breeding, drops, navigation and entity persistence.
- [ ] Manual save/restart verification on the target Windows PC.

## 0.5 — compatibility and presentation
- [ ] Differential tests for item, inventory, crafting, mining, survival and entity rules against Java 26.4.1.
- [ ] Full texture/model pipeline with licensed assets and animated texture support.
- [ ] Sound, particles and item/block animation hooks.
- [ ] Move chunk meshing to a safe worker pipeline with immutable neighbour snapshots.
- [ ] Replace full resident-world relighting with localized add/remove propagation.
- [ ] Profile CPU, memory, frame time and draw submission costs on the E5200/GMA 3100.
- [ ] Optimize only from measured target-hardware bottlenecks; hosted CI FPS is not target-PC evidence.

## 1.0 — multiplayer foundation
- [ ] Verify official Java release manifest and target protocol version.
- [ ] Handshake, status, login and configuration codecs.
- [ ] Authentication and session handling.
- [ ] Server-authoritative chunks, entities and inventory.

## Compatibility evidence

The reference target is Minecraft Java Edition 26.4.1. Track each feature as specified, implemented, unit-tested, differentially verified, or hardware verified. A passing VoxelCraft unit test is not proof of vanilla parity; a hosted Windows build is not proof of operation on the physical GMA 3100.


## 0.5.3 — asynchronous generation
- [x] One background terrain-generation worker with an eight-chunk total in-flight cap.
- [x] Cancel queued jobs and reject ready results outside the current desired view.
- [x] Preserve main-thread-only ChunkManager mutation and transactional disk persistence.
- [x] Verify asynchronous output against deterministic synchronous terrain output.
