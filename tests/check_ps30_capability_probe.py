#!/usr/bin/env python3
"""Guard the opt-in, pixel-shader-only GTA IV capability probe profile."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "src" / "IVLegacyASI.cpp").read_text(encoding="utf-8")
profile = (ROOT / "profiles" / "gtaiv-1040-gma3100-ps30-probe.ini").read_text(
    encoding="utf-8"
)
example = (ROOT / "IVLegacy.ini.example").read_text(encoding="utf-8")

def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"FAIL: {message}")

probe_start = source.find("if (g_pixelShader30CapabilityProbeEnabled)")
probe_end = source.find("if (!g_sm2CompatibilityModeEnabled)", probe_start)
require(probe_start >= 0 and probe_end > probe_start,
        "pixel-only capability probe branch was not found")
probe = source[probe_start:probe_end]
require("caps->PixelShaderVersion = D3DPS_VERSION(3, 0);" in probe,
        "probe must virtualize the pixel-shader version to PS 3.0")
require("caps->VertexShaderVersion =" not in probe,
        "probe must not modify the reported vertex-shader version")
require("warning=virtual_pixel_caps_only_not_hardware_support" in probe,
        "probe log must warn that physical SM3 support is unchanged")
require('"EnablePS30CapabilityProbe", 0, g_iniPath' in source,
        "probe must remain disabled in automatically created INI files")

boot_start = source.find("g_pixelShader30CapabilityProbeEnabled =\n            GetPrivateProfileIntW")
boot_end = source.find("g_captureMaxFiles =", boot_start)
require(boot_start >= 0 and boot_end > boot_start,
        "probe configuration bootstrap block was not found")
boot = source[boot_start:boot_end]
require("g_shaderFallbacksEnabled = FALSE;" in boot,
        "diagnostic probe must forcibly disable shader substitution")
require("g_sm2CompatibilityModeEnabled = FALSE;" in boot,
        "pixel-only probe must suppress the broader VS+PS compatibility override")
require("g_captureShaderBytecode = TRUE;" in boot,
        "probe must capture submitted shader bytecode")
require("g_telemetryEnabled = TRUE;" in boot,
        "probe must keep diagnostic telemetry enabled")

required_profile_settings = {
    "EnablePS30CapabilityProbe": "1",
    "EnableSM2CompatibilityMode": "0",
    "EnableShaderFallbacks": "0",
    "CaptureShaderBytecode": "1",
    "CaptureDrawTelemetry": "0",
    "EnableFrameProfiler": "0",
    "EnableRedundantStateCache": "0",
    "EnableBindingCache": "0",
    "EnableShaderConstantCache": "0",
}
for key, value in required_profile_settings.items():
    require(f"{key}={value}" in profile,
            f"diagnostic profile must set {key}={value}")

require("EnablePS30CapabilityProbe=0" in example,
        "general example must keep the PS3.0 probe disabled by default")

require('"CaptureMaterialStateMaxRecords", 4096, g_iniPath' in source,
        "material-state trace limit must default to a finite value")
require("g_materialStateLogMaxRecords > 4096" in source,
        "material-state trace limit must be clamped")
require("CaptureMaterialStateMaxRecords=256" in profile,
        "probe profile must cap material-state records at 256")
require("CaptureDrawTelemetry=1" in profile and "CaptureDrawMaxCalls=32" in profile,
        "probe profile must enable only a bounded draw/state trace")

print("PASS: opt-in PS3.0 pixel-only probe, substitution disabled, bytecode capture enabled")
