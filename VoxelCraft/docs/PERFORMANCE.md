# Performance baseline — 0.5.1

## Instrumentation currently present

The Win32 prototype reports once per second in its window title:

- Average FPS over the title-update interval.
- Process working-set RAM reported by Windows.
- Total greedy mesh quads across resident meshes.
- Number of resident chunks.
- Selected render distance.
- Total mesh quad count.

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

## Streaming guardrails

- The app's resident chunk manager is capped at 81 chunks.
- Chunk block IDs and nibble lights occupy approximately 48 KiB per chunk with four 16-block sections, before object/mesh overhead.
- Edited chunks are autosaved at a one-chunk-per-frame maximum in the current app and may then be evicted.
- The default render distance is 2 chunks (a 5×5 square); the range is 1–4 chunks.
- The Win32 loop commits at most one completed chunk per frame. One background worker populates terrain, with queued, active and ready work capped at eight chunks; obsolete queued work and ready results are discarded when the player changes view. Disk loading/saving and mesh rebuilding remain on the game thread.
- Generated chunks outside the active radius may be unloaded. Chunks modified through the player edit API are pinned to prevent data loss. They can consume resident capacity until per-chunk persistence is implemented.
- These are design limits, not measured target-PC performance results.


## Windows CI GUI smoke telemetry — 2026-12-30

A GitHub-hosted Windows 2022 runner launched the Win32 executable and captured a visible rendered scene. At capture time the window title reported approximately 365 FPS, 18 MB process working set, 25 resident chunks, 3 passive entities and 3983 greedy mesh quads at a 2-chunk render distance. The screenshot was 976×579.

These values are smoke-test telemetry from a hosted CI machine, not a controlled benchmark and not a prediction of E5200 / GMA 3100 performance. No target-hardware FPS, 1% lows or frame-time distribution have been measured.


## Legacy renderer optimization branch

The renderer branch adds conservative CPU-side horizontal chunk-frustum rejection, optional OpenGL 1.4 MultiDrawArrays, and optional VBOs. The OpenGL 1.1 client-array path remains the mandatory fallback. VBOs are enabled only when OpenGL 1.5 core or GL_ARB_vertex_buffer_object is advertised, the entry points load, and a startup buffer-operation self-test passes. Frustum rejection uses camera yaw, the 45-degree vertical field-of-view projection, the current viewport aspect ratio and a conservative 16x16 chunk half-diagonal padding term.

The window title now reports `DrawChunks` and `Culled` counts for the most recent rendered frame interval's last frame. These counters are diagnostic counts, not timing measurements.

### Validation status

- No before/after FPS improvement is claimed yet.
- No E5200 / GMA 3100 benchmark has been run from this environment.
- The Windows x86 workflow must compile this branch before the change is considered build-verified.
- Compare the same seed, player position, yaw, pitch, resolution and render distance before/after. Record average FPS, 1% low, frame-time percentiles, visible chunk count, culled chunk count and total draw calls.
- The culling test must include looking north/east/south/west, diagonal views, chunk-boundary positions and a low render distance. Verify there are no missing terrain strips at the screen edges.


## Renderer telemetry update — 2026-12-30

The legacy renderer optimization branch now reports the following additional values in the Win32 window title (updated approximately once per second):

- `DrawCalls`: number of chunk `glDrawArrays` submissions in the most recently rendered frame.
- `Verts`: total chunk vertices submitted in that frame.
- `ms F/U/S/L/M/R`: exponentially smoothed frame, player/update, chunk-streaming, lighting, mesh-rebuild and render-stage durations, respectively.
- `MeshQ`: pending deduplicated chunk mesh rebuild queue length.

The timing values are smoothed stage durations, not percentiles. `FPS` remains the average over the title-update interval; it is not a 1% low. `DrawCalls` and `Verts` are sampled from one frame when the title refreshes, not interval totals. `DrawChunks` is the number of visible chunk meshes submitted, while `Culled` counts chunk meshes rejected by the horizontal CPU frustum test.

Use the counters diagnostically: high draw-call count with modest vertex count suggests CPU/driver submission overhead; high vertex count suggests geometry volume; high `M` indicates mesh rebuild cost; high `R` indicates render-stage cost (including driver calls and buffer swap behavior in the current loop). These are hypotheses to investigate, not automatic diagnoses.

The counters do not provide GPU timing, 1% lows, frame-time percentiles, or a controlled benchmark. Hosted CI measurements remain non-representative of the E5200 / GMA 3100 target. Record target-PC measurements under a fixed seed, camera, resolution and render distance before claiming a performance gain.


## Optional VBO and MultiDraw validation — 2026-12-30

The renderer checks VBO support through either OpenGL 1.5 core or the exact GL_ARB_vertex_buffer_object extension token. A recorded test on the target Intel Bear Lake B driver reported OpenGL 1.4.0 and advertised GL_ARB_vertex_buffer_object (49 extensions; driver package 8.15.10.2697). This is extension support under OpenGL 1.4, not OpenGL 1.5 core support.

Loading the VBO entry points is not treated as sufficient. Startup now attempts a small create/bind/allocate/query/unbind/delete operation and enables VBO rendering only when the operation succeeds. If it fails, the renderer uses client-side arrays. This validates basic buffer-object operations only; it does not validate rendering correctness under load or prove a performance improvement.

The renderer also has a MultiDrawArrays path. F9 switches MultiDraw on/off and F8 switches VBO use on/off when available. These switches allow same-scene comparisons on the target PC. Allow the combined mesh to settle after changing a mode, then record several repeated runs with the same seed, camera, resolution and render distance. Compare frame-time telemetry as well as FPS; discard runs with chunk streaming or mesh rebuild activity. There is no controlled VBO-versus-client-array benchmark result yet.

