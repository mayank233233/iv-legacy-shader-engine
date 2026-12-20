# GTA IV 1.0.4.0 — GMA 3100 SM2 Compatibility and Performance Research

**Purpose:** re-target the experimental SM2 compatibility work to the user's patched retail GTA IV 1.0.4.0 installation and define the actual compatibility/rendering work needed before claiming the game runs.

**Target hardware:** Intel GMA 3100 (8086:29C2), Intel G33/G31 class, Pentium Dual-Core E5200 2.50 GHz (2 cores), 3 GB DDR2, Windows 8.1 x86, SATA HDD, 1440×900 display.

**Target game:** original 2008 retail PC release, patched to 1.0.4.0. The actual `GTAIV.exe` version resource and PE import table still need to be read from the installed executable; the user's stated version is the working target, not yet a binary-inspection result.

## 1. Correct the error interpretation

The user reports the exact dialog pairing `DD3D50` followed by `Shader Model 3.0 or higher is required`. That observation is accepted as the symptom to diagnose.

Rockstar's commonly reproduced error-code table maps DD3D50 to a DirectX 9 video-card requirement and DD3D60 to a Shader Model 3.0 requirement. However, an old Wine issue contains the exact DD3D50 + Shader Model 3.0 wording. Therefore the generic code table is not sufficient to overrule the actual dialog or identify the internal failing check. The mod must log actual D3D9 caps, adapter identity, format checks, `CreateDevice`, and shader-creation HRESULTs.

References:
- Rockstar error-code table as reproduced by Shacknews: https://www.shacknews.com/article/56212/rockstar-responds-to-grand-theft
- Exact DD3D50 + Shader Model 3.0 text in a historical GTA IV/Wine report: https://list.winehq.org/hyperkitty/list/wine-bugs%40list.winehq.org/thread/ELUXBM2KF2DPPZTSYBV7EGRCHSNQX77Q/
- Additional GTA IV error-code list: https://thegta.wiki/wiki/grand-theft-auto-iv/technical-issues/

**Engineering consequence:** treat this as a D3D9 capability/startup failure whose displayed text points at SM3. Do not spend time changing VRAM flags as a substitute for shader compatibility.

## 2. Correct game build and loader target

The installation history supplied by the user is: original two-disc retail media, then retail maintenance patch 1.0.4.0, then XLiveLess 0.99b1 `xlive.dll`, and a `commandline.txt` containing:

```text
-norestrictions -nomemrestrict -availablevidmem 1.0 -percentvidmem 100
```

Patch 1.0.4.0 is a real retail patch/maintenance update. Its published description says the update adjusts resource-management values based on the detected operating system; it does not add Shader Model 3 support to the GPU.

XLiveLess 0.99b1's published listing explicitly describes its 1.0.1.0–1.0.4.0 support and says it includes an ASI loader that searches for `.asi` files in the game root and `.asi` / `.dll` files in `plugins`. The same listing recommends `LaunchGTAIV.exe` rather than `GTAIV.exe` to avoid the known drunk-camera behaviour. That launcher note is separate from the reported shader error and must not be confused with D3D9 compatibility.

References:
- Patch 1.0.4.0 maintenance-update description: https://thegta.wiki/wiki/grand-theft-auto-iv/title-update-notes/update-2009-06-20/
- Patch 4 community archive and version label: https://community.pcgamingwiki.com/files/file/1052-grand-theft-auto-iv-patch-4/
- XLiveLess 0.99b1 features, supported versions, ASI-loader behaviour and launcher note: https://www.gtainside.com/gta4/tools/25777-xliveless

### Critical finding: the previous ASI build is not for this installation

The current experimental branch `gtaiv-gma3100-sm2-compat` still hard-codes `GTAIV.exe` file version **1.0.0.0** in `ValidateTargetExecutable`. Its test version resource is also 1.0.0.0, its executable-inspection tool defaults to requiring 1.0.0.0, and its capture preflight/research docs were written for that build.

