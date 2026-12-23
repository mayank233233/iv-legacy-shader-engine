# GMA 3100 first shader-substitution playtest

This is the first runtime playtest profile for GTA IV retail 1.0.4.0 on the
Intel GMA 3100. It replaces the PS 3.0 capability-only probe with actual
hash-matched PS 2.0 shader creation.

## What this package does

The target adapter already reports VS 3.0 natively. Its blocker is PS 2.0, so
the profile enables the existing virtual PS 3.0 capability gate while leaving
all other native device caps unchanged. The ASI then substitutes exact,
known PS 3.0 source hashes with PS 2.0 bytecode.

The generator recognizes only the nine PS captures in the December 23 target
capture set. It also translates the PS 3.0 input semantics into the distinct
PS 2.0 input registers: COLOR semantics become v# inputs and TEXCOORD semantics
become t# coordinates. This remapping is necessary; changing only the shader
version token is not a valid PS 3.0-to-PS 2.0 conversion.

- One direct profile-token lowering.
- Five output-register rewrites that route a single MUL/TEXLD through a temp
  register and then MOV to oC0.
- One depth-preserving lowering that keeps the DEF, texture sample, colour
  output and oDepth write. Pixel shader 2.0 has an oDepth output register, so
  this captured shader does not need its depth effect removed.
- Two single-pass approximations: StippleTexture retains the base texture and
  vertex tint but omits screen-space stipple; the large lighting shader keeps
  base albedo and vertex tint but omits its expensive per-pixel lighting,
  shadow and fog calculations.

The two approximations are deliberately localized to their exact source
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

## Verification boundary

The generator performs source-hash verification and structural PS 2.0 token
validation. It does not emulate Intel's D3D9 compiler, validate shader-to-draw
pairs, compare pixels, prove runtime driver acceptance, or measure FPS. The
first run on the physical GMA 3100 is the acceptance test. Keep performance
caches off until the first scene renders; benchmark them afterward.
