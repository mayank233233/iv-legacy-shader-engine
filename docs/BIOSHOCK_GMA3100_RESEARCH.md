# BioShock 2007 on Intel GMA 3100 — research plan

**Branch:** bioshock-gma3100-compat  
**Status:** investigation only; no target-machine validation.

## 1. Target system

| Component | Target |
|---|---|
| CPU | Intel Pentium Dual-Core E5200, 2.50 GHz |
| GPU | Intel GMA 3100, G33/G31, PCI 8086:29C2 |
| RAM | 3 GB DDR2 |
| OS | Windows 8.1 x86 |
| Driver | User-reported Intel 8.15.10.2697 |
| Display | 1440x900 native; test 640x480 if available |

## 2. Compatibility boundary

BioShock (2007) was released for a Shader Model 3.0-class GPU. GMA 3100 is an older integrated GPU without native SM3 hardware support. DxDiag's DirectX version/feature-level display must not be confused with the GPU's shader-model support.

The first question is whether the game's D3D device and shader creation path can work with this adapter and driver.

A compatibility shim can sometimes select or supply an alternate shader path, but it cannot safely translate arbitrary shader programs by changing a capability bit. Correct translation requires instruction semantics, register limits, samplers, interpolators, render states and shader interfaces. Unsupported operations must be rejected, not silently approximated.

## 3. Community lead: Asankel SM2 fix

A historical community release is referred to as the BioShock Shader Model 2.0 / Asankel Fix (archived listing reports filename AsankelFix.zip). It is a research lead, not proof of GMA 3100 support.

Before testing any copy:
- verify provenance and scan it with current security software;
- inspect its contents and original instructions;
- record its SHA-256 and exact source;
- preserve a clean game backup;
- do not mix it with other patches during the first test.

This repository does not redistribute the third-party archive. No independently verified GMA 3100 test result is available.

## 4. Performance hypotheses — not measured results

Only after the game renders:
- reduce resolution to 640x480 using supported game settings;
- disable optional shadows, reflections, post-processing and other expensive effects only where the game exposes verified controls;
- use lowest supported texture/detail settings;
- keep asset precaching enabled initially; disabling it may trade memory use for stutter;
- compare frame pacing, not only peak FPS.

The E5200 is also a two-core CPU, but the missing GPU shader path is the first gate. Resolution reduction cannot repair shader-model incompatibility.

Do not assume an 8-bit backbuffer is supported or improves performance. Treat it as an isolated reversible experiment only if a documented setting exists.

## 5. Evidence quality

| Claim | Status |
|---|---|
| Retail minimum specification expects SM3-class graphics | Published requirement |
| GMA 3100 lacks native SM3 support | Hardware constraint |
| Asankel SM2 workaround exists historically | Community archive/listing lead |
| Asankel fix works on GMA 3100 | **Unverified** |
| 640x480 produces 30 FPS | **No benchmark evidence** |
| INI tweaks alone overcome missing SM3 | **False assumption** |
| Project tested on target PC | **No** |

## 6. Engineering stages

### Stage A — establish facts
Identify exact game edition/build, executable version, generated INI path and Intel driver. Capture a clean baseline and exact launch error.

### Stage B — compatibility experiment
Inspect the historical SM2 workaround before use. Test it alone on a backed-up installation. Record device creation, shader creation, scene launch and rendering. Do not spoof D3D caps.

### Stage C — profile a working render path
Inventory actual configuration keys and in-game settings. Make one reversible change per run. The INI tool in this branch inventories keys without assuming undocumented names.

### Stage D — benchmark
Use the same scene, camera, resolution and duration. Repeat at least three times. Report average and low-percentile frame rates only when the capture method measures them reliably.

### Stage E — decide
If shader/device initialisation cannot be made compatible, stop pursuing INI-only tuning. If it renders but remains far below target, document the measured ceiling.

## 7. Distribution

This repository contains original documentation and diagnostic scripts only. It must not contain BioShock assets, executable files, proprietary shader bytecode, third-party patch binaries or cracks.