Therefore the previous `GTAIV-GMA3100-SM2-Capture.zip` is a 1.0.0.0-targeted experiment and **must not be installed into the user's 1.0.4.0 game**. Disabling `StrictGTAIV100` is not the correct workaround: the runtime explicitly disables shader fallbacks and optimization caches when strict validation is off.

The 1.0.4.0 work must be a separately version-gated target. It must update the runtime gate, test PE version resource, static inspector default, capture validator, synthetic fixtures, and all documentation together. The target must remain fail-closed for unknown versions.

## 3. What the GMA 3100 can actually execute

Intel's G33/GMA 3100 material describes DirectX 9.0c, OpenGL 1.4, hardware Pixel Shader 2.0 and Shader Model 2 vertex capability. Intel's developer guide categorizes G33's GMA 3100 as Shader Model 2 in software. For this machine, use the measured adapter caps as authority: PS 2.0, VS 2.0, no advertised hardware T&L, and no native SM3.

References:
- Intel G33 desktop-board specification, GMA 3100 section: https://datasheet.datasheetarchive.com/originals/library/Datasheet-080/DASF0012448.pdf#page=19
- Intel Graphics Media Accelerator Developer's Guide, roadmap showing G33/GMA 3100 as SM2 in software: https://www.intel.cn/content/dam/develop/external/us/en/documents/intel-integrated-graphics-performance-developer-s-guide-v2-6-7-166010.pdf#page=7
- Intel G33 product brief: https://www.intel.com/Assets/PDF/prodbrief/317311.pdf

DirectX 9.0c API support is not equivalent to Shader Model 3.0. Lower resolution, increasing DVMT, changing `-availablevidmem`, or changing `-percentvidmem` cannot add missing PS3 instructions/registers/flow-control behaviour.

## 4. Existing compatibility code: exact limits

The current ASI uses the following architecture:

1. Patch the main executable's import address table for `d3d9.dll!Direct3DCreate9`.
2. On the returned `IDirect3D9` object, clone the COM vtable and observe `GetDeviceCaps`, format/depth checks, and `CreateDevice`.
3. Once a real `IDirect3DDevice9` exists, clone its vtable and observe shader creation/binding, surfaces, viewport, buffers, constants, draw calls and Present.
4. Optionally expose virtual VS 3.0 / PS 3.0 version fields to the game, leaving other caps unchanged.
5. Capture source shader bytecode and optionally substitute a pre-approved, hash-mapped `vs_2_0` / `ps_2_0` replacement.

The virtual caps option is only a gate experiment. It does not implement an SM3 virtual machine and does not make the GMA execute SM3. The existing hook calls the original shader creation method when no approved fallback exists; the driver can still reject the SM3 bytecode.

### Target 1.0.4.0 checks required before enabling the shim

- Verify the actual file-version resource is exactly 1.0.4.0 and the image is 32-bit PE/I386.
- Inspect the real 1.0.4.0 executable's normal and delay import tables for `d3d9.dll!Direct3DCreate9`.
- If it is not a direct import, establish the actual dynamic D3D9 resolution path before relying on the existing main-executable IAT hook.
- Preserve COM vtable method order and HRESULT behaviour; these are D3D9 API contracts, but that does not prove the hook is reached by this executable.
- Record real adapter VendorId/DeviceId, driver version, VS/PS caps, PS2 instruction/temp limits, render-target count, depth formats, and `CreateDevice` flags/results.
- Test the software vertex-processing route when the adapter does not advertise HW T&L. The current hook logs requested VP mode but does not yet prove that it can safely retry a rejected hardware-VP device request as software VP.
- Only enable the cap override after the hook is proven to run before the game's capability gate.

The repository already has `tools/inspect_gtaiv_executable.py` for read-only PE32 version/import inspection. Its default is currently 1.0.0.0 and must be invoked/configured for 1.0.4.0 in this workstream.

## 5. Shader conversion is the main technical project

