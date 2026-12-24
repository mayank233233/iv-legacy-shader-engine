#!/usr/bin/env python3
"""Static guardrails for the single-run GTA IV GMA 3100 acceptance package."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
PROFILE = ROOT / "profiles" / "gtaiv-1040-gma3100-one-run-acceptance.ini"
COMMANDLINE = ROOT / "profiles" / "gma3100-lowest.commandline.txt"
INSTALLER = ROOT / "tools" / "install_gtaiv_one_run.ps1"
COLLECTOR = ROOT / "tools" / "collect_gtaiv_one_run_evidence.ps1"
SOURCE = ROOT / "src" / "IVLegacyASI.cpp"
SMOKE = ROOT / "tests" / "asi_runtime_smoke.cpp"
BUILDER = ROOT / "tools" / "build_gma3100_boot_fallbacks.py"

EXPECTED = {
    "StrictGTAIV1040": "1",
    "EnableD3D9Telemetry": "1",
    "EnableSM2CompatibilityMode": "1",
    "EnablePS30CapabilityProbe": "0",
    "EnableShaderFallbacks": "1",
    "ForceWindowedCreateDevice": "1",
    "ForceWindowedCreateDeviceWidth": "800",
    "ForceWindowedCreateDeviceHeight": "600",
    "PreserveWindowedDeviceOnStartupReset": "1",
    "CaptureShaderBytecode": "1",
    "CaptureDrawTelemetry": "1",
    "CaptureDrawMaxCalls": "128",
    "CaptureMaterialStateMaxRecords": "256",
    "BypassSpecularEnableOnce": "1",
    "CaptureShaderConstants": "1",
    "CaptureShaderConstantMaxRecords": "2048",
    "EnableFrameProfiler": "0",
    "EnableRedundantStateCache": "0",
    "EnableBindingCache": "0",
    "EnableShaderConstantCache": "0",
}
SHADERS = {
    "067296A09097C74C", "256F90B33236BB2C", "37DC75BF4A24ACB2",
    "41E651FF2F5D948A", "55C45FB9808B7829", "5DFF8BA3BC106E6E",
    "ADBA2772BB07E492", "E5B061EC6BC2B3AC", "FAB61286135CA8B0",
}

def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit("FAIL: " + message)

def read_general(path: Path) -> dict[str, str]:
    result: dict[str, str] = {}
    section = ""
    for raw in path.read_text(encoding="ascii").splitlines():
        line = raw.strip()
        if not line or line.startswith((";", "#")):
            continue
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip()
        elif section.lower() == "general" and "=" in line:
            key, value = line.split("=", 1)
            result[key.strip()] = value.strip()
    return result

def main() -> int:
    values = read_general(PROFILE)
    for key, value in EXPECTED.items():
        require(values.get(key) == value, f"profile key {key} must equal {value}")
    cmd = COMMANDLINE.read_text(encoding="ascii").lower()
    for flag in ("-width 640", "-height 480", "-renderquality 0",
                 "-texturequality 0", "-shadowdensity 0", "-shadowquality 0",
                 "-viewdistance 1", "-detailquality 1", "-novblank"):
        require(flag in cmd, f"low baseline commandline missing {flag}")
    for forbidden in ("-availablevidmem", "-nomemrestrict", "-norestrictions"):
        require(forbidden not in cmd, f"unsafe/unverified memory switch present: {forbidden}")
    installer = INSTALLER.read_text(encoding="utf-8")
    collector = COLLECTOR.read_text(encoding="utf-8")
    source = SOURCE.read_text(encoding="utf-8")
    smoke = SMOKE.read_text(encoding="utf-8")
    builder = BUILDER.read_text(encoding="utf-8")
    require("9b97e454eb445e6467a70c1867c532e4de328d1dc35b2261ff35f669eb409873" in installer,
            "installer must enforce the known GTA IV 1.0.4.0 executable hash")
    require("D3D9_AVAILABLE_TEXTURE_MEMORY" in source and "HookDeviceGetAvailableTextureMem" in source,
            "passive GetAvailableTextureMem telemetry missing")
    require("TEXTURE_CREATE_FAILED type=3D" in source and "TEXTURE_CREATE_FAILED type=CUBE" in source,
            "volume/cube texture allocation failure descriptors missing")
    require("D3D9_AVAILABLE_TEXTURE_MEMORY seq=1 available_bytes=50331648" in smoke,
            "synthetic test for GetAvailableTextureMem pass-through missing")
    for shader in SHADERS:
        require(shader in installer, f"installer preflight missing PS2 shader {shader}")
    require("D3D9_API_FIRST_FAILURE" in collector and "DEVICE_RESET_RESULT" in collector,
            "collector omits first HRESULT failure or Reset result")
    require("IVLegacy-OneRun-started.txt" in installer and "IVLegacyCaptures" in installer,
            "installer must isolate this run's shader captures and write a timestamp marker")
    require("Join-Path $backupRoot 'IVLegacyConstants'" in installer and
            "Remove-Item -LiteralPath $constantDir -Recurse -Force" in installer and
            "Copy-Item -LiteralPath $savedConstants -Destination $constantDir -Recurse -Force" in installer,
            "installer must back up, clear and restore shader constant sidecars")
    require("$_.LastWriteTime -ge $runStarted" in collector and "500MB" in collector,
            "collector must select only this run's crash dump and retain useful large dumps")
    require("SHADER_FALLBACK" in collector and "D3D9_AVAILABLE_TEXTURE_MEMORY" in collector,
            "collector omits shader/memory telemetry")
    profile_text = PROFILE.read_text(encoding="ascii")
    require("CaptureShaderConstants=1" in profile_text and
            "CaptureShaderConstantMaxRecords=2048" in profile_text,
            "acceptance profile must capture bounded shader constants")
    require("CaptureShaderConstantMaxRecords" in installer,
            "installer must apply the shader-constant record cap")
    require("g_shaderConstantCaptureStageCounts" in source and
            "max_records_per_stage=%lu" in source,
            "ASI must enforce independent VS and PS constant-capture quotas")
    require("'SHADER_CONSTANT_CAPTURE_LIMIT_REACHED'" in collector,
            "collector must surface per-stage constant capture saturation")
    require("'IVLegacyConstants'" in collector and "'D3D9_GET_DEVICE_CAPS_NATIVE'" in collector,
            "collector must include fresh constant sidecars and native adapter/device caps")
    require("'D3D9_CREATE_DEVICE_FINAL_RESULT'" in collector and
            "D3D9_CREATE_DEVICE_FINAL_RESULT" in SOURCE.read_text(encoding="utf-8"),
            "collector/source must record actual CreateDevice flags and device pointer")
    require("'DRAW_CALL '" in collector and "'D3D9_DRAW_CALL'" not in collector,
            "collector must match the actual DRAW_CALL log marker")
    require("'D3D9_SHADER_CREATE_RESULT'" in collector and
            "D3D9_SHADER_CREATE_RESULT seq=%ld stage=%s source_valid=%u" in source,
            "collector/source must record shader source hashes, create HRESULTs and caller RVAs")
    for marker in (
        "VERTEX_DECL_OBJECT_CREATED", "VERTEX_DECL_ELEMENT",
        "SET_VERTEX_DECLARATION", "SET_FVF", "SET_STREAM_SOURCE",
        "SET_VERTEX_SHADER", "SET_PIXEL_SHADER", "SET_TEXTURE",
        "TEXTURE_OBJECT_CREATED", "BUFFER_OBJECT_CREATED",
        "SHADER_OBJECT_CREATED", "SHADER_FALLBACK_OBJECT_MAP"
    ):
        require("'" + marker + "'" in collector,
                f"collector omits draw-pair evidence marker {marker}")
    require("$mapSource = Join-Path $packageDir 'IVLegacyShaderFallbacks.ini'" in installer and
            "$fallbackManifest = Join-Path $packageDir 'IVLegacyFallbacks.sha256'" in installer,
            "installer must consume the packaged fallback map and PSO hash manifest")
    require("Copy-Item -LiteralPath $mapSource -Destination $mapTarget" in installer and
            "Copy-Item -LiteralPath $packagePso[$hash] -Destination $destination" in installer,
            "installer must deploy the validated fallback map and nine PS2 files")
    require("DEPTH_APPROX" in builder and "depth_sample_color_approximation" in builder,
            "rejected oDepth shader must use the tested color-output approximation")
    require("colour_destination = (colour_destination & ~0x000F0000) | 0x000F0000" in builder,
            "rejected COLOR0 mask must be normalized for the PS2 approximation")
    require("lower_depth_preserving" not in builder and "DEPTH_PRESERVE" not in builder,
            "obsolete rejected oDepth-preserving path remains")
    print("PASS: one-run profile, low-risk launch switches, installer preflight and evidence collector")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
