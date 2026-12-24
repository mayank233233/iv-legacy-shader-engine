# GTA IV GMA 3100 SM2 compatibility work

## Target and constraints

This branch targets the original 32-bit PC release, `GTAIV.exe` file version `1.0.4.0`, on Windows x86 with Intel GMA 3100 (8086:29C2). Intel's G31 graphics specification lists the GMA 3100 hardware as Vertex Shader Model 2.0 and Hardware Pixel Shader 2.0. A compatibility layer cannot add native SM3 instructions, extra shader registers, render targets, or missing hardware features.

Historical GTA IV logs show the successful CreateDevice request used flags `0x24`, including `D3DCREATE_SOFTWARE_VERTEXPROCESSING`. The subsequent `IDirect3DDevice9::GetDeviceCaps` call reported VS 3.0 with `HWTransformAndLight=0`. Microsoft documents that this device-level call retrieves software vertex-pipeline capabilities when software VP is active. This explains why the device-level API could report VS 3.0 without implying that the GMA 3100 silicon implements hardware VS 3.0. Adapter-level `IDirect3D9::GetDeviceCaps` results must be kept separate from device-level software-pipeline results.

Rockstar's published error-code mapping distinguishes `DD3D50` (DirectX 9 video card required) from `DD3D60` (Shader Model 3.0 or higher required). When the code and displayed text disagree, capture the exact dialog and D3D9 report rather than assuming either diagnosis.

## What this branch implements

- An opt-in `EnableSM2CompatibilityMode=1` setting, default OFF.
- A narrow virtual capability override: only `VertexShaderVersion` and `PixelShaderVersion` are reported to the game as 3.0.
- All other capability fields remain the real driver values.
- The override is applied to both `IDirect3D9::GetDeviceCaps` and `IDirect3DDevice9::GetDeviceCaps`.
- The two calls are not interchangeable: the device-level call reports software
  vertex-pipeline capabilities when the device was created in software VP mode.
- Enabling the mode forces D3D9 telemetry and source shader-bytecode capture, including bytecode submitted to shader creation when the hardware driver rejects it.
- The override is disabled when strict GTA IV 1.0.4.0 validation is disabled.
- The existing runtime fallback continues to accept only explicit source-hash mappings to validated `vs_2_0` / `ps_2_0` bytecode.

## What it does not implement

- It does not emulate SM3 on the GMA 3100.
- It does not translate arbitrary VS3/PS3 shaders.
- It does not automatically approve generated shader replacements.
- It does not prove that the game gets past all later capability, resource, shader, or renderer gates.
- It does not yet establish a playable game or any FPS result on the target PC.

The first run is a **capture run**, not the final performance configuration. A successful capture can provide shader bytecode for conservative offline analysis. Shaders using unsupported flow control, dependent reads, register layouts, semantics, or paired-stage interfaces must be rejected or individually redesigned. A successful bytecode conversion alone is not proof of correct visuals.

## First-run configuration

Back up any existing `IVLegacy.ini`. Use the 32-bit ASI only with the exact original 1.0.4.0 executable and a working ASI loader. In the game's `IVLegacy.ini`, set:

```ini
[General]
StrictGTAIV1040=1
EnableSM2CompatibilityMode=1
EnableShaderFallbacks=0
EnableSoftwareVertexProcessingRetry=0
CaptureShaderBytecode=1
```

The optional `EnableSoftwareVertexProcessingRetry` setting defaults to 0. When deliberately enabled, it retries only a rejected hardware-VP device request on an adapter whose native caps lack hardware T&L; it will not retry mixed, software, or pure-device requests. This only changes vertex processing and does not solve a PS3 shader requirement.

The 1.0.4.0 runtime gate and this retry have passed the synthetic Windows x86 test. That test does not prove the user's actual executable import table or GMA driver behaviour.

Start the game once through its normal launcher. The mode does not bypass the game's launcher, activation, or disc checks. If the ASI attaches, collect `IVLegacy.log` and the `IVLegacyCaptures` directory from the game folder. The log should contain `SM2_COMPATIBILITY_MODE_ENABLED` and `SM2_COMPAT_CAPS_REPORTED` entries. If the ASI reports a target-version mismatch, stop; do not disable strict validation.

For the next step, shader captures need to be paired with the game's real draw state and reviewed offline. Do not add guessed hashes to `IVLegacyShaderFallbacks.ini`. Only use a replacement after the paired audit accepts its interfaces and register limits and after it has been visually validated on the target driver.

## Lowest-load launch profile

Copy the lines in `profiles/gma3100-lowest.commandline.txt` into `commandline.txt` in the game's folder. This sets 640x480, minimum texture/render quality, no dynamic shadows, and very short view/detail distances. `-novblank` disables V-sync and can introduce tearing. These settings reduce workload only after the game launches; they cannot solve a shader-version gate.

Do not use `-norestrictions`, `-nomemrestrict`, or fabricated video-memory values as FPS fixes. They remove limits or alter reported memory; they do not lower shader model requirements and may increase memory pressure.

## Performance measurement

After a real SM2 fallback run reaches gameplay, compare the same scene with one optimization enabled at a time. The state, binding, and shader-constant caches are CPU-side experiments, disabled by default, and can be slower or unsafe if their single-thread/device/state-block assumptions are violated. Keep diagnostic capture disabled during clean timing runs. Use the existing frame profiler only for CPU frame intervals; it explicitly does not measure GPU time. No minimum FPS or 30 FPS target is claimed until an actual target-PC benchmark is supplied.