A mechanical token edit from `ps_3_0` to `ps_2_0` is not a viable converter. Each replacement has to preserve the shader's interface with its paired vertex shader, vertex declaration, constant registers, samplers, textures, blending/depth state and render-target format.

The existing offline tools provide a conservative starting subset:

- Pixel shader lowerer: accepts only an audited subset of PS3 opcodes/registers/declarations, maps SM3 input semantics into PS2 interpolators, counts texture operations and dependent reads, and rejects unsupported instructions, controls, modifiers or register use.
- Vertex shader lowerer: supports a limited straight-line subset, remaps VS3 output declarations into VS2 output registers and checks temporary/constants/instruction budgets. Unsupported flow-control patterns, relative addressing, vertex texture operations and packed/multi-semantic output registers require bespoke work or rejection.
- Paired shader audit: checks VS output ↔ PS input semantic/component compatibility, vertex declaration/FVF layout, stream bindings, textures/samplers, render-target limits, and shader register/instruction limits.
- Runtime fallback mapping is explicit source-hash → replacement-file mapping; conversion output is not automatically approved.

The existing repository's research inspected representative decompiled GTA IV PS3 programs. `deferred_lightingPS1` uses conditional/repetition flow, temporary register r31 and several samplers including s0, s1, s2, s4, s5 and s15; `waterPS1` uses r20; a tree pixel shader uses r20 and multiple samplers. Baseline PS2 has 12 temporary registers, so these programs need structural simplification/replacement, not a profile-token change.

Public shader reference: https://github.com/robi29/GTA-IV-Shaders

The decompiled shader repository is a reference for names, variants and source-level intent, not proof that a particular source file maps to a runtime shader hash in patch 1.0.4.0. Exact shader hashes and material/draw pairings must come from the patched game's captures or a verified executable/resource mapping.

### Required shader families

Prioritise and track coverage separately for:

- basic world/material and unlit passes;
- normal/specular/reflection and vehicle materials;
- character/skin materials;
- trees/foliage/alpha-tested materials;
- water/reflection;
- shadows and lighting;
- deferred-lighting/G-buffer consumers;
- post-processing, blur and screen effects;
- menus, HUD and text.

Each entry needs: 1.0.4.0 source hash, profile, captured paired shader, declarations/constants/sampler interface, draw-state context, conversion audit, emitted SM2 bytecode hash, actual driver `Create*Shader` HRESULT, and visual result. Uncovered shader families remain blockers.

## 6. Capture strategy and startup sequencing

The existing hooks only see shader creation after a D3D9 device has been created. The SM2 compatibility shim can potentially move execution past a shader-version gate, but it cannot guarantee that `CreateDevice` succeeds or that GTA IV reaches shader creation.

The existing shader hook captures the submitted source bytecode, but if the very first unsupported shader makes the game exit, one run may capture only a partial set. A dedicated capture mode therefore needs to:

- install before the first D3D9 capability query;
- log the exact 1.0.4.0 executable version/hash and whether the import hook attached;
- save shader bytecode before calling the real driver's `Create*Shader` method;
- record a failed shader creation as a capture event rather than treating it as a completed conversion;
- optionally use a diagnostic-only placeholder shader path to let initialization continue, clearly labelled as non-rendering capture mode and never as the gameplay renderer;
- record successful/failed device creation, all shader creation HRESULTs, draw pairs, surfaces, viewport and resource bindings;
- keep the placeholder path disabled in normal gameplay.

After capture, run the offline audit and build the fallback library. If the game uses a multi-render-target/deferred pass the GMA cannot support, a larger renderer-level path change may be required. A PS2 shader replacement alone cannot emulate unsupported MRT, texture formats, depth behaviour or post-processing dependencies.

## 7. Performance plan for E5200 + GMA 3100

First establish a working, visually coherent low-end render path. Then profile CPU-side submission and GPU-side workload separately.

### Safe initial settings after launch

```text
-width 640
-height 480
-renderquality 0
-texturequality 0
-shadowdensity 0
-shadowquality 0
-viewdistance 1
-detailquality 1
-novblank
-minspecaudio
```

