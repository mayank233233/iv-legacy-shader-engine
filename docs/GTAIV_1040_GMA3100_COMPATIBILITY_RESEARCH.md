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

The previous `gtaiv-gma3100-sm2-compat` capability-shim branch and its `GTAIV-GMA3100-SM2-Capture.zip` are strictly tied to file version **1.0.0.0**. That ZIP remains unsuitable for the user's 1.0.4.0 installation.

A separate branch, `research/gtaiv-1040-gma3100-compat`, now has a strict **1.0.4.0** runtime gate, a synthetic 1.0.4.0 PE version resource, a 1.0.4.0-default executable inspector, and a capture validator that requires 1.0.4.0. The previous 1.0.0.0 build was not made permissive and the strict version gate was not disabled. Unknown versions remain rejected in strict mode.

This is source-level and synthetic-test support. The actual user's `GTAIV.exe` version resource and D3D9 import path have not been inspected yet.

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
- An opt-in SWVP retry is now implemented and covered by the synthetic runtime test. It only retries a failed `D3DERR_NOTAVAILABLE` request when the caller explicitly requested hardware VP, the original device caps query succeeds and shows no `D3DDEVCAPS_HWTRANSFORMANDLIGHT`, and the request is not mixed/software/pure-device. It leaves all other creation flags unchanged, changes only the vertex-processing mode, logs both HRESULTs, and is disabled by default. It does not downlevel pixel shaders or fix SM3.
- Only enable the cap override after the hook is proven to run before the game's capability gate.

The repository has `tools/inspect_gtaiv_executable.py` for read-only PE32 version/import inspection. Its default required version is now 1.0.4.0. Run it against the installed executable before treating the patch version or the D3D9 IAT hook path as independently verified.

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

Implementation update (2026-12-20): branch `research/gtaiv-1040-gma3100-compat` contains the strict 1.0.4.0 gate, matching synthetic test executable, version-aware inspector/capture validator, and optional SWVP fallback. GitHub Actions run #625 (run ID 50582612970) passed the Windows x86 build and synthetic runtime smoke test. This is not a real-game test.

| Item | State |
|---|---|
| User-reported game patch | 1.0.4.0; binary resource not yet independently read |
| User-reported error text | DD3D50 + 'Shader Model 3.0 or higher is required' |
| GMA 3100 native capability | D3D9 / PS2 / VS2 path; no native SM3 |
| Previous 1.0.0.0 ZIP | Not suitable for this 1.0.4.0 installation |
| 1.0.4.0 strict runtime gate | Implemented; synthetic host identifies as 1.0.4.0 |
| 1.0.4.0 inspector and capture validator | Updated to require 1.0.4.0 |
| Optional HW-VP → SW-VP retry | Implemented, off by default; synthetic no-HW-T&L rejection test passes |
| Windows x86 CI | Run #625 passed source checks, ASI build, shader inventory and synthetic runtime smoke |
| Actual user's executable version/import path | Not independently inspected |
| Actual game SM3 shader captures | None from this user's game session |
| Real GMA 3100 gameplay | Not tested |
| FPS improvement | Not measured |

## 11. Engineering sequence

1. [Completed in source and synthetic CI] Retarget the runtime to a strict 1.0.4.0 gate; update the PE test resource, inspector, capture validator and docs.
2. [Completed in synthetic CI] Exercise the virtual capability shim and an explicitly opt-in HW-VP → SW-VP retry when native caps lack HW T&L and hardware VP is rejected as unavailable.
3. Inspect the real 1.0.4.0 `GTAIV.exe` file version, SHA-256 and normal/delay import table. Verify whether the main-executable D3D9 IAT hook can attach before capability checks.
4. Capture real 1.0.4.0 D3D9 caps, resources, shader bytecode and paired draw state. A real game capture is still unavailable.
5. Map real shader pairs and reduce the easiest materials first. Do not auto-approve converter output.
6. Determine whether the GMA's real render-target/format capabilities can support the game's scene graph. If not, prototype a lower-end forward pass for selected effects/materials.
7. Only after a correct scene renders, run controlled performance A/Bs and package a separate 1.0.4.0 gameplay build.

**Bottom line:** the strict 1.0.4.0 source target and synthetic device-creation tests now pass CI. The virtual-capability shim and SWVP retry are still only diagnostic/startup mechanisms. The next evidence-dependent task is inspecting the user's real 1.0.4.0 executable/import path and obtaining actual game shader/render-target captures. This branch is not a playable compatibility fix and no target-PC FPS result exists.


---

## 12. Verified GTA IV 1.0.4.0 pixel-shader gate and diagnostic probe

### Executable evidence

The supplied executable was independently hashed on the target PC:

- SHA-256: `9b97e454eb445e6467a70c1867c532e4de328d1dc35b2261ff35f669eb409873`
- PE32 image base: `0x00400000`
- Relevant caller RVA: `0x00005EAD`
- Preferred-base VA: `0x00405EAD`
- Runtime caller address from the ASI log: `0x00C65EAD`
- Implied runtime image base for that run: `0x00C60000`

The code at the caller return address checks HRESULT success, then compares the low word of `D3DCAPS9.PixelShaderVersion` against `0x0300`. A failed pixel check selects the `DD3D50` error text. It next compares the low word of `D3DCAPS9.VertexShaderVersion` against `0x0300`; a failed vertex check selects `DD3D60`.

The capability buffer passed to `GetDeviceCaps` begins at `[ESP+0xB0]`. Therefore the observed stack operands map to:

