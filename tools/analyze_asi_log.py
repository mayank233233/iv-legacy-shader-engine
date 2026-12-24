#!/usr/bin/env python3
"""Summarize IV Legacy D3D9 logs and correlate draw calls with shader hashes.

The report is observational: it counts submissions and associations recorded by
the ASI. It does not infer GPU time, shader execution cost, triangles actually
rasterized, or frame rate.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any

TOKEN_RE = re.compile(r"([A-Za-z][A-Za-z0-9_]*)=([^\s]+)")
PRIMITIVE_NAMES = {
    1: "POINTLIST",
    2: "LINELIST",
    3: "LINESTRIP",
    4: "TRIANGLELIST",
    5: "TRIANGLESTRIP",
    6: "TRIANGLEFAN",
}


def parse_fields(line: str) -> dict[str, str]:
    """Parse key=value tokens from one IVLegacy.log line."""
    return {key: value.rstrip(",;") for key, value in TOKEN_RE.findall(line)}


def normalize_pointer(value: str | None) -> str | None:
    if value is None:
        return None
    text = value.strip().lower()
    if text in {"0", "00000000", "0x0", "0x00000000", "(nil)", "null"}:
        return None
    if text.startswith("0x"):
        text = text[2:]
    return text.lstrip("0") or "0"


def int_field(fields: dict[str, str], name: str, default: int = 0) -> int:
    raw = fields.get(name)
    if raw is None:
        return default
    try:
        return int(raw, 0)
    except ValueError:
        return default


def shader_key(shader: dict[str, Any] | None, pointer: str | None) -> str:
    if shader is None:
        return "unmapped" if pointer is not None else "fixed-function/null"
    return f"{shader['stage']}:{shader['hash']}"


def parse_render_target_bindings(raw: str) -> list[dict[str, Any]]:
    """Parse per-draw RT snapshots: slot:pointer:width:height:format:type:usage:pool:ms:quality."""
    targets: list[dict[str, Any]] = []
    for item in raw.split(";"):
        if not item:
            continue
        parts = item.split(":")
        if len(parts) != 10:
            continue
        try:
            targets.append({
                "index": int(parts[0], 0),
                "object": normalize_pointer(parts[1]),
                "width": int(parts[2], 0),
                "height": int(parts[3], 0),
                "format": int(parts[4], 0),
                "type": int(parts[5], 0),
                "usage": int(parts[6], 0),
                "pool": int(parts[7], 0),
                "multisample_type": int(parts[8], 0),
                "multisample_quality": int(parts[9], 0),
            })
        except ValueError:
            continue
    return targets


def parse_viewport_snapshot(raw: str) -> dict[str, Any] | None:
    """Parse x:y:width:height:minZ-bits:maxZ-bits viewport snapshots."""
    if not raw or raw.lower() == "unknown":
        return None
    parts = raw.split(":")
    if len(parts) != 6:
        return None
    try:
        return {
            "x": int(parts[0], 0),
            "y": int(parts[1], 0),
            "width": int(parts[2], 0),
            "height": int(parts[3], 0),
            "min_z_bits": int(parts[4], 16),
            "max_z_bits": int(parts[5], 16),
        }
    except ValueError:
        return None


def parse_depth_stencil_target(raw: str) -> dict[str, Any] | None:
    """Parse one depth snapshot: pointer:width:height:format:type:usage:pool:ms:quality."""
    parts = raw.split(":")
    if len(parts) != 9:
        return None
    try:
        return {
            "object": normalize_pointer(parts[0]),
            "width": int(parts[1], 0),
            "height": int(parts[2], 0),
            "format": int(parts[3], 0),
            "type": int(parts[4], 0),
            "usage": int(parts[5], 0),
            "pool": int(parts[6], 0),
            "multisample_type": int(parts[7], 0),
            "multisample_quality": int(parts[8], 0),
        }
    except ValueError:
        return None


def decode_shader_version(raw: str | None, stage: str) -> dict[str, Any] | None:
    if raw is None:
        return None
    try:
        token = int(raw, 0)
    except ValueError:
        return None
    major = (token >> 8) & 0xFF
    minor = token & 0xFF
    marker = (token >> 16) & 0xFFFF
    expected_marker = 0xFFFE if stage.upper() == "VS" else 0xFFFF
    if marker != expected_marker or major == 0:
        return None
    return {
        "token": f"0x{token:08X}",
        "major": major,
        "minor": minor,
        "profile": f"{stage.lower()}_{major}_{minor}",
    }


def hresult_succeeded(raw: str | None) -> bool | None:
    if raw is None:
        return None
    try:
        return (int(raw, 0) & 0x80000000) == 0
    except ValueError:
        return None


def decode_vertex_processing_mode(flags: int) -> str:
    mode_bits = flags & 0xE0
    if mode_bits == 0x20:
        return "software"
    if mode_bits == 0x40:
        return "hardware"
    if mode_bits == 0x80:
        return "mixed"
    if mode_bits == 0:
        return "unspecified"
    return f"ambiguous_0x{mode_bits:02X}"


def select_successful_device_creation(events: list[dict[str, Any]]) -> dict[str, Any] | None:
    pending: dict[str, Any] | None = None
    retry_request: dict[str, Any] | None = None
    selected: dict[str, Any] | None = None
    for event in events:
        kind = event.get("event")
        if kind == "request":
            pending = event
            retry_request = None
        elif kind == "result":
            if pending is not None and event.get("succeeded") is True:
                selected = {
                    **pending,
                    "create_hr": event.get("hr"),
                    "result_log_line": event.get("log_line"),
                    "software_vp_retry": False,
                }
                pending = None
                retry_request = None
            # Preserve a failed request until the optional retry decision/result
            # arrives. It is not a successful device creation.
        elif kind == "retry" and pending is not None:
            retry_flags = int(event.get("retry_flags", pending["behavior_flags"]))
            retry_request = {
                **pending,
                "behavior_flags": retry_flags,
                "vertex_processing_mode": decode_vertex_processing_mode(retry_flags),
                "requests_hardware_vertex_processing": bool(retry_flags & 0x40),
                "requests_software_vertex_processing": bool(retry_flags & 0x20),
                "requests_mixed_vertex_processing": bool(retry_flags & 0x80),
                "pure_device": bool(retry_flags & 0x10),
                "multithreaded": bool(retry_flags & 0x4),
                "original_behavior_flags": pending["behavior_flags"],
                "software_vp_retry": True,
                "retry_log_line": event.get("log_line"),
            }
        elif kind == "retry_result":
            if retry_request is not None and event.get("succeeded") is True:
                selected = {
                    **retry_request,
                    "create_hr": event.get("hr"),
                    "result_log_line": event.get("log_line"),
                }
            pending = None
            retry_request = None
        elif kind == "final_result":
            if event.get("succeeded") is True:
                base = retry_request or pending or selected or {}
                selected = {
                    **base,
                    **event,
                    "event": "successful_final_result",
                    "initial_behavior_flags": event.get("initial_behavior_flags"),
                    "behavior_flags": event.get("behavior_flags"),
                    "vertex_processing_mode": event.get("vertex_processing_mode"),
                    "requests_hardware_vertex_processing": bool(
                        int(event.get("behavior_flags") or 0) & 0x40
                    ),
                    "requests_software_vertex_processing": bool(
                        int(event.get("behavior_flags") or 0) & 0x20
                    ),
                    "requests_mixed_vertex_processing": bool(
                        int(event.get("behavior_flags") or 0) & 0x80
                    ),
                    "pure_device": bool(int(event.get("behavior_flags") or 0) & 0x10),
                    "multithreaded": bool(int(event.get("behavior_flags") or 0) & 0x4),
                    "software_vp_retry": event.get("software_vp_retry", False),
                    "device": event.get("device"),
                }
            pending = None
            retry_request = None
    return selected


def analyze_log(path: Path) -> dict[str, Any]:
    adapters_by_index: dict[int, dict[str, Any]] = {}
    adapter_display_modes: list[dict[str, Any]] = []
    device_type_checks: list[dict[str, Any]] = []
    device_capability_snapshots: list[dict[str, Any]] = []
    device_format_checks: list[dict[str, Any]] = []
    depth_format_checks: list[dict[str, Any]] = []
    device_create_events: list[dict[str, Any]] = []
    render_target_create_requests: list[dict[str, Any]] = []
    depth_stencil_create_requests: list[dict[str, Any]] = []
    render_target_bind_events: list[dict[str, Any]] = []
    depth_stencil_bind_events: list[dict[str, Any]] = []
    shaders_by_address: dict[tuple[str, str], dict[str, Any]] = {}
    shader_create_events: list[dict[str, Any]] = []
    fallback_by_address: dict[tuple[str, str], dict[str, Any]] = {}
    textures_by_address: dict[str, dict[str, Any]] = {}
    buffers_by_address: dict[str, dict[str, Any]] = {}
    vertex_declarations: dict[str, dict[str, Any]] = {}
    draws: list[dict[str, Any]] = []
    present_failures = 0
    reset_failures = 0
    api_failures: list[dict[str, Any]] = []
    api_first_failure: dict[str, Any] | None = None
    scene_call_events: list[dict[str, Any]] = []
    resource_transfer_events: list[dict[str, Any]] = []
    device_query_events: list[dict[str, Any]] = []
    state_readback_events: list[dict[str, Any]] = []
    malformed_shader_records = 0
    malformed_draw_records = 0

    for line_number, raw_line in enumerate(
        path.read_text(encoding="utf-8", errors="replace").splitlines(), 1
    ):
        if "D3D9_ADAPTER " in raw_line:
            fields = parse_fields(raw_line)
            adapter_index = int_field(fields, "adapter", -1)
            driver_version_parts = fields.get("driver_version", "").split(":")
            try:
                driver_version_high = int(driver_version_parts[0], 16)
                driver_version_low = int(driver_version_parts[1], 16)
            except (IndexError, ValueError):
                driver_version_high = 0
                driver_version_low = 0
            description_match = re.search(r"\bdescription=(.*?)\s+driver=", raw_line)
            driver_match = re.search(r"\bdriver=(.*?)\s*$", raw_line)
            if adapter_index >= 0:
                adapters_by_index[adapter_index] = {
                    "adapter": adapter_index,
                    "vendor_id": int_field(fields, "vendor"),
                    "device_id": int_field(fields, "device"),
                    "subsystem_id": int_field(fields, "subsys"),
                    "revision": int_field(fields, "revision"),
                    "driver_version_high": driver_version_high,
                    "driver_version_low": driver_version_low,
                    "description": description_match.group(1) if description_match else fields.get("description"),
                    "driver": driver_match.group(1) if driver_match else fields.get("driver"),
                    "log_line": line_number,
                }
            continue

        if "D3D9_GET_ADAPTER_DISPLAY_MODE " in raw_line:
            fields = parse_fields(raw_line)
            adapter_display_modes.append({
                "adapter": int_field(fields, "adapter", -1),
                "width": int_field(fields, "width", -1),
                "height": int_field(fields, "height", -1),
                "refresh_rate": int_field(fields, "refresh", -1),
                "format": int_field(fields, "format", -1),
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "D3D9_CHECK_DEVICE_TYPE " in raw_line:
            fields = parse_fields(raw_line)
            device_type_checks.append({
                "adapter": int_field(fields, "adapter", -1),
                "device_type": int_field(fields, "type", -1),
                "adapter_format": int_field(fields, "adapter_format", -1),
                "backbuffer_format": int_field(fields, "backbuffer_format", -1),
                "windowed": int_field(fields, "windowed", -1),
                "hr": fields.get("hr"),
                "supported": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        is_device_caps_native = (
            "D3D9_GET_DEVICE_CAPS_NATIVE " in raw_line
            or "DEVICE_GET_DEVICE_CAPS_NATIVE " in raw_line
        )
        is_device_caps_returned = "DEVICE_GET_DEVICE_CAPS_RETURNED " in raw_line
        is_legacy_device_caps = (
            "D3D9_GET_DEVICE_CAPS " in raw_line
            or "DEVICE_GET_DEVICE_CAPS " in raw_line
        )
        if is_device_caps_native or is_device_caps_returned or is_legacy_device_caps:
            fields = parse_fields(raw_line)
            if is_device_caps_native:
                vertex_token = fields.get("native_vs")
                pixel_token = fields.get("native_ps")
                capability_prefix = "native_"
                snapshot_stage = "native"
            elif is_device_caps_returned:
                vertex_token = fields.get("returned_vs")
                pixel_token = fields.get("returned_ps")
                capability_prefix = "returned_"
                snapshot_stage = "caller_visible"
            else:
                vertex_token = fields.get("VS")
                pixel_token = fields.get("PS")
                capability_prefix = ""
                snapshot_stage = "legacy"
            vertex_version = decode_shader_version(vertex_token, "VS")
            pixel_version = decode_shader_version(pixel_token, "PS")
            is_d3d9_interface = "D3D9_GET_DEVICE_CAPS" in raw_line
            device_capability_snapshots.append({
                "source": (
                    "d3d9_adapter_query"
                    if is_d3d9_interface else "device_query"
                ),
                "device": normalize_pointer(fields.get("device")),
                "stage": snapshot_stage,
                "adapter": int_field(fields, "adapter", -1),
                "device_type": int_field(fields, "type", -1),
                "caller_va": int_field(fields, "caller", -1),
                "caller_rva": int_field(fields, "caller_rva", -1),
                "hr": fields.get("hr"),
                "vertex_shader": vertex_version,
                "pixel_shader": pixel_version,
                "dev_caps": int_field(fields, f"{capability_prefix}devcaps", int_field(fields, "DevCaps", -1)),
                "hardware_tnl": int_field(fields, f"{capability_prefix}hw_tnl", int_field(fields, "HWTransformAndLight", -1)),
                "vertex_processing_caps": int_field(fields, "VertexProcessingCaps", -1),
                "max_simultaneous_textures": int_field(fields, "MaxSimTextures", -1),
                "max_texture_stages": int_field(fields, "MaxTextureStages", -1),
                "max_simultaneous_render_targets": int_field(fields, "MaxRTs", -1),
                "max_vertex_shader_constants": int_field(
                    fields, f"{capability_prefix}max_vs_const",
                    int_field(fields, "MaxVSConst", -1)
                ),
                "vs20_caps": int_field(
                    fields, f"{capability_prefix}vs20_caps",
                    int_field(fields, "VS20Caps", -1)
                ),
                "vs20_temps": int_field(
                    fields, f"{capability_prefix}vs20_temps",
                    int_field(fields, "VS20Temps", -1)
                ),
                "vs20_dynamic_flow_depth": int_field(
                    fields, f"{capability_prefix}vs20_dynamic",
                    int_field(fields, "VS20DynamicFlow", -1)
                ),
                "vs20_static_flow_depth": int_field(
                    fields, f"{capability_prefix}vs20_static",
                    int_field(fields, "VS20StaticFlow", -1)
                ),
                "ps20_caps": int_field(fields, f"{capability_prefix}ps20_caps", int_field(fields, "PS20Caps", -1)),
                "ps20_temps": int_field(fields, f"{capability_prefix}ps20_temps", int_field(fields, "PS20Temps", -1)),
                "ps20_instruction_slots": int_field(fields, f"{capability_prefix}ps20_slots", int_field(fields, "PS20Slots", -1)),
                "ps20_dynamic_flow_depth": int_field(fields, "PS20DynamicFlow", -1),
                "ps20_static_flow_depth": int_field(fields, "PS20StaticFlow", -1),
                "log_line": line_number,
            })
            continue

        if "D3D9_CHECK_DEVICE_FORMAT " in raw_line:
            fields = parse_fields(raw_line)
            device_format_checks.append({
                "adapter": int_field(fields, "adapter", -1),
                "device_type": int_field(fields, "type", -1),
                "adapter_format": int_field(fields, "adapter_format", -1),
                "usage": int_field(fields, "usage", -1),
                "resource_type": int_field(fields, "resource_type", -1),
                "check_format": int_field(fields, "check_format", -1),
                "hr": fields.get("hr"),
                "supported": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "D3D9_CHECK_DEPTH_MATCH " in raw_line:
            fields = parse_fields(raw_line)
            depth_format_checks.append({
                "adapter": int_field(fields, "adapter", -1),
                "device_type": int_field(fields, "type", -1),
                "adapter_format": int_field(fields, "adapter_format", -1),
                "render_target_format": int_field(fields, "render_format", -1),
                "depth_stencil_format": int_field(fields, "depth_format", -1),
                "hr": fields.get("hr"),
                "supported": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "D3D9_CREATE_DEVICE_REQUEST " in raw_line:
            fields = parse_fields(raw_line)
            device_create_events.append({
                "event": "request",
                "adapter": int_field(fields, "adapter", -1),
                "device_type": int_field(fields, "type", -1),
                "behavior_flags": int_field(fields, "flags", 0),
                "vertex_processing_mode": decode_vertex_processing_mode(int_field(fields, "flags", 0)),
                "requests_hardware_vertex_processing": bool(int_field(fields, "flags", 0) & 0x40),
                "requests_software_vertex_processing": bool(int_field(fields, "flags", 0) & 0x20),
                "requests_mixed_vertex_processing": bool(int_field(fields, "flags", 0) & 0x80),
                "pure_device": bool(int_field(fields, "flags", 0) & 0x10),
                "multithreaded": bool(int_field(fields, "flags", 0) & 0x4),
                "width": int_field(fields, "width"),
                "height": int_field(fields, "height"),
                "backbuffer_format": int_field(fields, "backbuffer_format", -1),
                "windowed": int_field(fields, "windowed", -1),
                "log_line": line_number,
            })
            continue

        if "D3D9_CREATE_DEVICE_FINAL_RESULT " in raw_line:
            fields = parse_fields(raw_line)
            actual_flags = int_field(fields, "actual_flags", -1)
            device_create_events.append({
                "event": "final_result",
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "initial_behavior_flags": int_field(fields, "initial_flags", -1),
                "behavior_flags": actual_flags,
                "vertex_processing_mode": fields.get(
                    "vertex_processing_mode",
                    decode_vertex_processing_mode(actual_flags)
                ),
                "software_vp_retry": int_field(fields, "software_vp_retry", 0) == 1,
                "device": normalize_pointer(fields.get("device")),
                "log_line": line_number,
            })
            continue

        if "D3D9_CREATE_DEVICE_SWVP_RETRY " in raw_line:
            fields = parse_fields(raw_line)
            device_create_events.append({
                "event": "retry",
                "original_hr": fields.get("original_hr"),
                "original_flags": int_field(fields, "original_flags", -1),
                "retry_flags": int_field(fields, "retry_flags", -1),
                "native_hw_tnl": int_field(fields, "native_hw_tnl", -1),
                "caps_hr": fields.get("caps_hr"),
                "log_line": line_number,
            })
            continue

        if "D3D9_CREATE_DEVICE_SWVP_RETRY_RESULT " in raw_line:
            fields = parse_fields(raw_line)
            device_create_events.append({
                "event": "retry_result",
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "D3D9_CREATE_DEVICE_RESULT " in raw_line:
            fields = parse_fields(raw_line)
            device_create_events.append({
                "event": "result",
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "CREATE_RENDER_TARGET " in raw_line:
            fields = parse_fields(raw_line)
            render_target_create_requests.append({
                "width": int_field(fields, "width"),
                "height": int_field(fields, "height"),
                "format": int_field(fields, "format", -1),
                "multisample_type": int_field(fields, "multisample", -1),
                "multisample_quality": int_field(fields, "quality", -1),
                "lockable": int_field(fields, "lockable", -1),
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "CREATE_DEPTH_STENCIL_SURFACE " in raw_line:
            fields = parse_fields(raw_line)
            depth_stencil_create_requests.append({
                "width": int_field(fields, "width"),
                "height": int_field(fields, "height"),
                "format": int_field(fields, "format", -1),
                "multisample_type": int_field(fields, "multisample", -1),
                "multisample_quality": int_field(fields, "quality", -1),
                "discard": int_field(fields, "discard", -1),
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "SET_RENDER_TARGET " in raw_line:
            fields = parse_fields(raw_line)
            render_target_bind_events.append({
                "index": int_field(fields, "index", -1),
                "object": normalize_pointer(fields.get("object")),
                "width": int_field(fields, "width"),
                "height": int_field(fields, "height"),
                "format": int_field(fields, "format", -1),
                "type": int_field(fields, "type", -1),
                "usage": int_field(fields, "usage", -1),
                "pool": int_field(fields, "pool", -1),
                "multisample_type": int_field(fields, "multisample", -1),
                "multisample_quality": int_field(fields, "quality", -1),
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "SET_DEPTH_STENCIL_SURFACE " in raw_line:
            fields = parse_fields(raw_line)
            depth_stencil_bind_events.append({
                "object": normalize_pointer(fields.get("object")),
                "width": int_field(fields, "width"),
                "height": int_field(fields, "height"),
                "format": int_field(fields, "format", -1),
                "type": int_field(fields, "type", -1),
                "usage": int_field(fields, "usage", -1),
                "pool": int_field(fields, "pool", -1),
                "multisample_type": int_field(fields, "multisample", -1),
                "multisample_quality": int_field(fields, "quality", -1),
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
            continue

        if "D3D9_SHADER_CREATE_RESULT " in raw_line:
            fields = parse_fields(raw_line)
            stage = fields.get("stage", "").upper()
            source_hash = fields.get("source_hash", "").upper()
            if stage not in {"VS", "PS"}:
                continue
            shader_create_events.append({
                "sequence": int_field(fields, "seq", -1),
                "stage": stage,
                "source_valid": int_field(fields, "source_valid", 0) == 1,
                "source_hash": source_hash or None,
                "source_version": fields.get("source_version"),
                "source_bytes": int_field(fields, "source_bytes", -1),
                "caller_va": int_field(fields, "caller", -1),
                "caller_rva": int_field(fields, "caller_rva", -1),
                "thread": int_field(fields, "thread", -1),
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "object": normalize_pointer(fields.get("object")),
                "fallback_used": int_field(fields, "fallback_used", 0) == 1,
                "log_line": line_number,
            })
            continue

        if "SHADER_OBJECT_CREATED " in raw_line:
            fields = parse_fields(raw_line)
            stage = fields.get("stage", "").upper()
            address = normalize_pointer(fields.get("object"))
            bytecode_hash = fields.get("hash", "").lower()
            profile = fields.get("profile", "unknown")
            if stage not in {"VS", "PS"} or address is None or not bytecode_hash:
                malformed_shader_records += 1
                continue
            try:
                byte_count = int(fields.get("bytes", "0"), 0)
            except ValueError:
                byte_count = 0
            shader = {
                "stage": stage,
                "object": address,
                "profile": profile.lower(),
                "bytes": byte_count,
                "hash": bytecode_hash,
                "hr": fields.get("hr", "unknown").lower(),
                "log_line": line_number,
            }
            # A later object creation at a reused address supersedes the
            # previous lifetime in this chronological log. It also clears
            # any fallback lineage from the previous object at that address.
            shaders_by_address[(stage, address)] = shader
            fallback_by_address.pop((stage, address), None)
            continue

        if "TEXTURE_OBJECT_CREATED " in raw_line:
            fields = parse_fields(raw_line)
            address = normalize_pointer(fields.get("object"))
            if address is None:
                continue
            descriptor: dict[str, Any] = {
                "type": fields.get("type", "unknown"),
                "object": address,
                "width": int_field(fields, "width", int_field(fields, "edge", 0)),
                "height": int_field(fields, "height", int_field(fields, "edge", 0)),
                "depth": int_field(fields, "depth", 1),
                "levels": int_field(fields, "levels"),
                "usage": fields.get("usage", "0"),
                "format": int_field(fields, "format"),
                "pool": int_field(fields, "pool"),
                "hr": fields.get("hr", "unknown").lower(),
                "log_line": line_number,
            }
            textures_by_address[address] = descriptor
            continue

        if "BUFFER_OBJECT_CREATED " in raw_line:
            fields = parse_fields(raw_line)
            address = normalize_pointer(fields.get("object"))
            if address is not None:
                buffer_type = fields.get("type", "unknown").upper()
                buffers_by_address[address] = {
                    "object": address,
                    "type": buffer_type,
                    "length_bytes": int_field(fields, "length"),
                    "usage": fields.get("usage", "0"),
                    "fvf": int_field(fields, "fvf"),
                    "format": int_field(fields, "format"),
                    "pool": int_field(fields, "pool"),
                    "log_line": line_number,
                }
            continue

        if "VERTEX_DECL_OBJECT_CREATED " in raw_line:
            fields = parse_fields(raw_line)
            address = normalize_pointer(fields.get("object"))
            if address is not None:
                vertex_declarations[address] = {
                    "object": address,
                    "elements": [],
                    "log_line": line_number,
                }
            continue

        if "VERTEX_DECL_ELEMENT " in raw_line:
            fields = parse_fields(raw_line)
            address = normalize_pointer(fields.get("object"))
            declaration = vertex_declarations.get(address) if address else None
            if declaration is not None:
                declaration["elements"].append({
                    "index": int_field(fields, "index"),
                    "stream": int_field(fields, "stream"),
                    "offset": int_field(fields, "offset"),
                    "type": int_field(fields, "type"),
                    "method": int_field(fields, "method"),
                    "usage": int_field(fields, "usage"),
                    "usage_index": int_field(fields, "usage_index"),
                })
            continue

        if "VERTEX_DECL_ELEMENTS_UNREADABLE " in raw_line:
            fields = parse_fields(raw_line)
            address = normalize_pointer(fields.get("object"))
            declaration = vertex_declarations.get(address) if address else None
            if declaration is not None:
                declaration["unreadable"] = True
            continue

        is_vertex_fallback_map = "VERTEX_SHADER_FALLBACK_OBJECT_MAP " in raw_line
        is_pixel_fallback_map = "SHADER_FALLBACK_OBJECT_MAP " in raw_line
        if is_vertex_fallback_map or is_pixel_fallback_map:
            fields = parse_fields(raw_line)
            stage = "VS" if is_vertex_fallback_map else "PS"
            address = normalize_pointer(fields.get("object"))
            source_hash = fields.get("source_hash", "").lower()
            target_hash = fields.get("target_hash", "").lower()
            if address is None or not source_hash or not target_hash:
                continue
            fallback_by_address[(stage, address)] = {
                "stage": stage,
                "source_hash": source_hash,
                "target_hash": target_hash,
                "target_profile": fields.get("target_profile", "unknown").lower(),
                "log_line": line_number,
            }
            continue

        if "DRAW_CALL " in raw_line:
            fields = parse_fields(raw_line)
            try:
                sequence = int(fields["seq"], 0)
                frame = int(fields.get("frame", "0"), 0)
                primitive_type = int(fields["primitive"], 0)
                primitive_count = int(fields["primitives"], 0)
                result_hr = int(fields["hr"], 0)
            except (KeyError, ValueError):
                malformed_draw_records += 1
                continue

            vs_pointer = normalize_pointer(fields.get("bound_vs"))
            ps_pointer = normalize_pointer(fields.get("bound_ps"))
            declaration_pointer = normalize_pointer(fields.get("vertex_decl"))
            index_buffer_pointer = normalize_pointer(fields.get("index_buffer"))
            stream_bindings = []
            for binding in fields.get("streams", "").split(";"):
                if not binding:
                    continue
                parts = binding.split(":")
                if len(parts) != 5:
                    continue
                try:
                    stream_bindings.append({
                        "stream": int(parts[0], 0),
                        "buffer": normalize_pointer(parts[1]),
                        "offset": int(parts[2], 0),
                        "stride": int(parts[3], 0),
                        "frequency": int(parts[4], 0),
                    })
                except ValueError:
                    continue
            declaration = (
                vertex_declarations.get(declaration_pointer)
                if declaration_pointer else None
            )
            vs = shaders_by_address.get(("VS", vs_pointer)) if vs_pointer else None
            ps = shaders_by_address.get(("PS", ps_pointer)) if ps_pointer else None
            vs_fallback = fallback_by_address.get(("VS", vs_pointer)) if vs_pointer else None
            ps_fallback = fallback_by_address.get(("PS", ps_pointer)) if ps_pointer else None
            render_targets = parse_render_target_bindings(
                fields.get("render_targets", "")
            )
            depth_stencil_target = parse_depth_stencil_target(
                fields.get("depth_target", "")
            )
            viewport = parse_viewport_snapshot(fields.get("viewport", ""))
            texture_bindings = []
            for binding in fields.get("textures", "").split(";"):
                if not binding or ":" not in binding:
                    continue
                stage_text, address_text = binding.split(":", 1)
                try:
                    stage = int(stage_text, 0)
                except ValueError:
                    continue
                address = normalize_pointer(address_text)
                texture_bindings.append({
                    "stage": stage,
                    "object": address,
                    "descriptor": textures_by_address.get(address) if address else None,
                })
            draws.append({
                "seq": sequence,
                "frame": frame,
                "kind": fields.get("kind", "unknown"),
                "device": normalize_pointer(fields.get("device")) or "unknown",
                "primitive_type": primitive_type,
                "primitive_name": PRIMITIVE_NAMES.get(
                    primitive_type, f"UNKNOWN_{primitive_type}"
                ),
                "primitive_count": primitive_count,
                "start_vertex": int_field(fields, "start_vertex"),
                "base_vertex": int_field(fields, "base_vertex"),
                "min_vertex": int_field(fields, "min_vertex"),
                "num_vertices": int_field(fields, "num_vertices"),
                "start_index": int_field(fields, "start_index"),
                "bound_vs_object": vs_pointer,
                "bound_ps_object": ps_pointer,
                "vertex_shader": vs,
                "pixel_shader": ps,
                "vertex_shader_fallback": vs_fallback,
                "pixel_shader_fallback": ps_fallback,
                "vertex_shader_source_hash": vs_fallback["source_hash"] if vs_fallback else None,
                "pixel_shader_source_hash": ps_fallback["source_hash"] if ps_fallback else None,
                "vertex_declaration_object": declaration_pointer,
                "vertex_declaration": declaration,
                "fvf": int_field(fields, "fvf"),
                "index_buffer_object": index_buffer_pointer,
                "index_buffer": buffers_by_address.get(index_buffer_pointer) if index_buffer_pointer else None,
                "stream_bindings": [
                    {
                        **stream,
                        "buffer_descriptor": (
                            buffers_by_address.get(stream["buffer"])
                            if stream["buffer"] else None
                        ),
                    }
                    for stream in stream_bindings
                ],
                "texture_bindings": texture_bindings,
                "render_targets": render_targets,
                "depth_stencil_target": depth_stencil_target,
                "viewport": viewport,
                "sampler_state_hash": fields.get("sampler_hash", "").lower() or None,
                "sampler_state_count": int_field(fields, "sampler_count"),
                "render_state_hash": fields.get("render_state_hash", "").lower() or None,
                "render_state_count": int_field(fields, "render_state_count"),
                "texture_stage_state_hash": fields.get("texture_stage_hash", "").lower() or None,
                "texture_stage_state_count": int_field(fields, "texture_stage_count"),
                "vertex_shader_key": shader_key(vs, vs_pointer),
                "pixel_shader_key": shader_key(ps, ps_pointer),
                "hr": f"0x{result_hr & 0xFFFFFFFF:08X}",
                "succeeded": (result_hr & 0x80000000) == 0,
                "log_line": line_number,
            })
            continue

        if "D3D9_API_FAILURE " in raw_line:
            fields = parse_fields(raw_line)
            try:
                hr_value = int(fields.get("hr", ""), 0)
            except ValueError:
                hr_value = -1
            failure = {
                "failure_index": int_field(fields, "failure_index", -1),
                "api": fields.get("api", "unknown"),
                "caller": fields.get("caller"),
                "caller_va": int_field(fields, "caller", -1),
                "caller_rva": int_field(fields, "caller_rva", -1),
                "thread": int_field(fields, "thread", -1),
                "qpc_ticks": int_field(fields, "qpc_ticks", -1),
                "hr": fields.get("hr"),
                "succeeded": (hr_value & 0x80000000) == 0 if hr_value >= 0 else None,
                "first": fields.get("first") == "1",
                "log_line": line_number,
            }
            api_failures.append(failure)
            if failure["first"]:
                api_first_failure = failure
        elif "D3D9_API_FIRST_FAILURE " in raw_line:
            fields = parse_fields(raw_line)
            marker = {
                "api": fields.get("api", "unknown"),
                "caller": fields.get("caller"),
                "caller_va": int_field(fields, "caller", -1),
                "caller_rva": int_field(fields, "caller_rva", -1),
                "thread": int_field(fields, "thread", -1),
                "qpc_ticks": int_field(fields, "qpc_ticks", -1),
                "hr": fields.get("hr"),
                "first_marker_log_line": line_number,
            }
            if api_first_failure is None:
                api_first_failure = marker
            else:
                api_first_failure["first_marker_log_line"] = line_number
        elif "D3D9_STATE_READBACK " in raw_line:
            fields = parse_fields(raw_line)
            state_readback_events.append({
                "sequence": int_field(fields, "seq", -1),
                "api": fields.get("api", "unknown"),
                "caller": fields.get("caller"),
                "caller_va": int_field(fields, "caller", -1),
                "caller_rva": int_field(fields, "caller_rva", -1),
                "thread": int_field(fields, "thread", -1),
                "arguments": {
                    key: value for key, value in fields.items()
                    if key not in {"seq", "api", "caller", "caller_rva", "thread", "hr"}
                },
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
        elif "D3D9_SCENE_CALL_ENTER " in raw_line or "D3D9_SCENE_CALL_RETURN " in raw_line:
            fields = parse_fields(raw_line)
            scene_call_events.append({
                "event": "enter" if "D3D9_SCENE_CALL_ENTER " in raw_line else "return",
                "sequence": int_field(fields, "seq", -1),
                "api": fields.get("api", "unknown"),
                "caller": fields.get("caller"),
                "caller_va": int_field(fields, "caller", -1),
                "caller_rva": int_field(fields, "caller_rva", -1),
                "thread": int_field(fields, "thread", -1),
                "rect_count": int_field(fields, "rect_count", -1),
                "flags": fields.get("flags"),
                "color": fields.get("color"),
                "z": fields.get("z"),
                "stencil": int_field(fields, "stencil", -1),
                "hr": fields.get("hr"),
                "log_line": line_number,
            })
        elif "D3D9_RESOURCE_TRANSFER " in raw_line:
            fields = parse_fields(raw_line)
            resource_transfer_events.append({
                "sequence": int_field(fields, "seq", -1),
                "api": fields.get("api", "unknown"),
                "arguments": {
                    key: value for key, value in fields.items()
                    if key not in {"seq", "api", "hr"}
                },
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
        elif "D3D9_DEVICE_QUERY " in raw_line:
            fields = parse_fields(raw_line)
            device_query_events.append({
                "sequence": int_field(fields, "seq", -1),
                "api": fields.get("api", "unknown"),
                "arguments": {
                    key: value for key, value in fields.items()
                    if key not in {"seq", "api", "hr"}
                },
                "hr": fields.get("hr"),
                "succeeded": hresult_succeeded(fields.get("hr")),
                "log_line": line_number,
            })
        elif "DEVICE_PRESENT_FAILED " in raw_line:
            present_failures += 1
        elif "DEVICE_RESET_RESULT " in raw_line:
            fields = parse_fields(raw_line)
            try:
                reset_hr = int(fields.get("hr", "0"), 0)
            except ValueError:
                reset_hr = 0
            if reset_hr & 0x80000000:
                reset_failures += 1

    shader_usage: dict[str, dict[str, Any]] = {}
    pair_usage: dict[str, dict[str, Any]] = {}
    frame_counts: Counter[int] = Counter()
    kind_counts: Counter[str] = Counter()
    primitive_counts: Counter[str] = Counter()
    failed_draws = 0
    unresolved_shader_references = 0
    fallback_usage: dict[tuple[str, str], dict[str, Any]] = {}
    vertex_fallback_usage: dict[tuple[str, str], dict[str, Any]] = {}
    texture_usage: dict[str, dict[str, Any]] = {}
    render_target_usage: dict[str, dict[str, Any]] = {}
    depth_stencil_usage: dict[str, dict[str, Any]] = {}
    vertex_input_usage: dict[str, dict[str, Any]] = {}

    for draw in draws:
        frame_counts[draw["frame"]] += 1
        kind_counts[draw["kind"]] += 1
        primitive_counts[draw["primitive_name"]] += draw["primitive_count"]
        if not draw["succeeded"]:
            failed_draws += 1

        for stage, pointer_field, shader_field, key_field in (
            ("VS", "bound_vs_object", "vertex_shader", "vertex_shader_key"),
            ("PS", "bound_ps_object", "pixel_shader", "pixel_shader_key"),
        ):
            pointer = draw[pointer_field]
            shader = draw[shader_field]
            key = draw[key_field]
            if pointer is not None and shader is None:
                unresolved_shader_references += 1
            usage = shader_usage.setdefault(key, {
                "stage": stage if key not in {
                    "unmapped", "fixed-function/null"
                } else key,
                "draw_calls": 0,
                "primitive_submissions": 0,
                "object_addresses": set(),
                "profiles": set(),
            })
            usage["draw_calls"] += 1
            usage["primitive_submissions"] += draw["primitive_count"]
            if pointer is not None:
                usage["object_addresses"].add(pointer)
            if shader is not None:
                usage["profiles"].add(shader["profile"])

        pair_key = f"VS[{draw['vertex_shader_key']}] + PS[{draw['pixel_shader_key']}]"
        pair = pair_usage.setdefault(pair_key, {
            "draw_calls": 0,
            "primitive_submissions": 0,
            "kinds": Counter(),
            "primitive_types": Counter(),
            "frames": set(),
            "vertex_shader_hash": (
                draw["vertex_shader"]["hash"] if draw["vertex_shader"] else None
            ),
            "pixel_shader_hash": (
                draw["pixel_shader"]["hash"] if draw["pixel_shader"] else None
            ),
        })
        pair["draw_calls"] += 1
        pair["primitive_submissions"] += draw["primitive_count"]
        pair["kinds"][draw["kind"]] += 1
        pair["primitive_types"][draw["primitive_name"]] += draw["primitive_count"]
        pair["frames"].add(draw["frame"])

        input_key = (
            f"DECL:{draw['vertex_declaration_object']}"
            if draw["vertex_declaration_object"] else
            f"FVF:0x{draw['fvf']:08X}"
        )
        input_item = vertex_input_usage.setdefault(input_key, {
            "input_layout": input_key,
            "vertex_declaration": draw["vertex_declaration"],
            "fvf": draw["fvf"],
            "draw_calls": 0,
            "primitive_submissions": 0,
            "index_buffers": set(),
            "streams": set(),
        })
        input_item["draw_calls"] += 1
        input_item["primitive_submissions"] += draw["primitive_count"]
        if draw["index_buffer_object"]:
            input_item["index_buffers"].add(draw["index_buffer_object"])
        for stream in draw["stream_bindings"]:
            input_item["streams"].add((
                stream["stream"], stream["offset"], stream["stride"], stream["frequency"]
            ))

        for binding in draw["texture_bindings"]:
            address = binding["object"]
            if address is None:
                continue
            texture = binding["descriptor"]
            item = texture_usage.setdefault(address, {
                "object": address,
                "descriptor": texture,
                "draw_calls": 0,
                "stages": set(),
                "shader_pairs": set(),
            })
            item["draw_calls"] += 1
            item["stages"].add(binding["stage"])
            item["shader_pairs"].add(pair_key)

        for target in draw["render_targets"]:
            target_key = (
                f"RT{target['index']}:{target['object'] or 'null'}:"
                f"{target['width']}x{target['height']}:fmt{target['format']}"
            )
            item = render_target_usage.setdefault(target_key, {
                "target_key": target_key,
                **target,
                "draw_calls": 0,
                "primitive_submissions": 0,
                "frames": set(),
                "shader_pairs": set(),
            })
            item["draw_calls"] += 1
            item["primitive_submissions"] += draw["primitive_count"]
            item["frames"].add(draw["frame"])
            item["shader_pairs"].add(pair_key)

        depth_target = draw["depth_stencil_target"]
        if depth_target is not None:
            depth_key = (
                f"{depth_target['object'] or 'null'}:"
                f"{depth_target['width']}x{depth_target['height']}:"
                f"fmt{depth_target['format']}"
            )
            item = depth_stencil_usage.setdefault(depth_key, {
                "target_key": depth_key,
                **depth_target,
                "draw_calls": 0,
                "primitive_submissions": 0,
                "frames": set(),
                "shader_pairs": set(),
            })
            item["draw_calls"] += 1
            item["primitive_submissions"] += draw["primitive_count"]
            item["frames"].add(draw["frame"])
            item["shader_pairs"].add(pair_key)

        fallback = draw["pixel_shader_fallback"]
        if fallback:
            fallback_key = (
                fallback["source_hash"], fallback["target_hash"]
            )
            item = fallback_usage.setdefault(fallback_key, {
                "source_shader_hash": fallback["source_hash"],
                "replacement_shader_hash": fallback["target_hash"],
                "replacement_profile": fallback["target_profile"],
                "draw_calls": 0,
                "successful_draw_calls": 0,
                "failed_draw_calls": 0,
                "primitive_submissions": 0,
                "successful_primitive_submissions": 0,
                "frames": set(),
            })
            item["draw_calls"] += 1
            item["primitive_submissions"] += draw["primitive_count"]
            if draw["succeeded"]:
                item["successful_draw_calls"] += 1
                item["successful_primitive_submissions"] += draw["primitive_count"]
            else:
                item["failed_draw_calls"] += 1
            item["frames"].add(draw["frame"])

        vertex_fallback = draw["vertex_shader_fallback"]
        if vertex_fallback:
            fallback_key = (
                vertex_fallback["source_hash"], vertex_fallback["target_hash"]
            )
            item = vertex_fallback_usage.setdefault(fallback_key, {
                "source_shader_hash": vertex_fallback["source_hash"],
                "replacement_shader_hash": vertex_fallback["target_hash"],
                "replacement_profile": vertex_fallback["target_profile"],
                "draw_calls": 0,
                "successful_draw_calls": 0,
                "failed_draw_calls": 0,
                "primitive_submissions": 0,
                "successful_primitive_submissions": 0,
                "frames": set(),
            })
            item["draw_calls"] += 1
            item["primitive_submissions"] += draw["primitive_count"]
            if draw["succeeded"]:
                item["successful_draw_calls"] += 1
                item["successful_primitive_submissions"] += draw["primitive_count"]
            else:
                item["failed_draw_calls"] += 1
            item["frames"].add(draw["frame"])

    normalized_shader_usage = []
    for key, item in shader_usage.items():
        normalized_shader_usage.append({
            "shader_key": key,
            "stage": item["stage"],
            "draw_calls": item["draw_calls"],
            "primitive_submissions": item["primitive_submissions"],
            "object_addresses": sorted(item["object_addresses"]),
            "profiles": sorted(item["profiles"]),
        })
    normalized_shader_usage.sort(
        key=lambda x: (-x["draw_calls"], x["shader_key"])
    )

    normalized_pair_usage = []
    for key, item in pair_usage.items():
        normalized_pair_usage.append({
            "shader_pair": key,
            "vertex_shader_hash": item["vertex_shader_hash"],
            "pixel_shader_hash": item["pixel_shader_hash"],
            "draw_calls": item["draw_calls"],
            "primitive_submissions": item["primitive_submissions"],
            "draw_kinds": dict(sorted(item["kinds"].items())),
            "primitive_types": dict(sorted(item["primitive_types"].items())),
            "frames": sorted(item["frames"]),
        })
    normalized_pair_usage.sort(
        key=lambda x: (-x["draw_calls"], x["shader_pair"])
    )

    normalized_fallback_usage = [
        {
            **item,
            "frames": sorted(item["frames"]),
        }
        for item in fallback_usage.values()
    ]
    normalized_fallback_usage.sort(
        key=lambda x: (-x["draw_calls"], x["source_shader_hash"])
    )

    normalized_vertex_fallback_usage = [
        {
            **item,
            "frames": sorted(item["frames"]),
        }
        for item in vertex_fallback_usage.values()
    ]
    normalized_vertex_fallback_usage.sort(
        key=lambda x: (-x["draw_calls"], x["source_shader_hash"])
    )

    normalized_texture_usage = [
        {
            **item,
            "stages": sorted(item["stages"]),
            "shader_pairs": sorted(item["shader_pairs"]),
        }
        for item in texture_usage.values()
    ]
    normalized_texture_usage.sort(
        key=lambda x: (-x["draw_calls"], x["object"])
    )

    normalized_render_target_usage = [
        {
            **item,
            "frames": sorted(item["frames"]),
            "shader_pairs": sorted(item["shader_pairs"]),
        }
        for item in render_target_usage.values()
    ]
    normalized_render_target_usage.sort(
        key=lambda x: (-x["draw_calls"], x["target_key"])
    )

    normalized_depth_stencil_usage = [
        {
            **item,
            "frames": sorted(item["frames"]),
            "shader_pairs": sorted(item["shader_pairs"]),
        }
        for item in depth_stencil_usage.values()
    ]
    normalized_depth_stencil_usage.sort(
        key=lambda x: (-x["draw_calls"], x["target_key"])
    )

    normalized_vertex_input_usage = [
        {
            **item,
            "index_buffers": sorted(item["index_buffers"]),
            "streams": [
                {
                    "stream": stream[0],
                    "offset": stream[1],
                    "stride": stream[2],
                    "frequency": stream[3],
                }
                for stream in sorted(item["streams"])
            ],
        }
        for item in vertex_input_usage.values()
    ]
    normalized_vertex_input_usage.sort(
        key=lambda x: (-x["draw_calls"], x["input_layout"])
    )

    # Concurrent device calls can write their log lines in a different order
    # from the atomic failure-index assignment. The index, not file order or
    # QPC timestamp, defines the failure sequence.
    api_failures.sort(key=lambda item: item["failure_index"])
    successful_device_creation = select_successful_device_creation(device_create_events)

    return {
        "schema_version": 1,
        "input_file": str(path),
        "shader_objects_observed": len(shaders_by_address),
        "shader_create_event_count": len(shader_create_events),
        "shader_create_failure_count": sum(
            1 for item in shader_create_events if item["succeeded"] is False
        ),
        "shader_create_events": shader_create_events,
        "draw_calls_observed": len(draws),
        "successful_draw_calls": len(draws) - failed_draws,
        "failed_draw_calls": failed_draws,
        "present_failures": present_failures,
        "reset_failures": reset_failures,
        "d3d9_api_failure_count": len(api_failures),
        "d3d9_api_first_failure": api_first_failure,
        "d3d9_api_failures": api_failures,
        "d3d9_scene_call_events": scene_call_events,
        "d3d9_resource_transfer_events": resource_transfer_events,
        "d3d9_device_query_events": device_query_events,
        "d3d9_state_readback_events": state_readback_events,
        "unresolved_shader_references": unresolved_shader_references,
        "malformed_shader_records": malformed_shader_records,
        "malformed_draw_records": malformed_draw_records,
        "adapter_identifiers": [
            adapters_by_index[index] for index in sorted(adapters_by_index)
        ],
        "adapter_display_modes": adapter_display_modes,
        "device_type_checks": device_type_checks,
        "device_capability_snapshots": device_capability_snapshots,
        "device_format_checks": {
            "count": len(device_format_checks),
            "supported_count": sum(1 for item in device_format_checks if item["supported"] is True),
            "unsupported_count": sum(1 for item in device_format_checks if item["supported"] is False),
            "checks": device_format_checks,
        },
        "depth_stencil_format_checks": {
            "count": len(depth_format_checks),
            "supported_count": sum(1 for item in depth_format_checks if item["supported"] is True),
            "unsupported_count": sum(1 for item in depth_format_checks if item["supported"] is False),
            "checks": depth_format_checks,
        },
        "device_create_events": device_create_events,
        "successful_device_creation": successful_device_creation,
        "render_target_create_requests": render_target_create_requests,
        "depth_stencil_create_requests": depth_stencil_create_requests,
        "render_target_bind_events": render_target_bind_events,
        "depth_stencil_bind_events": depth_stencil_bind_events,
        "frames_observed": len(frame_counts),
        "draw_calls_by_frame": {
            str(frame): count for frame, count in sorted(frame_counts.items())
        },
        "draw_calls_by_kind": dict(sorted(kind_counts.items())),
        "primitive_submissions_by_type": dict(sorted(primitive_counts.items())),
        "shader_usage": normalized_shader_usage,
        "shader_pair_usage": normalized_pair_usage,
        "shader_fallback_usage": normalized_fallback_usage,
        "vertex_shader_fallback_usage": normalized_vertex_fallback_usage,
        "texture_object_usage": normalized_texture_usage,
        "texture_objects_observed": len(textures_by_address),
        "render_target_usage": normalized_render_target_usage,
        "render_target_objects_observed": len({
            item["object"]
            for item in normalized_render_target_usage
            if item["object"] is not None
        }),
        "depth_stencil_target_usage": normalized_depth_stencil_usage,
        "depth_stencil_objects_observed": len({
            item["object"]
            for item in normalized_depth_stencil_usage
            if item["object"] is not None
        }),
        "vertex_declarations_observed": len(vertex_declarations),
        "vertex_input_usage": normalized_vertex_input_usage,
        "buffer_objects_observed": len(buffers_by_address),
        "buffer_object_usage": sorted(
            list(buffers_by_address.values()),
            key=lambda item: (item["type"], item["object"]),
        ),
        "draw_calls": draws,
        "scope_note": (
            "Counts are log-observed D3D9 submissions, not GPU time, "
            "rasterized triangles, frame pacing, or FPS. Shader-object "
            "correlation is scoped to this process log and object addresses."
        ),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log_file", type=Path, help="IVLegacy.log from one game process")
    parser.add_argument("--json", type=Path, help="Optional path for JSON report")
    args = parser.parse_args()

    if not args.log_file.is_file():
        print(f"ERROR: log file not found: {args.log_file}", file=sys.stderr)
        return 2

    report = analyze_log(args.log_file)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(
            json.dumps(report, indent=2, sort_keys=True) + "\n",
            encoding="utf-8",
        )

    print(
        f"Draw calls: {report['draw_calls_observed']} "
        f"(successful={report['successful_draw_calls']}, failed={report['failed_draw_calls']})"
    )
    print(
        f"Shader objects: {report['shader_objects_observed']}; "
        f"unresolved shader references: {report['unresolved_shader_references']}"
    )
    print(
        f"Shader creates: {report['shader_create_event_count']} "
        f"(failed={report['shader_create_failure_count']})"
    )
    print("Top shader pairs:")
    for item in report["shader_pair_usage"][:10]:
        print(
            f"  {item['draw_calls']:6d} draws / {item['primitive_submissions']:8d} "
            f"primitive submissions — {item['shader_pair']}"
        )
    print(
        "NOTE: submissions are not GPU time, rasterized triangles or FPS."
    )
    if args.json:
        print(f"JSON report: {args.json}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
