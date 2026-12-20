# GMA Edition renderer prototype

**Development branch:** `feature/gma-edition-renderer-prototype`  
**Target:** GTA IV PC 1.0.4.0, Win32/D3D9, Pentium Dual-Core E5200, Intel GMA 3100, 3 GB RAM, Windows 8.1 x86.

## Scope and acceptance rule

This branch is building a set of reversible, independently controlled optimisations around the existing GTA IV D3D9 renderer. It is not yet a replacement renderer or a verified playable GMA 3100 compatibility mod.

Every runtime optimisation must default OFF, preserve the original D3D9 call when it cannot safely prove a duplicate, and invalidate any state it can no longer trust. Synthetic tests establish that the hooks and safeguards execute on the tested fake D3D9 host; they do not establish performance on the physical GMA 3100.

## Current controls

The runtime experiments use the `[General]` section of `IVLegacy.ini`:

```ini
[General]
EnableRedundantStateCache=0
EnableBindingCache=0
EnableShaderConstantCache=0
StateCacheReportFrames=120
CaptureDrawTelemetry=0
CaptureDrawMaxCalls=4096
EnableFrameProfiler=0
FrameProfilerWindowFrames=120
StrictGTAIV1040=1
```

All three optimisation caches are independently opt-in and default OFF:

- **`EnableRedundantStateCache`** shadows `SetRenderState`, `SetTextureStageState` and `SetSamplerState`. It uses a serialized lock and suppresses only a repeated state/value previously accepted by the original D3D9 call.
- **`EnableBindingCache`** covers `SetTexture`, `SetStreamSource` (buffer, offset and stride), `SetStreamSourceFreq` (divider), `SetIndices`, `SetVertexShader`, `SetPixelShader`, `SetVertexDeclaration` / `SetFVF`, and `SetViewport`. Pointer-based bindings compare the actual object pointer; stream and viewport state include their additional parameters.
- **`EnableShaderConstantCache`** covers VS and PS float, integer and boolean constant setters. Float ranges are shadowed for up to 256 registers per stage; integer and boolean ranges are shadowed for up to 16 registers per stage. Equality is byte-exact over the submitted register range.

The binding and shader-constant caches share a single-device/single-thread guard. They are disabled when state-block APIs are used, when a multithreaded D3D9 device is requested, when strict GTA IV 1.0.4.0 mode is disabled, or when an unexpected device/thread is encountered. A Reset attempt and failed Present invalidate their shadows rather than permanently disabling the caches. The scalar state cache has its own lock/thread checks and state-block fallback. These protections are conservative safeguards, not proof that every external device-state mutation is covered.

`StateCacheReportFrames` controls the reporting interval (1–600 successful-Present frames; default 120). The logs use `D3D9_STATE_CACHE_WINDOW`, `D3D9_BINDING_CACHE_WINDOW` and `D3D9_SHADER_CONSTANT_CACHE_WINDOW`. The corresponding analyzers count forwarded and skipped calls. A high skip rate is not an FPS measurement: the comparisons, thread checks, bookkeeping and cache maintenance can cost more than the avoided D3D9 calls.

Shader bytecode fallback is a separate pre-existing option, `EnableShaderFallbacks`, using explicitly approved hash mappings. It is not a general SM3 translator and is not automatically enabled by the GMA Edition caches.

## Phase 0: capture the actual render path

Enable bounded draw telemetry only for a capture:

```ini
[General]
CaptureDrawTelemetry=1
CaptureDrawMaxCalls=4096
```

Then run the read-only render-path audit:

```sh
python tools/audit_gma_edition_render_path.py IVLegacy.log --width 320 --height 240 --json gma_render_path.json
```

The ASI records, per draw, the current render-target bindings (up to four slots), the depth-stencil surface, active shaders, vertex layout/bindings and viewport. Viewport capture works in two ways:

- A successful `SetViewport` updates the observed viewport snapshot.
- Immediately before each captured draw, the ASI calls the D3D9 `GetViewport` method to refresh the snapshot. This catches viewport changes made indirectly by state-block application, which do not necessarily pass through the `SetViewport` hook.

This draw-time refresh is intentional: Microsoft's documented `D3DSBT_ALL` state list includes the viewport, so applying a state block can restore it without a `SetViewport` call. That documented list does not include render-target or depth-stencil bindings; those snapshots are refreshed by successful `SetRenderTarget` / `SetDepthStencilSurface` calls and by the initial device/reset queries.