| Executable operand | D3DCAPS9 field | Field offset |
|---|---|---:|
| `[ESP+0x17C]` | `PixelShaderVersion` | `0xCC` |
| `[ESP+0x174]` | `VertexShaderVersion` | `0xC4` |

This matches the target log: `returned_vs=0xFFFE0300` and `returned_ps=0xFFFF0200`. The pixel version fails the executable's 3.0 comparison; the vertex version passes. This is direct evidence for the reported `DD3D50` gate, not a guess based on the error label.

### New diagnostic-only PS3.0 capability probe

The research branch now adds `EnablePS30CapabilityProbe`, disabled by default. When enabled, it:

1. Changes only `D3DCAPS9.PixelShaderVersion` to the reported PS 3.0 token. The vertex-shader version and every other capability remain unchanged.
2. Suppresses the broader VS+PS compatibility override.
3. Forces shader fallback/substitution OFF.
4. Enables D3D9 telemetry and source-bytecode capture.
5. Logs the native and returned capability values for both IDirect3D9 and IDirect3DDevice9 queries.

This is strictly a startup diagnostic. It does not implement PS3 execution on the GMA 3100. The first submitted PS3 shader may still fail in the driver's real `CreatePixelShader` call; that failure and its bytecode should now be logged/captured instead of being hidden behind the earlier capability gate.

The ready-to-use profile is `profiles/gtaiv-1040-gma3100-ps30-probe.ini`. It enables bounded state/draw tracing (256 material-state records and 32 draw records) so the first post-gate D3D9 calls are visible. Frame profiling and all state/binding/constant caches remain disabled. This trace is diagnostic only and is not a performance measurement.

### Performance and feasibility

The lowest-settings command-line profile targets 640×480, minimum render/texture quality, no shadows, and short view/detail distances. It is a workload-reduction profile, not an FPS guarantee. Do not enable redundant-state, binding or shader-constant caches until a correctly rendered scene has been verified; they can alter state submission and have no proven GTA IV performance result on this target.

**Current milestone:** executable gate disassembled and matched to the target log; pixel-only probe implemented in source. The probe build still requires CI and a target-PC run. No real shader capture, stable scene render, playable result, or FPS measurement has been established.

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

### Post-gate trace update

The disassembly at RVA `0x5F0D` shows a call through `IDirect3DDevice9::SetRenderState` (vtable slot 57), with render-state value `0x1D` and value `1`. The previous probe profile left draw/material telemetry disabled, so this call could execute without an associated log entry. The probe profile now enables bounded state/draw telemetry to expose subsequent D3D9 activity without turning on the frame profiler or correctness-sensitive caches. The target-PC log supplied after the first probe ends at the returned PS 3.0 caps; it does not yet demonstrate a shader-creation call or a specific subsequent failure.


---

## 13. Instruction-level reconstruction of the 1.0.4.0 DD3D50 gate (2026-12-20)

### Branch and image-base mapping

The target executable is PE32 with preferred image base `0x00400000`. Preserve the address forms:

- RVA `0x00005EAD`
- Preferred-base VA `0x00405EAD`
- Runtime VA reported by the target log: `0x00C65EAD`
- Implied runtime image base for that run: `0x00C60000`

The runtime mapping for later instructions below is derived by adding each RVA to `0x00C60000`; those later runtime addresses are not separately observed breakpoints.

### Disassembly and conditions

| RVA | Preferred VA | Instruction / operation | Control-flow meaning |
|---:|---:|---|---|
| `0x5EAD` | `0x00405EAD` | `test eax,eax` | Sets ZF/SF from HRESULT; clears CF and OF. |
| `0x5EAF` | `0x00405EAF` | `jge 0x5EC0` | Signed condition SF=OF. Since TEST cleared OF, this is taken when EAX is nonnegative. |
| `0x5EC0` | `0x00405EC0` | `cmp word ptr [esp+0x17C],0x0300` | Compares the low 16 bits of PixelShaderVersion with 0x0300. |
| `0x5ECA` | `0x00405ECA` | `movzx edi,word ptr [esp+0x174]` | Loads the low 16 bits of VertexShaderVersion into EDI. |
| `0x5ED2` | `0x00405ED2` | `jnb 0x5EE3` | Unsigned condition CF=0. Branches over the DD3D50 error path only if pixel version is >= 0x0300. |
| `0x5ED6` | `0x00405ED6` | Pushes the DD3D50 error argument | Reached when the preceding JNB is not taken. |
| `0x5EE3` | `0x00405EE3` | `cmp edi,0x0300` | Compares the loaded vertex version. |
| not recorded | not recorded | `jge 0x5EFA` | Signed comparison; skips DD3D60 when EDI >= 0x0300. Exact branch-instruction RVA is not asserted here. |
| `0x5EED` | `0x00405EED` | Pushes the DD3D60 error argument | Vertex-version failure path. |

The byte sequence at RVA `0x5EAD` is recorded as `85 C0 7D 0F`, i.e. `test eax,eax` followed by `jge 0x5EC0`.

### Correlation with the target runtime log

The target log records:

- `GetDeviceCaps` HRESULT: `0x00000000`
- caller/runtime address: `0x00C65EAD`
- caller RVA: `0x00005EAD`
- native `VertexShaderVersion`: `0xFFFE0300`
- native `PixelShaderVersion`: `0xFFFF0200`

The capability buffer begins at `[ESP+0xB0]`; therefore `[ESP+0x17C]` is offset `0xCC` (PixelShaderVersion), and `[ESP+0x174]` is offset `0xC4` (VertexShaderVersion).

