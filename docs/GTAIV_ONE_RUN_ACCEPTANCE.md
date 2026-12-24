# GTA IV 1.0.4.0 / GMA 3100 — single-run acceptance package

## Purpose

This is a diagnostic acceptance run for the existing ASUS P5KPL-AM IN,
Pentium Dual-Core E5200, Intel GMA 3100, 3 GB RAM and Windows 8.1 x86 target.
It is designed to collect enough evidence from one launch to classify startup,
device Reset, shader creation, rendering and resource-allocation failures.

It is **not** a claim that GTA IV is playable, a performance benchmark, or a
guarantee that the GMA 3100 can execute the game's complete graphics workload.

## Known baseline facts

- The verified game executable is retail GTA IV 1.0.4.0, SHA-256
  \`9b97e454eb445e6467a70c1867c532e4de328d1dc35b2261ff35f669eb409873\`.
- Intel's G31 product specification lists GMA 3100 hardware Vertex Shader
  Model 2.0 and Pixel Shader 2.0. Historical target runs created the D3D9
  device with software vertex processing (CreateDevice flags 0x24); the
  resulting device-level API query reported VS 3.0 with hardware T&L disabled.
  Microsoft's Direct3D documentation says the device-level GetDeviceCaps
  call reports software vertex-pipeline capabilities in this mode. That API
  result must not be described as hardware VS 3.0 support.
- Adapter-level and device-level GetDeviceCaps values must be treated
  separately. The current ASI records device MaxVertexShaderConst and VS20Caps
  before and after the compatibility override; older adapter-level
  MaxVSConst=0 observations do not establish the created software device's
  constant limit.
- Virtual PS3 capability reporting only passes the game's capability gate.
  It does not add PS3 hardware support.
- Previous fallback-enabled logs showed 7/9 PS2 pixel shaders accepted and
  two rejected: \`41E651FF2F5D948A\` and \`E5B061EC6BC2B3AC\`.
- The same historical startup run showed three VS3 shader creation failures
  (\`0x8876086C\`) with no approved runtime vertex fallback mappings. A
  stage-only VS audit is not enough to approve a runtime replacement; exact
  draw-level VS/PS pairings and register-link compatibility are required.
- A previous DD3D80 code of \`-2005530520\` is \`0x88760868\`
  (\`D3DERR_DEVICELOST\`). This is not the same as
  \`D3DERR_OUTOFVIDEOMEMORY\` (\`0x8876017C\`). An unknown "out of video
  memory" popup must be diagnosed from its own HRESULT/API failure, not
  inferred from a device-lost code.

## Device and capability correlation

The analyzer keeps the initial CreateDevice request, any failed request, and the
optional software-VP retry separate. The final result records the actual
behavior flags and returned device pointer. The native
`IDirect3DDevice9::GetDeviceCaps` and caller-visible caps records carry that
same device pointer. The paired audit selects the native caps for the exact
created device; it refuses to use an adapter-only record or a caps snapshot
belonging to a different device.

## What the package changes

The installer checks the exact game executable hash, checks the nine expected
pixel-shader map entries, validates that all corresponding PS2 bytecode files
exist and have PS2.0 version/END tokens, and verifies the new ASI against the
package SHA-256 manifest. It aborts before changing files if the preflight fails.

It backs up the current ASI, INI, commandline, log, shader map, nine replaced
PS2 files, and any previous `IVLegacyCaptures` and `IVLegacyConstants`
directories. It installs the new ASI and hash-verified fallback payload,
changes only supported `[General]` keys in `IVLegacy.ini`, clears old capture
directories and starts a fresh timestamped run. It sets a low-resolution,
no-fake-memory commandline baseline. It does not modify GTAIV.exe or original
game assets.

The INI enables:
- 800x600 windowed CreateDevice and the CI #787 no-driver-probe startup Reset
  preservation path.
- Actual hash-matched PS2 pixel-shader fallback substitutions, not just a
  virtual PS3 capability report.
- Bounded draw/material telemetry (128 draw records), shader bytecode capture,
  and bounded vertex/pixel float, integer and boolean shader-constant capture
  (up to 2,048 VS and 2,048 PS setter-call records, independently capped).
- Device-level native and returned VS constant limits and VS20Caps.
- One-shot specular-enable bypass used by the earlier controlled probe.

Frame profiling and state/binding/constant caches remain disabled so the
diagnostic run does not mix unrelated optimization experiments into the test.
Constant *capture* is enabled: this records bounded SetVertexShaderConstant and
SetPixelShaderConstant calls with the active shader object, frame, register
range and raw values. It is needed to establish whether c208-c211 and the
dynamic bone-matrix constants are populated and which shader receives them.
The capture has a 2,048-record ceiling per stage and is diagnostic, not a
performance configuration. If either stage fills its quota, the log marks
that stage so missing constants are not mistaken for constants the game never
submitted.

## Preflight and one target-PC launch

1. Exit GTA IV.
2. Extract the package folder anywhere.
3. Open PowerShell. Paste only the command line below; do not include the
   visible prompt text such as \`PS C:\\Users\\mayank>\`:

   \`\`\`powershell
   Set-ExecutionPolicy -Scope Process Bypass -Force
   & '.\\Install-GTAIV-OneRun.ps1'
   \`\`\`

   Run it from the extracted package folder. It must print
   \`ONE-RUN ACCEPTANCE PACKAGE INSTALLED\`. A preflight error means do not
   launch; send the exact error text.
4. Launch GTA IV once using the normal shortcut. Do not add memory-related
   switches to the shortcut. The package sets \`commandline.txt\` to the low
   baseline and preserves the previous file in the backup folder.
5. Let the one launch reach the menu/scene or fail. Do not repeatedly relaunch
   to chase another code path. Record what appeared on screen and the exact
   displayed error text/code.
6. Close the game, then collect evidence with:

   \`\`\`powershell
   Set-ExecutionPolicy -Scope Process Bypass -Force
   & '.\\Collect-GTAIV-OneRunEvidence.ps1'
   \`\`\`

   The collector creates a ZIP in Downloads with the clean log, filtered
   summary, INI/commandline, shader captures/fallbacks, system details and a
   crash dump if it is below the archive size limit.

## How the single run will be classified

| Result | Evidence-driven next action |
|---|---|
| CreateDevice never succeeds | Inspect CreateDevice attempts, presentation parameters and first HRESULT |
| Device succeeds, Reset returns lost/fails | Inspect bypass eligibility, Reset args/result, thread identity and exception records |
| Reset succeeds, shader creation fails | Identify exact failing VS/PS hash and PS2/SM2 acceptance; no capability-mask guessing |
| Textures/buffers/surfaces fail | Inspect requested dimensions/format/pool/usage and exact HRESULT; compare with available-memory telemetry if the game queried it |
| BeginScene/draw calls occur but Present fails | Diagnose render-target/surface state and Present HRESULT |
| Present succeeds but no scene is visible | Inspect draw records, VS/PS pairings, stream/declaration bindings and render states |
| Real scene appears | Move to gameplay/stability, then separate measured FPS optimization |

\`GetAvailableTextureMem\` is observed only when the game itself calls it.
The ASI does not poll the legacy driver independently. Its return value is an
advisory driver report, not a measurement of dedicated VRAM or total system
memory. Texture, buffer and surface creation HRESULTs are logged separately.

## Explicit limitations

- Two PS2 fallback candidates were rejected in the historical target trace.
  The replacements in this package are improved approximations, not proven
  fixes; the single target run must confirm the Intel driver accepts them.
- Three captured VS3 shaders previously failed creation. Their replacements
  must be paired with the PS fallback and validated before runtime mapping;
  the one-run telemetry is intended to capture those relationships.
- Synthetic Windows x86 CI tests validate compilation and hook behavior on a
  fake D3D9 device. They do not prove target-driver acceptance or actual
  rendering on the GMA 3100.
- The diagnostic telemetry can reduce performance. Do not use this run to
  claim an FPS result.
