# GMA 3100 first shader-substitution playtest

This is the first runtime playtest profile for GTA IV retail 1.0.4.0 on the
Intel GMA 3100. It replaces the PS 3.0 capability-only probe with actual
hash-matched PS 2.0 shader creation.

## What this package does

Intel's G31 product specification lists the GMA 3100 hardware at Vertex
Shader Model 2.0 and Hardware Pixel Shader 2.0. Historical GTA IV startup
logs show the successful CreateDevice request used flags 0x24, including
D3DCREATE_SOFTWARE_VERTEXPROCESSING. After creation, the device-level
IDirect3DDevice9::GetDeviceCaps query reported VS 3.0 while
HWTransformAndLight was 0. Microsoft documents that this device-level query
returns software vertex-pipeline capabilities in software-VP mode. Therefore
the logged VS 3.0 is not evidence of GMA 3100 hardware VS 3.0 support.

Do not conflate the adapter-level IDirect3D9::GetDeviceCaps result with the
device-level IDirect3DDevice9::GetDeviceCaps result: they describe different
stages/capability sets. The profile enables the virtual SM3 gate for the game,
then the ASI substitutes exact, known PS 3.0 source hashes with PS 2.0
bytecode. The compatibility report changes version fields only; it does not
add hardware features.

The generator recognizes only the nine PS captures in the December 23 target
capture set. It translates PS 3.0 input semantics into PS 2.0 registers:
COLOR semantics become v# inputs and TEXCOORD semantics become t# coordinates.
Crucially, PS 3.0 `dcl_usage` carries a semantic token and destination, while
PS 2.0 input/texture `dcl` uses a two-operand instruction with declaration token
`0x80000000` followed by the destination register. A sampler declaration also
has two operands, but its first operand is the sampler texture-type token (for
2D, `0x90000000`). The one-operand form `0x0100001F <destination>` is malformed
for these PS 2.0 declarations. The December 23 target run accepted seven of the nine initial candidates and
rejected two. The current generator updates those two exact-hash candidates:
the large-lighting fallback now emits a full COLOR0 declaration mask, and the
depth-map fallback writes the sampled depth to oC0 rather than requesting oDepth.
These are candidate corrections only; they have not yet been run through the
Intel driver on the target PC.

- One direct profile-token lowering.
- Five output-register rewrites that route a single MUL/TEXLD through a temp
  register and then MOV to oC0.
- One depth-map approximation that samples the depth texture and writes the
  sample to oC0. It deliberately omits the oDepth write because that candidate
  was rejected by the target driver; it is not a depth-buffer-equivalent
  replacement.
- Two single-pass approximations: StippleTexture retains the base texture and
  vertex tint but omits screen-space stipple; the large lighting shader keeps
  base albedo and vertex tint but omits its expensive per-pixel lighting,
  shadow and fog calculations.

The three approximations are deliberately localized to their exact source
hashes. They are not global quality settings and do not modify game assets.
All nine outputs are validated structurally against the target's 12-temp,
64-arithmetic-slot and 32-texture-slot limits. That is not evidence that the
Intel driver accepts them or that their appearance matches the original.

## Build on the target PC

From the repository root, using Python 3.10 or newer:

\`\`\`bat
python tools\\build_gma3100_boot_fallbacks.py "E:\\yes\\yogtaiv\\Grand Theft Auto IV\\IVLegacyCaptures" --output-dir "E:\\yes\\yogtaiv\\Grand Theft Auto IV\\IVLegacyFallbacks" --map-file "E:\\yes\\yogtaiv\\Grand Theft Auto IV\\IVLegacyShaderFallbacks.ini" --report "E:\\yes\\yogtaiv\\Grand Theft Auto IV\\IVLegacyFallbackBuild.json"
\`\`\`

The command refuses to generate a complete map if any input file is missing,
mis-sized or does not match its filename's FNV-1a-64 hash. It writes nine PS 2.0
candidates and a \`[ShaderFallbacks]\` map in the GTA IV directory.

Copy \`profiles/gtaiv-1040-gma3100-first-playtest.ini\` to the game directory as
\`IVLegacy.ini\` (back up the existing INI first). Keep the PS 3.0 diagnostic
probe OFF: it intentionally disables shader fallbacks.

## What to check after the run

1. \`IVLegacy.log\` should show \`SM2_COMPATIBILITY_MODE_ENABLED\`, then
   \`SHADER_FALLBACK_APPLIED\` for the mapped hashes. A fallback attempt is not
   enough; the result must be \`hr=0x00000000\`.
2. Any unmapped PS 3.0 shader or failed PS 2.0 creation is still a blocker.
3. Check whether the game reaches a rendered menu or world scene. A created
   D3D9 device or a successful shader-create call is not proof of gameplay.
4. Report the result, including the first failure after device creation, so
   the next change is aimed at the actual blocker.
## D3D9 reset and render-path telemetry

With `CaptureDrawTelemetry=1`, the ASI records BeginScene/EndScene/Clear
entry and return events plus the first configured number of draw calls. Reset
telemetry records the original presentation parameters, caller thread, window
thread and whether those threads match. It records
`DEVICE_RESET_CALL_ENTER` immediately before the original Reset call and
`DEVICE_RESET_RESULT` with the HRESULT and elapsed QPC ticks after it returns.
Calls to `IDirect3D9::GetDeviceCaps` on the Reset thread also receive explicit
entry/return markers. Successful and failed Present calls have separate
`DEVICE_PRESENT_CALL_ENTER` and `DEVICE_PRESENT_CALL_RETURN` records.

The latest target log proves that `-windowed` alone is insufficient: GTA IV
still creates its first device at 1440x900 exclusive fullscreen, then asks for
an 800x600 windowed Reset. The new opt-in `ForceWindowedCreateDevice=1`
setting rewrites the initial CreateDevice presentation parameters to 800x600
windowed before forwarding them to Direct3D. It requires a valid game window,
skips adapter-group devices, and is disabled by default in the ASI. The
target-specific first-playtest profile enables it. Set it to 0 to revert.
This removes the initial fullscreen-to-windowed transition if the runtime
accepts the modified request; it does not guarantee Reset will return or that
a frame will render.

A Reset entry marker without a corresponding result means the original Reset
call did not return before the log stopped. It does not provide an HRESULT and
cannot by itself distinguish a driver hang from a process crash. No
BeginScene, draw, or Present event means no such call was observed; it is not
proof that a frame was rendered.

## Verification boundary

The generator performs source-hash verification and structural PS 2.0 token
validation, including two-operand input/texture DCLs (`0x80000000` declaration
token plus destination) and two-operand sampler DCLs (texture-type token plus
sampler destination). The self-test now rejects the previous one-operand input DCL form. Windows
x86 workflow run [#775](https://github.com/mayank233233/iv-legacy-shader-engine/actions/runs/51300062541)
passed the source checks, shader audits, x86 ASI build and synthetic D3D9
runtime smoke test. The smoke test verifies that an initial 1440x900 fullscreen
request is forwarded as 800x600 windowed when the opt-in is enabled. It does
not measure or prove behaviour of the Intel driver. These tests do not emulate Intel's D3D9 compiler,
validate shader-to-draw pairs, compare pixels, prove runtime driver acceptance,
or measure FPS. The
first run on the physical GMA 3100 is the acceptance test. Keep performance
caches off until the first scene renders; benchmark them afterward.