For the recorded HRESULT of zero, TEST produces SF=0 and OF=0, so JGE is taken to RVA `0x5EC0`. The pixel comparison is `0x0200 - 0x0300` as an unsigned 16-bit comparison: CF=1. Thus JNB at RVA `0x5ED2` is not taken, and the DD3D50 error path is selected. The vertex value's low word is `0x0300`; if execution reaches its comparison, JGE is taken and the DD3D60 path is skipped.

This establishes the DD3D50 selection from the actual returned caps and the disassembled comparisons. It does not rely on the generic Rockstar error-code table.

### Diagnostic PS 3.0 override and later initialization

In the diagnostic run, the probe returned `PixelShaderVersion=0xFFFF0300` while the native value remained `0xFFFF0200`. Under that returned value, the CMP/JNB pair at RVA `0x5EC0/0x5ED2` has CF=0 and the JNB skips DD3D50. The unchanged vertex version also satisfies the subsequent >= 0x0300 check.

Static disassembly separately identifies a later call at RVA `0x5F0D` through `IDirect3DDevice9::SetRenderState` (vtable slot 57), with state `0x1D` set to `1`. This is consistent with execution proceeding beyond the shader-version gate in the diagnostic path. It is not, by itself, proof that the later call was observed in the same target runtime trace or that shader creation succeeded.

### Evidence classification and remaining gap

**Confirmed by executable analysis and target log**
- The RVA/preferred-VA/runtime-VA distinction above.
- Successful native `GetDeviceCaps` result (`hr=0`).
- Native VS/PS version values and their offsets in the returned D3DCAPS9 structure.
- The HRESULT success branch and the pixel/vertex shader-version comparisons.
- With native PS 2.0, the unsigned JNB condition fails and the DD3D50 path is selected.
- With the diagnostic returned PS 3.0 token, that same conditional branch skips DD3D50.

**Not yet established**
- Runtime EFLAGS capture at the actual CMP/JNB instruction addresses; the branch outcome is derived from the recorded operand values and x86 instruction semantics, not from a saved EFLAGS snapshot.
- The exact runtime VA and observed single-step result for each later instruction; only the caller runtime VA is explicitly present in the supplied log.
- The first failing D3D9 operation after the diagnostic gate, if any. The SetRenderState disassembly does not identify a subsequent failure.
- Successful real shader creation, scene rendering, or GMA 3100 compatibility.

**Next evidence required**
Run the existing diagnostic profile with bounded state/draw telemetry and capture one continuous log from the successful `GetDeviceCaps` return through the first failing D3D9 call. The capture should include (a) native and returned caps, (b) HRESULTs and arguments/results for each subsequent D3D9 method, (c) shader bytecode hashes and exact `CreatePixelShader`/`CreateVertexShader` HRESULTs if reached, and (d) the last successful call before termination. If a debugger is available, set execution breakpoints at runtime VA `0x00C65EC0` and `0x00C65ED2` for the native-cap run and record EAX, the compared word, EFLAGS, and whether the branch is taken. For the diagnostic-cap run, record the same values to confirm the bypass and then continue until the first failure. Do not infer a later shader failure from the DD3D50 gate itself.

No compatibility fix or target-PC rendering result is claimed by this analysis.


---

## 14. Post-gate D3D9 HRESULT and callsite tracing (2026-12-20)

### Purpose

The PS 3.0 capability probe intentionally moves GTA IV beyond the native PS 2.0 version check without claiming that the GMA 3100 can execute PS 3.0. The next unknown is which D3D9 operation, if any, fails after that gate. Existing telemetry covered shader creation, several surface operations, state setters, draws and Present, but did not cover the scene boundaries and several transfer/query calls. The research branch now adds bounded result tracing for those paths.

### New D3D9 device hooks

The following IDirect3DDevice9 methods are now wrapped when `CaptureDrawTelemetry=1`:

| Method | Vtable slot | Added records |
|---|---:|---|
| `BeginScene` | 41 | `D3D9_SCENE_CALL_ENTER/RETURN` |
| `EndScene` | 42 | `D3D9_SCENE_CALL_ENTER/RETURN` |
| `Clear` | 43 | `D3D9_SCENE_CALL_ENTER/RETURN`, flags and clear parameters |
| `UpdateSurface` | 30 | `D3D9_RESOURCE_TRANSFER` |
| `UpdateTexture` | 31 | `D3D9_RESOURCE_TRANSFER` |
| `GetRenderTargetData` | 32 | `D3D9_RESOURCE_TRANSFER` |
| `GetFrontBufferData` | 33 | `D3D9_RESOURCE_TRANSFER` |
| `StretchRect` | 34 | `D3D9_RESOURCE_TRANSFER` |
| `ColorFill` | 35 | `D3D9_RESOURCE_TRANSFER` |
| `CreateOffscreenPlainSurface` | 36 | `D3D9_RESOURCE_TRANSFER` |
| `TestCooperativeLevel` | 3 | `D3D9_DEVICE_QUERY` |
| `GetDisplayMode` | 8 | `D3D9_DEVICE_QUERY` |
| `GetBackBuffer` | 18 | `D3D9_DEVICE_QUERY` |

The hook table is populated from the original interface vtable and each wrapper forwards to the saved original function. The diagnostic wrappers return the original HRESULT unchanged. The offscreen-surface trace records the output-argument pointer rather than dereferencing it, so telemetry does not assume the caller supplied a readable output pointer. Event logging is bounded to 256 scene, resource-transfer or device-query records per process.

