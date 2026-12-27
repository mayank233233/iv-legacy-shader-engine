# Architecture — 0.3.0

- **Block registry:** compact numeric block IDs and immutable collision, render-layer, lighting and face-texture traits.
- **Chunk storage:** 16×16 horizontal chunks divided into 16³ sections. Each section stores 4096 16-bit block IDs and packed nibble light arrays.
- **Chunk manager:** bounded resident chunk map, negative-coordinate conversion, dirty-neighbor tracking and unload invalidation. Chunks modified through the player-facing `setBlock` API are marked edited and are not evicted by streaming.
- **Meshing:** CPU greedy face merger. Faces merge only when block ID and face texture identity match. `ChunkMesher` builds each vertical section with a world-coordinate sampler, so loaded neighboring chunks and adjacent sections suppress internal faces. The Win32 renderer caches meshes by chunk coordinate and consumes the dirty-chunk queue after edits.
- **Terrain generation:** deterministic seeded, multi-scale smoothed value noise creates a reproducible surface height field. Generated block writes bypass player-edit tagging.
- **Chunk streaming:** `ChunkStreamer` prioritizes the nearest chunk coordinates, generates a bounded number per update and unloads unedited chunks outside the configured square radius. The Win32 app defaults to distance 2 and supports `[` / `]` to select 1–4.
- **Player core:** controlled timestep, gravity, swept substeps, AABB collision and voxel DDA raycasting; kept independent from rendering and input.
- **Persistence:** versioned little-endian binary format, CRC32 corruption detection, strict size validation, temporary-file writing and atomic replacement. Loads parse into a candidate world and replace the live world only after all validation succeeds.
- **Platform renderer:** Windows Win32/WGL path using fixed-function OpenGL and client-side arrays; no shaders or GPU buffer objects.
- **Diagnostics:** process working set and FPS displayed in the native window title.

Single-player generation is not a multiplayer chunk decoder. Server chunk states must later enter through a separate authoritative data interface. Local generation must never overwrite multiplayer data.

The dirty set is a simple invalidation queue consumed by the renderer after streaming and edits. Mesh generation is still synchronous and is budgeted indirectly by limiting new chunks per frame. Edited chunks are pinned in memory; per-chunk save/restore and eviction of persisted edits are future work. Light arrays are storage foundations only; propagation is not implemented.