Each captured `DRAW_CALL` can therefore include `viewport=x:y:width:height:minZBits:maxZBits`. The offline parser and audit report viewport dimensions, viewport-capture completeness, viewport/RT0 extent differences, and RT0/depth pair evidence. Only successful `Draw*` submissions contribute render-path evidence; failed submissions are counted and listed separately. Null RT0/depth COM pointers and incomplete or invalid surface descriptors fail closed as `incomplete_rt_depth_evidence` or a surface-mismatch status instead of being accepted as usable pairs. The positive pair status is `extent_and_multisample_compatible_format_unverified`: it confirms only depth extent coverage and matching multisample type/quality, not `CheckDepthStencilMatch` format compatibility or approval to redirect. A viewport/RT0 extent difference may be intentional cropping; it is evidence to inspect, not automatically an error.

**Capture overhead warning:** `GetViewport` is queried for every captured draw. Draw telemetry also formats and writes large per-draw records. Do not use a telemetry-heavy capture as the clean FPS baseline. Keep `CaptureDrawTelemetry=0` for normal performance runs.

### What the render-path audit does not establish

- It does not prove that an observed render target is the main scene target. Surface dimensions and formats alone cannot label a target as a G-buffer, shadow map, reflection, water or post-processing surface.
- The pair classifier checks that the depth surface covers the RT0 extent (equal or larger) and that multisample type and quality match. D3D9 permits a larger depth surface; exact width/height equality is not required.
- Pair classification does not verify render-target/depth-format compatibility through `CheckDepthStencilMatch`, surface lifetime, the main-scene identity, actual pass ordering or target-device support. Numeric formats and object pointers are reported for further analysis; they are not an approval to redirect.
- A viewport that differs from the RT0 extent may be intentional. The audit exposes the difference but does not infer its purpose.
- A Present-time upscale may include UI and post-processing already rendered into the source. The correct insertion point and UI ordering remain unknown.
- `StretchRect` format/filter support must be queried on the target device; any unsupported path must fall back to original presentation.

Therefore `LowResEnabled` in the example INI is a reserved placeholder, not an implemented runtime feature.


## Capture acceptance preflight

After collecting `IVLegacy.log`, `IVLegacyCaptures` and (optionally) `IVLegacyConstants`, run the read-only preflight before interpreting shader-pair reports:

```bat
py -3 tools\validate_gma_capture.py IVLegacy.log IVLegacyCaptures --constants IVLegacyConstants --json gma_capture_validation.json
```

The validator requires the original GTA IV 1.0.4.0 executable, the expected Intel PCI identity (8086:29C2), non-synthetic adapter/driver strings, completed ASI/D3D9 hooks, a successful D3D9 device creation, enabled shader/draw capture, successful draws, parseable VS and PS bytecode, and at least one successful draw whose vertex-shader hash resolves to vertex bytecode and whose pixel-shader hash resolves to pixel bytecode at the declared profiles. A regression fixture deliberately swaps the shader-stage records and must be rejected. It also runs the existing read-only paired-shader audit and reports its candidate count.

A `ready_for_pair_review` result means the capture is suitable for manual shader-pair investigation. It does **not** approve bytecode, certify driver acceptance, prove visual equivalence, or write runtime mappings. The validator always reports `runtime_map_approval=not_performed`. A zero candidate count is a legitimate result: the captured pair may use unsupported instructions, layouts, caps or material state.

The preflight is tested with both a synthetic fixture (which must be rejected) and a non-synthetic fixture (which must pass capture-correlation gates). The latter is a unit test, not physical-hardware evidence. CI still cannot substitute for an actual GTA IV/GMA 3100 session.

## Phase 1: fixed-function evidence

The read-only audit lists a draw as a *candidate* only when both programmable shaders are null, a nonzero FVF is active and no vertex declaration is bound. Candidate status does not approve replay or replacement.

Nulling shaders on an arbitrary live draw is not a fixed-function conversion. The vertex layout must be expressible by the active FVF, and the stream data, textures, transforms, clipping, material, alpha, blend and depth state must all be compatible. A future probe must use an isolated captured scene or synthetic geometry; it must not replace arbitrary GTA IV draws.

## Benchmark interpretation

The optional QPC frame profiler records Present-return intervals and CPU wall time inside Present and the four D3D9 draw methods. It reports frame-time distributions and call counts, but explicitly emits `gpu_time=not_measured`. API wall time can include driver waits; unattributed interval time is not a direct measurement of world simulation.

Use `tools/analyze_gma_performance.py` to compare captured profiler windows and the three cache-counter families:

```bat
py -3 tools\analyze_gma_performance.py candidate.log --baseline baseline.log --json comparison.json
```

Generate repeatable configuration files from the INI already used by the game:

```bat
py -3 tools\create_gma_benchmark_profiles.py IVLegacy.ini --out-dir gma-benchmark-profiles
```