### Common failed-HRESULT record

The existing result wrappers and the new methods call `TraceD3D9ApiFailure` after the original method returns. For a failed HRESULT, the log now contains:

- `D3D9_API_FAILURE`: monotonically assigned failure index, hook/API name, caller VA, caller RVA relative to the main executable, thread ID, HRESULT and a first-event marker;
- `D3D9_API_FIRST_FAILURE`: emitted once for the first callback to atomically claim the first-failure marker.

The tracer does not rewrite the HRESULT, does not suppress the original operation and does not itself decide whether the game treats a failure as fatal. The phrase “first failure” means the first failed HRESULT observed among these instrumented wrappers. It is not proof of the first failure among every D3D9 COM method, nor proof of the fatal cause. In a multithreaded process, the first-event marker is an atomic callback observation; the separate numeric failure index should not be treated as a total ordering across racing threads.

The existing `profiles/gtaiv-1040-gma3100-ps30-probe.ini` already enables `CaptureDrawTelemetry=1`, `EnableD3D9Telemetry=1` and shader-bytecode capture while leaving shader substitution, SWVP retry, frame profiling and correctness-sensitive caches disabled. The newly added wrappers are therefore enabled by that diagnostic profile. No change to rendering state or shader bytecode is made by these wrappers.

### Synthetic Windows x86 validation

The synthetic D3D9 host now exercises the new scene and resource/query wrappers. It deliberately injects test-only failures to validate caller capture, HRESULT preservation and failure sequencing:

| Synthetic call | Injected/returned HRESULT | Interpretation |
|---|---:|---|
| `Clear` | `0x8876086C` (`D3DERR_INVALIDCALL`) | Deliberate fake-driver failure |
| `GetRenderTargetData` | `0x8876086C` | Deliberate fake-driver failure |
| `TestCooperativeLevel` | `0x88760868` (`D3DERR_DEVICELOST`) | Deliberate fake-driver lost-device result |
| `CreateStateBlock` / `EndStateBlock` | `0x8876086C` | Existing expected fake state-block invalid-call cases |

The uploaded Actions artifact from run #50634939723 (artifact ID `17369871386`) contains the actual synthetic `IVLegacy.log`. It shows the scene calls, all seven transfer operations, the three device queries and the expected failure records with caller VA/RVA and thread information. The injected `Clear`, `GetRenderTargetData` and `TestCooperativeLevel` failures are test fixtures, not target-game or Intel-driver observations.

Windows x86 Actions run #50634939723 completed successfully on commit `da3502faa7edf0977c735afab2e42f0ad966bf6e`. Both the x86 build/runtime-smoke job and the paired-shader vertex-audit job passed. The workflow built `D3D9ShaderProbe.exe` and `IVLegacyASI.asi`; the synthetic D3D9 runtime test passed. The compiler emitted existing signed/unsigned and unused-local warnings, but no build errors. This validates the tested source and fake-interface call paths only.

### Coverage limits

This is not a universal D3D9 failure recorder. In particular, the present hook set does not yet cover:

- `CreateAdditionalSwapChain`, `GetSwapChain`, or the `IDirect3DSwapChain9` methods (including its own `Present`);
- every remaining device method such as `GetRasterStatus`, `ValidateDevice`, `ProcessVertices`, query-object operations and all fixed-function state APIs;
- all resource-interface calls, such as every `IDirect3DSurface9` / texture `LockRect` and `UnlockRect` operation.

A failed HRESULT can also be an expected or tolerated result. The first logged failure must be correlated with the subsequent game control flow, later calls, the final exit/exception and the target runtime log before it is diagnosed as the cause of termination. The first error line alone is not a crash diagnosis.

### Next evidence required on the target PC

Run this exact PS 3.0 diagnostic profile on the actual GTA IV 1.0.4.0 installation with the rebuilt ASI. Preserve the entire `IVLegacy.log`, `D3D9ProbeReport.txt` and all files in `IVLegacyCaptures`. The key evidence is the first target-PC `D3D9_API_FAILURE` after the caller-visible PS 3.0 caps, correlated with:
1. the immediately preceding successful D3D9 calls and their arguments;
2. the failure's caller VA/RVA, thread and exact HRESULT;
3. any shader profile/hash and exact `CreatePixelShader` or `CreateVertexShader` HRESULT if shader creation was reached;
4. the last successful call and the game's subsequent exit or exception.

If the game exits without any `D3D9_API_FAILURE`, that is useful evidence too: the failure may occur outside the hooked methods, in an unhooked COM interface, in code that does not return a failed HRESULT, or through a crash/termination path. Use a debugger to capture the actual exception or exit callsite rather than guessing.

**Status:** the instrumented source and synthetic tests build and pass Windows x86 CI. No target-PC post-gate trace has been produced yet. No first failing GTA IV D3D9 operation, compatibility fix, successful scene render or GMA 3100 gameplay result is claimed.


### Addendum to section 14 — query getters, analyzer output and self-observation guard (2026-12-20)

Three additional state getters are now covered by the `CaptureDrawTelemetry=1` device hook set:

| Method | Vtable slot | Record |
|---|---:|---|
| `GetRenderTarget` | 38 | `D3D9_DEVICE_QUERY` |
| `GetDepthStencilSurface` | 40 | `D3D9_DEVICE_QUERY` |
| `GetViewport` | 48 | `D3D9_DEVICE_QUERY` |

Their output pointers are logged as pointers, not dereferenced by the wrapper. On a successful GetViewport call, the returned viewport dimensions/depth range are recorded. The HRESULT still passes through unchanged and failed results are also sent to the common failure tracer.