The documented setting ranges include render quality 0–4, texture quality 0–2, shadow density 0–16, view distance 0–99 and detail distance 0–99. `-novblank` disables V-sync and may introduce tearing. `-minspecaudio` selects the low-end audio footprint. Treat this as a starting benchmark profile, not a guarantee of playable FPS.

References:
- GTA IV launch parameters (2009 list): https://www.gta.cz/eng/gta4/article/parameters/
- Additional command-line option list: https://www.sgc2000.co.uk/2009/01/grand-theft-auto-iv-command-line-options

### Existing command-line flags: what they do and do not do

- `-norestrictions` unlocks graphics-option limits. It is not a performance option.
- `-nomemrestrict` disables managed-resource memory restrictions. It does not add RAM or VRAM and can increase memory pressure.
- `-availablevidmem` and `-percentvidmem` change the game's reported/available video-memory budget. Older option references describe the first value as an available-memory multiplier (example 0.9); newer guides often document a value in MB in specific configurations. The user's `1.0` value should not be interpreted as extra physical VRAM. Leave both overrides out of the first clean performance profile until the game's actual memory query is logged.
- `-noprecache` disables resource precaching. On this machine's HDD it may trade RAM/startup work for more streaming stalls; benchmark it separately, not as a default FPS improvement.

Therefore the current four-flag line is not an SM2 fix and is not a maximum-FPS profile. Once a low-end render path exists, compare one memory option at a time rather than combining them.

### Optimisation order

1. **GPU workload:** lowest resolution, no shadows, very low view/detail distance, simpler material shaders, fewer texture samples and less expensive lighting/reflection/post-processing.
2. **CPU/API overhead:** measure draw count, state changes, texture/stream/shader bindings and duplicate constant uploads. Enable the existing state/binding/constant caches one at a time only after correctness tests.
3. **Memory/streaming:** bound texture and shader caches; avoid full-scene preloads and huge staging surfaces; compare HDD read stalls and pagefile activity.
4. **Frame pacing:** record average and p95 frame time across the same route/weather/time/camera; report effective FPS only from measured frame intervals.

The existing profiler measures CPU wall-time around draw calls/Present and explicitly does not measure GPU time. A high cache-skip count is not a speedup result. All caches remain OFF by default until real-game A/B tests establish both correctness and a frame-time improvement.

## 8. Performance expectations and feasibility

Rockstar's current support page lists a Q6600 / Phenom 9850 class CPU and a 512 MB GeForce 8600 / Radeon HD 3870 class GPU as minimum requirements. It warns that some integrated chipsets may be incompatible. This target has a dual-core E5200 and GMA 3100 with SM2, far below the published GPU class and below the four-core CPU minimum.

Reference: https://support.rockstargames.com/articles/7BOteXZsOSvgaEsyzz743i/grand-theft-auto-iv-pc-system-requirements

Consequences:

- A successful startup is not proof that the world renderer can work.
- A successful SM2 shader compile is not proof that the shader preserves the game's material output.
- A low resolution reduces pixel workload, not AI/simulation/draw-list CPU work.
- A low-end forward-rendering path may be necessary if deferred rendering needs features absent from the GMA caps.
- No 30 FPS target or other FPS number is credible until a real 1.0.4.0 session is measured on the physical machine.
- The first valid milestone is a stable menu/scene render; the next is a short repeatable route with correct materials and no device reset/crash; only then begin FPS optimisation.

## 9. Third-party compatibility references

- ZolikaPatch's author page lists support for 1.0.4.0 and documents fixes for loading time, stuttering, VRAM reporting and high-FPS timing. It is a useful reference for per-build support and engine fixes, not a substitute for SM2 shader compatibility: https://zolika.dev/mods/ivpatch
- Current PCGamingWiki guidance describes FusionFix and modern DXVK paths, but its listed legacy support is aimed at patches 1.0.7.0/1.0.8.0 and Complete Edition; it is not a direct solution for this GMA 3100 + 1.0.4.0 target: https://www.pcgamingwiki.com/wiki/Grand_Theft_Auto_IV
- The public GTA IV shader decompilation repository is the best starting point for shader-family research: https://github.com/robi29/GTA-IV-Shaders

