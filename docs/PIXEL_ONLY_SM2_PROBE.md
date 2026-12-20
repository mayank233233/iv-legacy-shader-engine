# Isolated PS 2.0 target-adapter probe

This mode tests one compiled pixel-shader bytecode file without loading the normal
six-shader probe bundle and without reading or changing IVLegacyShaderFallbacks.ini.

## Build

From an x86 Visual Studio Native Tools Command Prompt:

    build\compile_shaders.bat
    build\build_probe.bat

The shader build also compiles color_passthrough_vs20.vso, a minimal VS 2.0
shader that forwards POSITION0 and COLOR0 for the optional draw test.

## Convert the captured candidate

Run the conservative PS3-to-PS2 lowerer against the saved GTA IV capture. The
converter writes a candidate only after its structural checks pass:

    "%LocalAppData%\Programs\Python\Python312-32\python.exe" tools\audit_sm3_to_sm2.py "E:\yes\yogtaiv\Grand Theft Auto IV\IVLegacyCaptures\PS_3_0_FAB61286135CA8B0.bin" --emit-dir build\out --report build\out\fab61286135ca8b0-audit.json

Expected output filename:

    build\out\PS_3_0_FAB61286135CA8B0.ps20.pso

Do not fabricate a substitute file if the source capture is missing. A different
bytecode stream would not test the captured shader.

## Creation-only test

    build\run_probe.bat --pixel-only build\out\PS_3_0_FAB61286135CA8B0.ps20.pso --source-hash FAB61286135CA8B0

This creates a HAL D3D9 device using software vertex processing and calls
CreatePixelShader exactly once for the supplied PS 2.0 bytecode. It logs the
adapter identifier/capabilities, source shader hash, compiled bytecode FNV-1a64,
and exact HRESULT. It does not load or require the other standard probe shaders.

## Optional COLOR0 render test

Only after creation succeeds, run:

    build\run_probe.bat --pixel-only build\out\PS_3_0_FAB61286135CA8B0.ps20.pso --source-hash FAB61286135CA8B0 --color-vs build\out\color_passthrough_vs20.vso

This creates a separate simple VS 2.0 shader and declaration that output COLOR0,
then attempts a draw, EndScene, readback and Present. The readback is best-effort.
A successful draw/Present is a probe smoke test, not proof of GTA IV material
correctness or a valid VS/PS pairing.

## Interpretation

- PIXEL_ONLY_CREATE_PIXEL_SHADER with hr=0x00000000 means the adapter accepted
  this PS 2.0 bytecode through the D3D9 HAL software-VP device.
- A failed CreatePixelShader records the driver's exact HRESULT; it does not
  change the global runtime fallback map.
- PIXEL_ONLY_DRAW and PIXEL_ONLY_PRESENT are separate from shader-object
  creation. Do not treat shader creation alone as a rendered frame.
- D3D9ProbeReport.txt is written in the current working directory.

This probe does not approve a GTA IV VS/PS pair, add an ASI fallback mapping,
claim target-game rendering, or measure FPS.
