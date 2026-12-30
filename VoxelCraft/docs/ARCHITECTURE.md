# Architecture — 0.3.2

- **Block registry:** compact numeric block IDs and immutable collision, render-layer, lighting and face-texture traits.
- **Chunk storage:** 16×16 horizontal chunks divided into 16³ sections. Each section stores 4096 16-bit block IDs and packed nibble light arrays.
- **Chunk manager:** bounded resident chunk map, negative-coordinate conversion, dirty-neighbor tracking and unload invalidation. Chunks modified through the player-facing `setBlock` API are marked edited and are not evicted by streaming.
- **Meshing:** CPU greedy face merger. Faces merge only when block ID and face texture identity match. `ChunkMesher` builds each vertical section with a world-coordinate sampler, so loaded neighboring chunks and adjacent sections suppress internal faces. The Win32 renderer caches meshes by chunk coordinate and consumes the dirty-chunk queue after edits.
- **Terrain generation:** deterministic seeded, multi-scale smoothed value noise creates a reproducible surface height field. Generated block writes bypass player-edit tagging.
- **Chunk streaming:** `ChunkStreamer` prioritizes the nearest chunk coordinates and generates a bounded number per update. It autosaves at most a configured number of dirty edited chunks per update, evicts persisted chunks outside the radius and reloads them from disk when revisited. Corrupt chunk files are not silently replaced with generated terrain.
- **Chunk persistence:** each chunk file stores coordinates, section count, the edited flag, block IDs, sky/block nibble arrays and a CRC32. It uses a temporary file and atomic replacement. Loading parses to a candidate chunk before replacing the live chunk.
- **Player core:** controlled timestep, gravity, swept substeps, AABB collision and voxel DDA raycasting; kept independent from rendering and input.
- **Persistence:** versioned little-endian binary format, CRC32 corruption detection, strict size validation, temporary-file writing and atomic replacement. Loads parse into a candidate world and replace the live world only after all validation succeeds.
- **Textures:** CPU atlas packing, per-face UV rectangles, border padding and Windows Imaging Component PNG decode. The renderer uses OpenGL 1.1 fixed-function client arrays and immediate-mode UI geometry; no shaders or GPU buffer objects. OpenGL 1.4-capable drivers remain the expected target. A missing or unauthorized pack falls back to white atlas tiles modulated by original placeholder block colors.
- **Diagnostics:** process working set and FPS displayed in the native window title.

Single-player generation is not a multiplayer chunk decoder. Server chunk states must later enter through a separate authoritative data interface. Local generation must never overwrite multiplayer data.

The dirty set is a simple invalidation queue consumed by the renderer after streaming and edits. Mesh generation is still synchronous and is budgeted indirectly by limiting new chunks per frame. Chunk generation and meshing are not yet worker-threaded. Edited chunks are pinned in memory; per-chunk save/restore and eviction of persisted edits are future work. Sky-light and emitted block-light propagation run through a bounded CPU work queue. The current implementation rebuilds lighting for the loaded chunk set after world revisions; localized light removal/addition is still future work.
