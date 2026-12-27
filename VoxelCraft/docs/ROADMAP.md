# Roadmap

## 0.2 — chunk core and playable prototype (current)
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

## 0.3 — assets and world streaming
- [ ] Texture atlas loading, PNG decoding and per-face texture mapping.
- [ ] Separate opaque, cutout and translucent mesh queues.
- [ ] Configurable render distance and bounded chunk streaming.
- [ ] Deterministic terrain generator and seed persistence.
- [ ] Incremental CPU sky/block light propagation.

## 0.4 — sandbox gameplay
- [ ] Inventory, items and crafting.
- [ ] Survival and creative mode.
- [ ] Entities and basic AI.
- [ ] Fluids, block updates and weather foundations.

## 1.0 — multiplayer foundation
- [ ] Verify official Java release manifest and target protocol version.
- [ ] Handshake, status, login and configuration codecs.
- [ ] Official token-based authentication.
- [ ] Server-authoritative chunks, entities and inventory.
