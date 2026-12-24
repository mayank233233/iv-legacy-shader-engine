#!/usr/bin/env python3
"""Validate and summarize IV Legacy D3D9 float shader-constant sidecars.

Binary format v2 adds the currently bound shader-object address after the frame index.
Version-1 records without that field remain supported.

Common header:
  4s magic 'IVCF'
  H  version (1 or 2)
  H  stage (0=VS, 1=PS)
  I  Present-frame index
  [v2 only] I bound shader-object address (0 means no shader bound)
  I  capture sequence
  I  first float-constant register
  I  vector-register count
  I  data byte count
  followed by vector_count * 4 little-endian IEEE-754 float32 values.
"""
from __future__ import annotations

import argparse
import json
import math
import re
import struct
import sys
from pathlib import Path
from typing import Any

HEADER_V1 = struct.Struct("<4sHHIIIII")
HEADER_V2 = struct.Struct("<4sHHIIIIII")
MAGIC_TO_KIND = {b"IVCF": "float", b"IVCI": "int", b"IVCB": "bool"}
VERSION = 2
STAGES = {0: "VS", 1: "PS"}
MAX_VECTOR_COUNT = 256
MAX_FILES = 8192


class ConstantCaptureError(ValueError):
    """Raised for malformed or unsupported constant sidecar records."""


def _json_float(value: float) -> float | str:
    if math.isnan(value):
        return "NaN"
    if math.isinf(value):
        return "Infinity" if value > 0 else "-Infinity"
    return value


def parse_capture(path: Path) -> dict[str, Any]:
    data = path.read_bytes()
    if len(data) < 8:
        raise ConstantCaptureError("truncated header")

    magic, version, stage_code = struct.unpack_from("<4sHH", data, 0)
    data_kind = MAGIC_TO_KIND.get(magic)
    if data_kind is None:
        raise ConstantCaptureError(f"bad or unsupported magic {magic!r}")

    if version == 1:
        if magic != b"IVCF":
            raise ConstantCaptureError("version-1 records support float constants only")
        if len(data) < HEADER_V1.size:
            raise ConstantCaptureError("truncated version-1 header")
        (_magic, _version, _stage, frame, sequence, start, count, data_bytes) = (
            HEADER_V1.unpack_from(data, 0)
        )
        shader_object = None
        header_size = HEADER_V1.size
    elif version == 2:
        if len(data) < HEADER_V2.size:
            raise ConstantCaptureError("truncated version-2 header")
        (_magic, _version, _stage, frame, shader_object, sequence,
         start, count, data_bytes) = HEADER_V2.unpack_from(data, 0)
        header_size = HEADER_V2.size
        if shader_object == 0:
            shader_object = None
    else:
        raise ConstantCaptureError(f"unsupported version {version}")

    if stage_code not in STAGES:
        raise ConstantCaptureError(f"invalid shader stage {stage_code}")
    limit = MAX_VECTOR_COUNT if data_kind in {"float", "int"} else 16
    if count < 1 or count > limit:
        raise ConstantCaptureError(f"{data_kind} count outside 1..{limit}")
    if start > 255 or start + count > 256:
        raise ConstantCaptureError("constant register range exceeds c255")
    if data_kind in {"int", "bool"} and (start > 15 or start + count > 16):
        raise ConstantCaptureError(f"{data_kind} register range exceeds the D3D9 0..15 bank")
    bytes_per_register = 4 if data_kind == "bool" else 16
    expected_data_bytes = count * bytes_per_register
    if data_bytes != expected_data_bytes:
        raise ConstantCaptureError(
            f"data byte count {data_bytes} does not match expected {expected_data_bytes}"
        )
    expected_file_bytes = header_size + expected_data_bytes
    if len(data) != expected_file_bytes:
        raise ConstantCaptureError(
            f"file length {len(data)} does not match expected {expected_file_bytes}"
        )

    if data_kind == "float":
        values = struct.unpack_from(f"<{count * 4}f", data, header_size)
        registers = [
            {"register": start + index,
             "xyzw": [_json_float(values[index * 4 + offset]) for offset in range(4)]}
            for index in range(count)
        ]
    elif data_kind == "int":
        values = struct.unpack_from(f"<{count * 4}i", data, header_size)
        registers = [
            {"register": start + index,
             "xyzw": [values[index * 4 + offset] for offset in range(4)]}
            for index in range(count)
        ]
    else:
        values = struct.unpack_from(f"<{count}I", data, header_size)
        registers = [
            {"register": start + index,
             "raw_value": value,
             "enabled": value != 0}
            for index, value in enumerate(values)
        ]

    return {
        "file": path.name,
        "version": version,
        "stage": STAGES[stage_code],
        "data_kind": data_kind,
        "frame_index": frame,
        "shader_object": f"{shader_object:08X}" if shader_object is not None else None,
        "sequence": sequence,
        "start_register": start,
        "vector_count": count,
        "data_byte_count": data_bytes,
        "registers": registers,
    }

