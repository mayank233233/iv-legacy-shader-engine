from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
probe = (ROOT / "src" / "D3D9ShaderProbe.cpp").read_text(encoding="utf-8")
compile_bat = (ROOT / "build" / "compile_shaders.bat").read_text(encoding="utf-8")
run_bat = (ROOT / "build" / "run_probe.bat").read_text(encoding="utf-8")
shader = ROOT / "shaders" / "color_passthrough_vs20.hlsl"

required_probe_tokens = (
    '"--pixel-only"',
    "CreatePixelShader(pixelCode.data(), &pixelShader)",
    "D3DCREATE_SOFTWARE_VERTEXPROCESSING",
    "PIXEL_ONLY_CREATE_PIXEL_SHADER",
    "PIXEL_ONLY_BYTECODE_FNV1A64",
    "PIXEL_ONLY_DRAW",
    "D3DDECLUSAGE_COLOR",
)
missing = [token for token in required_probe_tokens if token not in probe]
if missing:
    raise SystemExit("pixel-only probe source is missing: " + ", ".join(missing))
if not shader.is_file():
    raise SystemExit("COLOR0 passthrough VS2 HLSL source is missing")
if "color_passthrough_vs20.hlsl" not in compile_bat:
    raise SystemExit("FXC build does not compile the isolated COLOR0 VS2")
if '"--pixel-only"' not in run_bat:
    raise SystemExit("run_probe.bat does not expose the isolated pixel-only route")
if "D3D9ShaderProbe.exe %*" not in run_bat:
    raise SystemExit("run_probe.bat does not forward pixel-only CLI arguments")
print("PASS: isolated PS2 creation probe and optional COLOR0 render path are wired")
