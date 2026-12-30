# Roadmap

## 0.2 — chunk core and playable prototype (implemented)
- [x] 16×16 horizontal chunks and 16³ sections.
- [x] Compact block IDs and packed nibble light storage.
- [x] Bounded chunk manager, negative-coordinate mapping and dirty tracking.
- [x] CPU greedy meshing and neighbor boundary sampling.
- [x] Section-aware `ChunkMesher` and per-chunk mesh cache with dirty-only rebuilds.
- [x] OpenGL fixed-function x86 visual prototype.
- [x] Player AABB collision, gravity and DDA raycasting core.
- [x] WASD movement, mouse look, jump and block interaction in the Win32 app.
- [x] Versioned, checksummed world persistence with atomic replacement.
- [x] Windows x86 and Linux headless CI compile/tests.
- [ ] Target Windows 8.1 / GMA 3100 validation.
- [ ] Expose save/load through the UI.

## 0.3 — deterministic terrain, bounded streaming and texture import (implemented in part)
- [x] Deterministic seeded terrain height field and chunk population.
- [x] Original caves, coal ore, lowland beaches/water and chunk-edge-consistent oak trees.
- [x] Incremental nearest-first chunk streaming with a per-update generation budget.
- [x] Render-distance settings (1–4 chunks) and render culling.
- [x] Safe eviction of unedited generated chunks; player-edited chunks stay pinned.
- [x] Per-chunk persistence so edited chunks can be safely evicted and reloaded.
- [ ] Persist world seed and generator version in world metadata.
- [x] CPU texture atlas, UV mapping and Windows PNG decode.
- [x] Optional import path for the version-matched CurseForge pack.
- [ ] Animated block textures, texture metadata and resource reload UI.
- [ ] Separate opaque, cutout and translucent mesh queues.
- [x] Budgeted sky-light and emitted block-light propagation across loaded chunk boundaries.
- [x] Lighting invalidation and stale-light clearing after edits and chunk topology changes.
- [x] Apply propagated light levels to greedy-meshed face colors.

## 0.4 — sandbox gameplay
- [x] 36-slot block inventory data model and stack handling.
- [x] Nine-slot hotbar with number-key and mouse-wheel selection.
- [x] Mining adds blocks to inventory; placement consumes selected stacks.
- [x] Two functional recipes: logs → planks → sticks.
- [x] Atomic item counting/removal and item-stack validation.
- [x] 36-slot inventory screen with click-to-select/click-to-swap slot management.
- [ ] Stack splitting, drag-and-drop, item tooltips/count labels and larger recipe set.
- [x] Health/hunger simulation, food item use, regeneration and starvation.
- [x] Creative-mode rules and checksummed player state save/load.
- [ ] Full damage sources, respawn flow, equipment, armor and complete survival progression.
- [ ] Entities and basic AI.
- [ ] Fluids, block updates and weather foundations.

## 1.0 — multiplayer foundation
- [ ] Verify official Java release manifest and target protocol version.
- [ ] Handshake, status, login and configuration codecs.
- [ ] Official token-based authentication.
- [ ] Server-authoritative chunks, entities and inventory.