def parse_shader_log(path: Path | None) -> dict[tuple[str, str], dict[str, Any]]:
    if path is None:
        return {}
    records: dict[tuple[str, str], dict[str, Any]] = {}
    fallback_map: dict[tuple[str, str], dict[str, str]] = {}
    token = re.compile(r"([A-Za-z][A-Za-z0-9_]*)=([^\s]+)")
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        fields = {key: value.strip(",;") for key, value in token.findall(line)}
        if "SHADER_OBJECT_CREATED " in line:
            stage = fields.get("stage", "").upper()
            address = fields.get("object", "").lower().removeprefix("0x").lstrip("0") or "0"
            bytecode_hash = fields.get("hash", "").lower()
            if stage in {"VS", "PS"} and address and bytecode_hash:
                records[(stage, address)] = {
                    "profile": fields.get("profile", "unknown").lower(),
                    "bytecode_hash": bytecode_hash,
                    "byte_count": int(fields.get("bytes", "0"), 0),
                }
                fallback_map.pop((stage, address), None)
        elif ("SHADER_FALLBACK_OBJECT_MAP " in line or
              "VERTEX_SHADER_FALLBACK_OBJECT_MAP " in line):
            stage = "VS" if "VERTEX_SHADER_FALLBACK_OBJECT_MAP " in line else "PS"
            address = fields.get("object", "").lower().removeprefix("0x").lstrip("0") or "0"
            source_hash = fields.get("source_hash", "").lower()
            target_hash = fields.get("target_hash", "").lower()
            if address and source_hash and target_hash:
                fallback_map[(stage, address)] = {
                    "source_hash": source_hash,
                    "target_hash": target_hash,
                }
    for (stage, address), mapping in fallback_map.items():
        shader_record = records.get((stage, address))
        if shader_record and shader_record["bytecode_hash"] == mapping["target_hash"]:
            shader_record["source_shader_hash"] = mapping["source_hash"]
    return records


def summarize_high_vertex_constants(records: list[dict[str, Any]]) -> list[dict[str, Any]]:
    """Group captured VS float constants c208-c211 by frame and shader object."""
    grouped: dict[tuple[int, str | None, str | None, str | None], dict[str, Any]] = {}
    for record in records:
        if record.get("stage") != "VS" or record.get("data_kind") != "float":
            continue
        target_registers = [
            item for item in record.get("registers", [])
            if 208 <= int(item["register"]) <= 211
        ]
        if not target_registers:
            continue
        key = (
            int(record["frame_index"]),
            record.get("shader_object"),
            record.get("shader_bytecode_hash"),
            record.get("source_shader_hash"),
        )
        window = grouped.setdefault(key, {
            "frame_index": key[0],
            "shader_object": key[1],
            "shader_bytecode_hash": key[2],
            "source_shader_hash": key[3],
            "register_values": {},
            "capture_sequences": [],
        })
        for item in target_registers:
            window["register_values"][str(item["register"])] = item["xyzw"]
        window["capture_sequences"].append(int(record["sequence"]))

    output = []
    for window in grouped.values():
        captured = sorted(int(register) for register in window["register_values"])
        output.append({
            **window,
            "register_values": {
                key: window["register_values"][key]
                for key in sorted(window["register_values"], key=int)
            },
            "registers_captured": captured,
            "missing_registers": [register for register in range(208, 212) if register not in captured],
            "complete_c208_c211_window": captured == [208, 209, 210, 211],
            "capture_sequences": sorted(set(window["capture_sequences"])),
        })
    output.sort(key=lambda item: (
        item["frame_index"],
        item["shader_object"] or "",
        item["shader_bytecode_hash"] or "",
    ))
    return output


def parse_constant_capture_status(path: Path | None) -> dict[str, Any]:
    status: dict[str, Any] = {
        "enabled": False,
        "max_records_per_stage": None,
        "limit_reached_by_stage": {"VS": False, "PS": False},
        "limit_events": [],
    }
    if path is None:
        return status
    token = re.compile(r"([A-Za-z][A-Za-z0-9_]*)=([^ ]+)")
    for line_number, line in enumerate(
        path.read_text(encoding="utf-8", errors="replace").splitlines(), start=1
    ):
        fields = {key: value.strip(",;") for key, value in token.findall(line)}
        if "SHADER_CONSTANT_CAPTURE_ENABLED " in line:
            status["enabled"] = True
            try:
                status["max_records_per_stage"] = int(
                    fields.get("max_records_per_stage", "0"), 0
                )
            except ValueError:
                status["max_records_per_stage"] = None
        elif "SHADER_CONSTANT_CAPTURE_LIMIT_REACHED " in line:
            stage = fields.get("stage", "").upper()
            if stage not in {"VS", "PS"}:
                continue
            status["limit_reached_by_stage"][stage] = True
            try:
                max_records = int(fields.get("max_records_per_stage", "0"), 0)
            except ValueError:
                max_records = 0
            status["limit_events"].append({
                "stage": stage,
                "max_records_per_stage": max_records,
                "log_line": line_number,
            })
    return status