The latest hosted GUI smoke run used Microsoft GDI Generic OpenGL 1.1, not Intel hardware. Its capability log correctly showed no VBO or MultiDraw support and exercised the compatibility fallback. The hosted runner's reported FPS is not a target-hardware benchmark.


## Repeatable frame capture

Press F10 to start recording or stop recording. The executable writes renderer_benchmark.csv beside the executable, with one row per frame: frame duration, update/streaming/lighting/meshing/render stage durations, VBO and MultiDraw readiness/selection, resident/visible/culled chunks, draw calls, submitted vertices and pending mesh queue. The file is overwritten when a new capture is started. Numeric fields are written with nine significant digits. In addition to selected/advertised VBO and MultiDraw flags, the CSV records whether the combined mesh is ready, whether a combined VBO buffer actually exists, and how many per-chunk VBO buffers exist; these distinguish requested settings from buffers resident at capture time. Start recording only after the world has settled; stop before changing camera or render settings. For a comparison, use the same save/world, fixed camera position and direction, window size and render distance. Capture each available mode for at least 30 seconds, repeat each mode three times, and compare median frame time and 99th-percentile frame time. Exclude captures with nonzero mesh queue or substantial chunk streaming. The CSV also captures window dimensions, player position, yaw, pitch, render distance, the selected combined/per-chunk path, and the number of visible per-chunk draws that actually used VBOs. This makes captures easier to reject when the test conditions differ. This does not automatically control the player camera or freeze world simulation. Multitexturing is currently capability-detected but not used by the terrain renderer, so it is not a benchmark mode yet; do not interpret advertised support as an active optimization.

### Combined-mesh range safety and mode logging — 2026-12-30

The combined-mesh builder now caps the aggregate vertex count by both the MultiDraw `GLint` index limit and the platform `GLsizeiptr` byte-allocation limit before reserving or uploading memory. Per-chunk VBO uploads apply the same overflow-safe byte-size check. Every generated range is checked for non-negative first/count values, complete quad alignment, and containment within the packed vertex array before the combined mesh is published. A failed build leaves the combined mesh dirty, so the renderer does not publish a partial range map.

The capability log is refreshed when F8 or F9 changes a renderer mode. It reports VBO operational availability separately from the user's enabled setting, and MultiDraw advertisement, pointer loading, startup operation test, enabled setting and active setting remain distinct. The log is still a mode/capability snapshot, not proof that a frame rendered correctly; use the CSV's `renderer_path`, `combined_mesh_ready`, `combined_vbo_buffer`, `chunk_vbo_buffers` and `chunk_vbo_draws` columns to identify the path used during each captured frame.

### A/B capture procedure

1. Start the same saved world and wait until `mesh_queue=0` and chunk streaming has stopped. Keep the player position, yaw, pitch, window dimensions and render distance fixed.
2. Capture the per-chunk baseline with MultiDraw disabled (default). Press F10, record at least 30 seconds, then press F10 again to close the CSV.
3. If MultiDraw is operationally available, press F9 to enable it. Wait at least three quiet frames plus any remaining mesh rebuild/upload work; verify `renderer_path` changes to `combined_multidraw_client` or `combined_multidraw_vbo` before capturing.
4. Repeat the same capture three times per mode. Do not mix captures with nonzero mesh queue, changing chunk counts, or different camera/settings.
5. Compare median and 99th-percentile `frame_ms` and `render_ms` from the CSV, not title-bar FPS alone. Also compare `draw_calls`, `vertices`, and path columns. Report each run separately before aggregating results.
6. If the driver does not advertise and pass the MultiDraw operation test, record MultiDraw as unavailable. Do not infer its performance from the hosted GDI Generic runner.

Use the standard-library analyzer after copying captures from the executable:

```sh
python tools/analyze_renderer_benchmark.py baseline-per-chunk.csv combined-multidraw.csv
```

It drops the configurable warm-up frames (default 120), rows with pending mesh work, and rows outside the most common fixed camera/window/chunk-count signature for each renderer path. It reports frame/render median and nearest-rank P99, median FPS derived from median frame time, draw calls, vertices and excluded unstable rows. It also compares the dominant fixed-scene signature across input files and warns when camera, resolution, render distance or chunk counts differ. Captures shorter than 30 seconds are flagged by default. Run `python tools/analyze_renderer_benchmark.py --self-test` to verify the parser/statistics path; CI runs this self-test on the headless job. The analyzer does not claim GPU time and cannot compensate for a camera or world state that differs between separate capture files.


## Asynchronous terrain generation — 0.5.3

- A single worker thread creates and populates independent Chunk values. It never accesses the live ChunkManager, renderer, player, or save files.
- The scheduled set includes queued, currently-building, and completed-but-not-yet-committed chunks. Its hard cap is eight, also constrained by the world's resident-chunk capacity.
- Each update replaces the desired chunk window. Queued work and ready results outside that window are discarded; a running obsolete job may finish but its result is rejected.
- The main thread commits at most the configured maxNewChunks results per update. The Win32 app currently uses one, preserving a bounded world-insertion/mesh-invalidation workload per frame.
- Save reads and writes remain on the main thread and are transactional. Corrupt saved chunks are never replaced with generated terrain.
- Regression coverage compares asynchronous output block-for-block with synchronous terrain generation and exercises rapid view changes to ensure stale results are not inserted.
- This removes terrain population from the frame thread; it is not a measured FPS claim. CPU contention, mesh rebuilds, lighting and driver costs still require measurement on the E5200 / GMA 3100.