#### Important instrumentation correction

The first getter-hook smoke-test attempt exposed a false-positive source: immediately after hooking the new device, the ASI calls `CaptureCurrentSurfaceState` and `CaptureCurrentViewport` to seed its internal telemetry snapshots. Those helpers originally queried through the live device vtable, which now pointed at the new wrappers. The synthetic log showed the ASI's own initial `GetRenderTarget` / `GetDepthStencilSurface` calls (caller RVA `0xFFFFFFFF`) being recorded as if they were game callsites and claiming the first-failure marker. That would have made the diagnostic misleading.

The correction changes the internal surface and viewport snapshot helpers to call the saved original COM function pointers directly. Game calls still enter through the hooked vtable; ASI-owned sampling bypasses the wrappers. A source guard now rejects regressions back to querying those helpers through the live hooked vtable. The corrected synthetic log shows the first *hook-observed* failure as the deliberate game-facing `Clear` test call at caller RVA `0x00002D72`, rather than the ASI's startup snapshot. This distinction is necessary for the later target-PC trace to be interpretable.

#### Log analyzer additions

`tools/analyze_asi_log.py` now parses the new records into structured JSON fields:

- `d3d9_api_failure_count`, `d3d9_api_first_failure`, and `d3d9_api_failures`;
- `d3d9_scene_call_events`;
- `d3d9_resource_transfer_events`;
- `d3d9_device_query_events`.

Each failure record includes API, HRESULT, caller VA, caller RVA, thread, failure index and log-line number. Scene events pair enter/return records by sequence. Transfer and device-query records preserve their parsed arguments and HRESULT outcome. The analyzer's fixture test now covers a Clear failure, the first-failure marker, a failed render-target readback and a device-lost query. The existing JSON schema version remains backward-compatible with the prior fields; these are additive keys.

#### Latest synthetic build evidence

Windows x86 Actions run #50635741649 completed successfully on source commit `cd2e41a58e235ebfaa1507bff255fa886a439a9a`. Both the x86 build/runtime-smoke job and paired-shader vertex-audit job passed. The uploaded artifact ID is `17370485329`.

Artifact contents checked directly:

- `IVLegacy.log` SHA-256: `cbf06960631aeeeabc1bada9f03c6e711da4dbd538a38e69e9d5a4f829711ba8`
- `IVLegacyASI.asi` SHA-256: `4223eb49d9897ccfa2dd3e2ba21796551f816a525707c71f409a7ac4e7959b37`
- The generated `synthetic_draw_analysis.json` reports 7 failed-HRESULT events, 6 scene enter/return records, 7 resource-transfer records, and the device-query records. Its first failure is the deliberately injected `Clear` result `0x8876086C`; later injected results include `GetRenderTargetData`, `TestCooperativeLevel`, `GetRenderTarget`, `GetDepthStencilSurface`, and the existing state-block negative cases.

These log records are produced by fake D3D9 methods in a synthetic test process. Their HRESULTs, caller addresses and RVAs are not observations from GTA IV or an Intel GMA driver. The caller RVAs in this synthetic run resolve against the smoke-test host, not the game's `GTAIV.exe`.

**Current research status:** the post-gate failure telemetry, source guards, parser, and synthetic runtime tests pass Windows x86 CI. The target-PC PS 3.0 probe has not yet generated a continuous post-gate log. The only valid next diagnosis is based on that real trace; no GTA IV runtime failure after the gate, fix, scene render, compatibility or FPS result is established.


### Addendum — pre-device D3D9 checks and native/returned caps parsing (2026-12-20)

#### Interface-level failure tracing

The common failed-HRESULT tracer now also covers these earlier `IDirect3D9` methods:

- `GetDeviceCaps`
- `GetAdapterIdentifier`
- `GetAdapterDisplayMode`
- `CreateDevice` (already traced by the existing device-creation wrapper)

These calls happen before an `IDirect3DDevice9` exists, so their failures can now appear in the same `D3D9_API_FAILURE` sequence as later device-method failures. The adapter-identifier and display-mode wrappers preserve their separate, more detailed operation records as well.

The candidate-support methods `CheckDeviceType`, `CheckDeviceFormat` and `CheckDepthStencilMatch` deliberately remain outside the common first-failure counter. A failure while testing one candidate format is often an ordinary unsupported-combination result, not necessarily a fatal startup failure. Their existing dedicated logs preserve the adapter/type/format/usage arguments and HRESULT, and their records are now parsed separately. This prevents a routine negative capability probe from stealing the first-error marker while keeping the result visible for later analysis.

#### Analyzer distinction between native and virtual capabilities

The ASI source emits different log tags for raw and modified results:
- `D3D9_GET_DEVICE_CAPS_NATIVE`: native `IDirect3D9` caps;
- `DEVICE_GET_DEVICE_CAPS_NATIVE`: unmodified device caps plus caller VA/RVA;
- `DEVICE_GET_DEVICE_CAPS_RETURNED`: caller-visible device caps after the optional compatibility override.

The analyzer previously recognized older, unsuffixed event names. It now parses the actual `_NATIVE` and `_RETURNED` tags and stores each as an independent entry in `device_capability_snapshots`, retaining `stage`, source, decoded VS/PS profile, caller VA/RVA where present, HRESULT, and available capability fields. It also parses `D3D9_GET_ADAPTER_DISPLAY_MODE` into `adapter_display_modes` and `D3D9_CHECK_DEVICE_TYPE` into `device_type_checks`.