def analyze_directory(directory: Path, log_path: Path | None = None) -> dict[str, Any]:
    shader_log = parse_shader_log(log_path)
    files = sorted(directory.glob("*.bin"))
    if len(files) > MAX_FILES:
        raise ConstantCaptureError(
            f"directory contains {len(files)} files; maximum is {MAX_FILES}"
        )

    records: list[dict[str, Any]] = []
    errors: list[dict[str, str]] = []
    for path in files:
        try:
            record = parse_capture(path)
            if record["shader_object"]:
                address = record["shader_object"].lower().lstrip("0") or "0"
                shader = shader_log.get((record["stage"], address))
                if shader:
                    record["shader_profile"] = shader["profile"]
                    record["shader_bytecode_hash"] = shader["bytecode_hash"]
                    record["shader_bytecode_size"] = shader["byte_count"]
                    if "source_shader_hash" in shader:
                        record["source_shader_hash"] = shader["source_shader_hash"]
            records.append(record)
        except (OSError, ConstantCaptureError, struct.error, ValueError) as exc:
            errors.append({"file": path.name, "error": str(exc)})

    stage_counts = {
        stage: sum(1 for record in records if record["stage"] == stage)
        for stage in ("VS", "PS")
    }
    high_vertex_constant_windows = summarize_high_vertex_constants(records)
    constant_capture_status = parse_constant_capture_status(log_path)
    return {
        "schema_version": 1,
        "input_directory": str(directory),
        "input_log": str(log_path) if log_path else None,
        "shader_objects_resolved": sum(
            1 for record in records if "shader_bytecode_hash" in record
        ),
        "record_count": len(records),
        "invalid_record_count": len(errors),
        "stage_counts": stage_counts,
        "frame_indices": sorted({record["frame_index"] for record in records}),
        "high_vertex_constant_windows": high_vertex_constant_windows,
        "complete_c208_c211_windows": sum(
            1 for item in high_vertex_constant_windows
            if item["complete_c208_c211_window"]
        ),
        "constant_capture_status": constant_capture_status,
        "records": records,
        "errors": errors,
        "scope_note": (
            "These are float, integer and boolean values submitted through successful D3D9 "
            "shader-constant setter calls. They are not "
            "named semantic uniforms until matched to shader disassembly and "
            "the game's material/state code."
        ),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_directory", type=Path)
    parser.add_argument("--log", type=Path, help="Optional IVLegacy.log for shader-object/hash resolution")
    parser.add_argument("--json", type=Path, help="Optional JSON report output")
    args = parser.parse_args()

    if not args.input_directory.is_dir():
        print(
            f"ERROR: directory not found: {args.input_directory}",
            file=sys.stderr,
        )
        return 2

    try:
        if args.log is not None and not args.log.is_file():
            print(f"ERROR: log file not found: {args.log}", file=sys.stderr)
            return 2
        report = analyze_directory(args.input_directory, args.log)
    except (OSError, ConstantCaptureError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(
            json.dumps(report, indent=2, sort_keys=True, allow_nan=False) + "\n",
            encoding="utf-8",
        )

    print(
        f"Constant records: {report['record_count']} "
        f"(invalid={report['invalid_record_count']})"
    )
    print(
        f"Stages: VS={report['stage_counts']['VS']} "
        f"PS={report['stage_counts']['PS']}"
    )
    print(
        f"Shader-object hashes resolved: {report['shader_objects_resolved']}/"
        f"{report['record_count']}"
    )
    print(
        f"VS c208-c211 windows: {report['complete_c208_c211_windows']} complete "
        f"of {len(report['high_vertex_constant_windows'])} observed"
    )
    for record in report["records"]:
        print(
            f"  {record['stage']} frame={record['frame_index']} "
            f"c{record['start_register']}..c{record['start_register'] + record['vector_count'] - 1} "
            f"({record['vector_count']} vectors)"
        )
    if args.json:
        print(f"JSON report: {args.json}")
    if report["invalid_record_count"]:
        for error in report["errors"]:
            print(f"INVALID {error['file']}: {error['error']}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