Do not stack multiple graphics wrappers or ASI mods during the first 1.0.4.0 capture. Each added wrapper changes the D3D9 path and makes startup failures harder to isolate.

## 10. Explicit current state

| Item | State |
|---|---|
| User-reported game patch | 1.0.4.0; binary resource not yet independently read |
| User-reported error text | DD3D50 + 'Shader Model 3.0 or higher is required' |
| GMA 3100 native capability | D3D9 / PS2 / VS2 path; no native SM3 |
| Existing SM2 capability shim | Implemented on the earlier 1.0.0.0 research branch only |
| Earlier ZIP build compatibility | Not suitable for the user's 1.0.4.0 target |
| 1.0.4.0 executable version gate | Not implemented yet |
| 1.0.4.0 IAT/import route | Not inspected on the user's binary yet |
| Actual game SM3 shader captures | None from this user's game session |
| Real GMA 3100 gameplay | Not tested |
| FPS improvement | Not measured |

## 11. Engineering sequence

1. Retarget the runtime to an explicit, strict 1.0.4.0 allowlist; update the synthetic version resource and every tool/test that currently assumes 1.0.0.0. Keep 1.0.0.0 support as a separate accepted build if desired.
2. Inspect the real 1.0.4.0 `GTAIV.exe` version and import table. Verify the D3D9 creation hook is reached before the game checks shader caps.
3. Add a 1.0.4.0 synthetic runtime host test covering the cap shim, device creation, software vertex-processing fallback policy, and shader capture-before-failure.
4. Produce a capture-only mode that can inventory the shader library without claiming to render correctly.
5. Map real shader pairs and reduce the easiest materials first. Do not auto-approve converter output.
6. Determine whether the GMA's real render-target/format capabilities can support the game's scene graph. If not, prototype a lower-end forward pass for selected effects/materials.
7. Only after a correct scene renders, run controlled performance A/Bs and package a separate 1.0.4.0 gameplay build.

**Bottom line:** the goal remains an SM2 compatibility and optimisation mod. The current virtual-capability shim is only a gate/capture tool. For this patched retail install, the next real work is 1.0.4.0 version/hook support plus actual shader/render-path coverage—not another INI flag and not an SM3 capability lie.

---

## Research source index

- Rockstar error-code reference (Shacknews reproduction): https://www.shacknews.com/article/56212/rockstar-responds-to-grand-theft
- Historical DD3D50 + SM3 wording: https://list.winehq.org/hyperkitty/list/wine-bugs%40list.winehq.org/thread/ELUXBM2KF2DPPZTSYBV7EGRCHSNQX77Q/
- Intel G33/GMA 3100 hardware: https://datasheet.datasheetarchive.com/originals/library/Datasheet-080/DASF0012448.pdf#page=19
- Intel GMA developer guide: https://www.intel.cn/content/dam/develop/external/us/en/documents/intel-integrated-graphics-performance-developer-s-guide-v2-6-7-166010.pdf#page=7
- XLiveLess patch/loader compatibility: https://www.gtainside.com/gta4/tools/25777-xliveless
- GTA IV patch 1.0.4.0: https://thegta.wiki/wiki/grand-theft-auto-iv/title-update-notes/update-2009-06-20/
- GTA IV command-line parameters: https://www.gta.cz/eng/gta4/article/parameters/
- GTA IV shader decompilation: https://github.com/robi29/GTA-IV-Shaders
- ZolikaPatch supported-version reference: https://zolika.dev/mods/ivpatch
- Rockstar current PC system requirements: https://support.rockstargames.com/articles/7BOteXZsOSvgaEsyzz743i/grand-theft-auto-iv-pc-system-requirements