A fixture now contains the exact three-way comparison:
- adapter-native: VS 2.0 / PS 2.0;
- device-native: VS 2.0 / PS 2.0, caller VA `0x00C65EAD`, caller RVA `0x00005EAD`;
- device caller-visible: VS 3.0 / PS 3.0, same caller VA/RVA.

This guards against accidentally merging the native hardware response with the virtual values returned to the game.

#### Windows x86 verification and inspected artifact

Latest validation run: [Actions run #50636281754](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/50636281754), commit `ab230b533b5f6e5e56f69b09f77601866ec45a3b`. Both the Windows x86 build/runtime-smoke job and paired-shader vertex-audit job passed. The run compiled the D3D9 probe and x86 ASI, passed source checks and the synthetic runtime smoke test, staged outputs and uploaded artifact ID `17370182560`.

I inspected the actual `synthetic_draw_analysis.json` generated from the artifact's `IVLegacy.log`. Its parsed results include:
- 3 distinct caps snapshots (adapter-native, device-native, device caller-visible);
- 1 adapter display-mode event and 1 device-type check in this synthetic fixture;
- 7 failed-HRESULT events, 6 scene events, 7 resource-transfer records and 6 device-query records;
- first synthetic failure is the intentionally injected `IDirect3DDevice9::Clear` result `0x8876086C`, at smoke-host caller RVA `0x00002D72`.

Artifact hashes:
- `IVLegacy.log`: SHA-256 `26eef07d9359a546eb79de23dca2ad30206d45aa62544a485723965c0601ee40`
- `IVLegacyASI.asi`: SHA-256 `ed72380ff2d9f998ef68dbedf498b695adbd3a49b454a489c4651cc2be1b0eb5`

These are synthetic host outputs. In particular, the `0x00C65EAD`/RVA `0x5EAD` values in the analyzer fixture demonstrate the parser's preservation of the address fields; the CI synthetic runtime artifact itself uses the smoke-host executable and its own caller RVAs. None of the injected HRESULTs or the fake adapter data are target-PC observations.

**Status remains:** all added source, parser and synthetic tests pass Windows x86 CI. The actual GTA IV 1.0.4.0 post-gate trace on the physical GMA 3100 has not been collected. The next decisive evidence still comes from running the PS 3.0 diagnostic profile on the target PC and capturing the complete post-gate log, probe report, and shader captures.


### Addendum — scene/transfer hook audit, injected failure coverage and ordering correction (2026-12-20)

#### Current branch state and the reported coverage gap

The research branch had advanced beyond the older `bfbf458c` / `ab230b5` snapshot. At source HEAD `f1673c44d70fa09ca9c1939d3f04b6cba8c8528d`, the following methods were already present in the copied device vtable and installed when draw telemetry is enabled:

| Device method | Slot | Hook |
|---|---:|---|
| `BeginScene` | 41 | `HookDeviceBeginScene` |
| `EndScene` | 42 | `HookDeviceEndScene` |
| `Clear` | 43 | `HookDeviceClear` |
| `UpdateSurface` | 30 | `HookDeviceUpdateSurface` |
| `UpdateTexture` | 31 | `HookDeviceUpdateTexture` |
| `GetRenderTargetData` | 32 | `HookDeviceGetRenderTargetData` |
| `GetFrontBufferData` | 33 | `HookDeviceGetFrontBufferData` |
| `StretchRect` | 34 | `HookDeviceStretchRect` |
| `ColorFill` | 35 | `HookDeviceColorFill` |
| `CreateOffscreenPlainSurface` | 36 | `HookDeviceCreateOffscreenPlainSurface` |

The PS 3.0 diagnostic profile explicitly sets both `EnableD3D9Telemetry=1` and `CaptureDrawTelemetry=1`, so the conditional installation block containing these hooks is enabled in that profile. These are source-level installation findings, not evidence that GTA IV exercised each method on the physical target.

#### Expanded synthetic runtime failure injection

The runtime smoke host already exercised the scene trio and all seven transfer methods, but the earlier test only injected errors into `Clear` and `GetRenderTargetData` from those groups. The test was extended to inject failures into `BeginScene`, `EndScene`, `UpdateSurface`, `UpdateTexture`, `GetFrontBufferData`, `StretchRect`, `ColorFill` and `CreateOffscreenPlainSurface`. It checks each original HRESULT returned to the caller and verifies the corresponding failure record.

Windows x86 run [#50637758959](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/50637758959), commit `02e9b8ae35dec12e6b91720414dda77488b17fed`, passed both the build/runtime-smoke job and vertex audit. I downloaded and inspected artifact `17370233439` and its `build/bin/IVLegacy.log` and `synthetic_draw_analysis.json`.

The synthetic report contains 17 failed-HRESULT records. The newly added injected failures are recorded in order as indices 10–17:
- 10: `BeginScene` → `0x88760868` (`D3DERR_DEVICELOST`);
- 11: `EndScene` → `0x8876086C`;
- 12: `UpdateSurface` → `0x8876086C`;
- 13: `UpdateTexture` → `0x8876086C`;
- 14: `GetFrontBufferData` → `0x8876086C`;
- 15: `StretchRect` → `0x8876086C`;
- 16: `ColorFill` → `0x8876086C`;
- 17: `CreateOffscreenPlainSurface` → `0x8876086C`.

Indices 8 and 9 are existing deliberately injected state-block errors; indices 1–7 cover the earlier scene, readback, device-query, surface-query and lifecycle probes. The first synthetic failure remains the deliberately injected `Clear` result at index 1. These results validate the wrapper pass-through and failure-recording paths in the fake D3D9 host only.

#### Corrected concurrent first-failure marker

A source audit found a race in the previous tracer. It first assigned `failure_index` with `InterlockedIncrement`, then used a separate `InterlockedCompareExchange` to choose the `first=1` record. A thread assigned index 2 could win that second operation if the index-1 thread was pre-empted between the two atomics.

The tracer now derives `first` directly from `failureIndex == 1`. The separate first-marker global was removed. This makes the first marker agree with the atomic failure-index order even when calls arrive from different threads. The ordering authority is the numeric failure index; raw log-line order and QPC timestamps are not guaranteed to match it under concurrent logging.

The analyzer now sorts `d3d9_api_failures` by `failure_index`. Its parser fixture deliberately places the index-2 log line before index 1 and asserts that the JSON sequence is returned as [1, 2]. This prevents log interleaving from being mistaken for call order.

The concurrency/source and parser changes are on this research branch in commits `4890df58043455624823281ab69c72c3b2304723`, `de283f5313b6abca000dcfa532aa2d2e5cb33cd2`, `e2bbfcb560f67437b2a876116cd568f75c51ee6b`, and `2fde5b63157781428c24b0384ea0959949a9cd08`. Combined Windows x86 build/runtime-smoke and vertex-audit run [#50637936110](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/50637936110) passed. Its artifact `17370937157` was downloaded and inspected: the generated JSON reports all 17 synthetic failures in numeric index order, with `Clear` at index 1 and the newly injected scene/transfer failures at indices 10–17. The deliberately interleaved parser fixture also passed in this run.

#### Remaining coverage boundary

This is still **not** an exhaustive `IDirect3DDevice9` method tracer. The installed vtable hooks cover selected startup, resource, scene, shader, state, query and draw methods. Several HRESULT-returning interface methods are not hooked, including examples such as `SetCursorProperties`, `SetMaterial`, `GetMaterial`, `SetLight`, `GetLight`, `LightEnable`, `SetClipPlane`, `GetClipPlane`, palette/clip-status methods, `GetVertexDeclaration`, `GetFVF`, shader getters and patch draw/delete methods. Calls through other D3D9 COM interfaces are also outside a complete device-vtable audit.

Therefore `D3D9_API_FIRST_FAILURE` means the first failed HRESULT **among the installed, telemetry-enabled hooks**, not necessarily the first failed D3D9 method invoked by the game. A failure in an unhooked method can precede it. The marker also does not prove that the game treated that HRESULT as fatal.

The next instrumentation decision should be driven by target-PC call evidence: capture the first post-gate failure and exception/termination context, then add wrappers for any uninstrumented method actually present on that path. A blanket claim of complete first-call coverage is not justified by the current hook set.


### Addendum — full IDirect3DDevice9 interface coverage inventory (2026-12-20)

Microsoft's `IDirect3DDevice9` method reference lists 116 interface methods. Comparing that list with the current ASI's device-method wrapper definitions and copied-vtable installation yields the following source-level inventory:

| Category | Count | Meaning |
|---|---:|---|
| Methods with ASI wrappers | 76 | Wrapper definitions exist and are installed in the copied device vtable |
| Unwrapped HRESULT methods | 33 | A failed HRESULT from one of these calls is not currently recorded by `TraceD3D9ApiFailure` |
| Unwrapped non-HRESULT methods | 7 | These need a different telemetry design; the HRESULT failure tracer cannot report a failed HRESULT from them |
| Total | 116 | Microsoft Learn's listed `IDirect3DDevice9` methods |

The 76-wrapper count includes `GetSoftwareVertexProcessing`, whose wrapper returns a Boolean rather than an HRESULT. The 75 `HRESULT WINAPI HookDevice...` wrappers plus this Boolean wrapper are all represented in the copied-vtable installation. Some hooks appear more than once in mutually exclusive/conditional installation blocks, so raw source-occurrence counts are higher than the number of unique methods.

#### Unwrapped HRESULT-returning methods

The following 33 interface methods are not currently wrapped:

- `DeletePatch`, `DrawRectPatch`, `DrawTriPatch`.
- `GetClipPlane`, `GetClipStatus`, `GetCurrentTexturePalette`.
- `GetFVF`, `GetIndices`, `GetLight`, `GetLightEnable`, `GetMaterial`, `GetPaletteEntries`.
- `GetPixelShader`, `GetPixelShaderConstantB`, `GetPixelShaderConstantF`, `GetPixelShaderConstantI`.
- `GetRenderState`, `GetStreamSource`, `GetStreamSourceFreq`.
- `GetVertexDeclaration`, `GetVertexShader`, `GetVertexShaderConstantB`, `GetVertexShaderConstantF`, `GetVertexShaderConstantI`.
- `LightEnable`.
- `SetClipPlane`, `SetClipStatus`, `SetCurrentTexturePalette`, `SetCursorProperties`, `SetLight`, `SetMaterial`, `SetNPatchMode`, `SetPaletteEntries`.

Any failed HRESULT from one of these methods can occur before the first record currently reported by `D3D9_API_FAILURE`. This is why the first-failure event remains scoped to installed hooks rather than the entire interface.

#### Unwrapped non-HRESULT methods

These seven methods are not wrapped:

- `GetAvailableTextureMem`
- `GetGammaRamp`
- `GetNPatchMode`
- `GetNumberOfSwapChains`
- `SetCursorPosition`
- `SetGammaRamp`
- `ShowCursor`

They do not all return HRESULTs. A future diagnostic layer would need to record their actual return types or void-call completion rather than pass their values into the HRESULT failure counter. `GetSoftwareVertexProcessing` is already hooked separately.

#### Instrumentation priority

Do not add every remaining method blindly. The strongest candidates for a targeted next wave are the currently unwrapped state and shader readback calls—`GetRenderState`, `GetFVF`, `GetIndices`, `GetStreamSource`, `GetStreamSourceFreq`, `GetVertexDeclaration`, shader getters and shader-constant getters—because they can expose state-query failures around the device/shader path. Still, the actual target-PC trace should determine which wrappers are worth adding. Cursor, palette, fixed-function lighting and patch methods can remain out of the initial wave unless a captured call path implicates them.

This inventory covers only the `IDirect3DDevice9` methods listed by Microsoft Learn. It does not claim coverage of methods on `IDirect3D9`, `IDirect3DSwapChain9`, shader/resource/state-block/query COM interfaces, or other interfaces returned by the device.

Reference: Microsoft Learn, [IDirect3DDevice9 interface](https://learn.microsoft.com/en-us/windows/win32/api/d3d9/nn-d3d9-idirect3ddevice9). The current ASI source audit found 76 unique installed device wrappers at branch HEAD `789751b582bbe10fd3dc2efc5d82d5c4d55cc452`; this is a source inventory, not proof that GTA IV calls those methods on the target machine.


### Addendum — state/shader readback diagnostics (2026-12-20)

#### New method coverage

A second targeted wave adds 14 HRESULT-returning readback wrappers to the opt-in draw-telemetry installation block:

| Method | Device vtable slot |
|---|---:|
| `GetRenderState` | 58 |
| `GetVertexDeclaration` | 88 |
| `GetFVF` | 90 |
| `GetVertexShader` | 93 |
| `GetVertexShaderConstantF` | 95 |
| `GetVertexShaderConstantI` | 97 |
| `GetVertexShaderConstantB` | 99 |
| `GetStreamSource` | 101 |
| `GetStreamSourceFreq` | 103 |
| `GetIndices` | 105 |
| `GetPixelShader` | 108 |
| `GetPixelShaderConstantF` | 110 |
| `GetPixelShaderConstantI` | 112 |
| `GetPixelShaderConstantB` | 114 |

The wrappers save and call the original COM methods, preserve output arguments and HRESULTs, and feed failures into the shared `D3D9_API_FAILURE` tracer. They emit bounded `D3D9_STATE_READBACK` records (maximum 256 events) containing the queried state/register range, output pointer/value metadata, caller VA/RVA and thread ID. Successful getter callsites are now visible, not just failed calls. Constant getter records deliberately log only the start register, count and output pointer; they do not dump constant contents or change them.

The earlier 76-method source inventory is therefore superseded: the current source has 90 unique wrapped methods out of Microsoft's 116 listed `IDirect3DDevice9` methods. The remaining inventory is 19 unwrapped HRESULT methods and seven unwrapped non-HRESULT methods. This count is the unique method wrapper set, not raw installation-statement occurrences; several prior hooks are installed in conditional blocks.

#### Synthetic runtime results

The fake D3D9 device now provides all 14 readback methods. The smoke test first verifies successful output values and object pointers, then injects `D3DERR_INVALIDCALL` into each method and checks the returned HRESULT and matching failure record.

Windows x86 CI [run #50640928610](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/50640928610), commit `61cd72c8e92d5627398954f50fb149e6ec567b98`, passed both the build/runtime-smoke job and the paired vertex audit. Its uploaded artifact is `17371019436`. I inspected its `IVLegacy.log` and `synthetic_draw_analysis.json`:
- 31 total synthetic failed-HRESULT events are present, with monotonically assigned indices.
- Indices 18–31 cover the 14 new readback failures in the table above.
- The structured report contains 28 `d3d9_state_readback_events`: 14 successful calls and 14 injected failures. All include caller VA/RVA and thread metadata.
- The earlier scene and resource-transfer failures remain indices 10–17.
- The first synthetic failure is still the deliberately injected `Clear` at index 1.
- Successful readback operations emitted `D3D9_STATE_READBACK` records before the injected failures.

The first build attempt that included the readback failures falsely reported missing failure records. The ASI had written them, but the smoke harness's `ReadLog()` read only the first 32 KB from the beginning of an increasingly large log. `ReadLog()` now seeks to and reads the newest bounded window. After this correction, all 14 readback failure assertions passed. This was a test-harness observation bug, not a missing ASI failure hook.

#### Structured analyzer support

`tools/analyze_asi_log.py` now parses `D3D9_STATE_READBACK` lines into `d3d9_state_readback_events`, preserving sequence, API name, raw query arguments/output metadata, HRESULT, success state and source log line. `tests/check_asi_log_analyzer.py` includes success and failure fixtures for `GetFVF` and `GetPixelShaderConstantF`. The analyzer regression fixture and runtime-smoke checks both passed in Windows x86 run [#50640470511](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/50640470511), commit `711f7ff12b6451cef7a8fb20a3d202a211a229a8`. Its build job completed successfully, as did the paired vertex audit.

#### Scope caveat

These are source wrappers and synthetic fake-driver tests. They do not show that GTA IV 1.0.4.0 calls any of these getter methods on the physical GMA 3100. The first failure remains the first among the installed, enabled hooks, not a guarantee about all D3D9 interfaces. The target-PC run and its actual post-capability call path remain required before making compatibility claims.