This creates five copies: baseline (all caches off), state-cache only, binding-cache only, shader-constant-cache only, and all-caches. It preserves unrelated sections/settings, forces the frame profiler on, and forces draw/shader capture and shader fallback off. It does not modify the input INI or launch the game. Back up the original file, install one generated profile for each fresh run, and test individual caches before the combined profile.

The analyzer calculates effective FPS from the weighted average Present-return interval, summarizes the median/range of per-window P50/P95/P99 values (it does not incorrectly combine window percentiles), and reports cache forwarded/skipped counts. It also reads `*_CACHE_ENABLED`, `*_CACHE_DISABLED` and `BOOTSTRAP_COMPLETE` markers, separating the requested INI configuration from caches that were disabled at runtime. The comparison is eligible for a single-cache interpretation only when both logs confirm bootstrap, the baseline has all caches OFF and emits no cache-counter windows, and the candidate has exactly one cache enabled through the log with at least one corresponding cache-counter window containing actual forwarded/skipped calls. Unknown configuration, a non-clean baseline, a multi-cache candidate (including the all-caches profile), runtime auto-disable, or missing candidate cache windows makes the comparison inconclusive. This prevents a faster run from being attributed to a cache that was not actually active or isolated. It flags low sample counts, different frame coverage and materially different draw-call counts. It deliberately labels a favorable result as descriptive rather than causal. Compare at least 240 frames, use the same save/route/settings, and run A/B/A repetitions. Enable only one cache per candidate run. Keep shader and draw capture disabled; use the same profiler setting for every run.

The FPS derived from average frame time is `1000 / avg_frame_ms`; it is not a direct GPU throughput measurement. The plugin does not expose GPU timestamps, so the tool cannot tell whether the GPU or CPU is the bottleneck.

Use the same executable, save, route, camera, weather, time and game settings. Warm up first and repeat each configuration. Compare median and P95 frame time as well as average FPS, crashes, visual differences, streaming stalls and memory use. Run each cache independently before combining them. Keep telemetry mostly OFF during the actual timing runs.

## Current acceptance status

### Implemented in source; synthetic Windows x86 coverage

- Adapter/device capability, format/depth checks and D3D9 device-creation telemetry.
- Render-target and depth-stencil creation/binding snapshots.
- Per-draw viewport capture, including a draw-time `GetViewport` refresh; parser and GMA render-path audit for viewport coverage and extent differences.
- Read-only fixed-function candidate classification.
- Opt-in scalar D3D9 state cache, binding cache and shader-constant cache, with independent switches and lifecycle fallbacks.
- Benchmark analyzers for scalar-state, binding and shader-constant suppression counters.
- Existing restricted, manually hash-mapped VS2/PS2 fallback hooks and offline shader-pair audit/lowering tools. These remain separate from the new renderer optimisations.

### Not implemented

- Low-resolution scene render-target redirection.
- A correctly placed upscale path that preserves UI sharpness.
- Live fixed-function conversion/replacement of GTA IV draw calls.
- General SM3-to-SM2 translation or a complete SM2 forward renderer.
- New GMA-specific geometry batching, culling, population/AI throttling, allocator replacement or streaming scheduler changes.

### Verification and limits

- Latest integrated Windows x86 workflow: [run #45171101101](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/45171101101), code commit `e39f7f6636b5b526076838471b895a74fed017f6`; both `vertex-audit` and Windows `build` jobs passed. The Ubuntu job ran regression cases for failed draws, null surface pointers and invalid descriptors alongside RT/depth/MSAA checks; the Windows job built the x86 ASI and passed the synthetic D3D9 runtime smoke test. Later branch commits are documentation-only.
- Earlier integrated Windows x86 workflow baseline: [run #45101202585](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/45101202585), on code commit `9765a43665565e4c48c2c69f79603c62072a33a6`; both `build` and `vertex-audit` jobs passed.
- The passing workflow validates the tested x86 build, synthetic D3D9 hook/runtime tests, source checks and offline audit self-tests. It does not run GTA IV or the physical GMA 3100. The performance analyzer self-test verifies parsing and comparison math only; it does not contain physical-hardware timing data.
- Follow-up CI run [#45145510926](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/45145510926), triggered by the example INI template update (`e3d44902de286f72dc32077fe5f9ae8ecfffa43e`), has now passed both `vertex-audit` and Windows `build`. This verifies the updated template against the full automated workflow; it remains synthetic CI, not a GTA IV/GMA 3100 gameplay test.
- No real GTA IV 1.0.4.0 gameplay capture, image-equivalence test, physical driver validation, in-game frame-time benchmark or genuine 30 FPS result has been established.
- The long-term target remains 30 genuinely rendered FPS, not a promise or result.
