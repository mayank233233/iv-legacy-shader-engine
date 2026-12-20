#!/usr/bin/env python3
"""Rebuild the verified GTA IV 1.0.4.0 PS 3.0 capture as a PS 2.0 candidate.

The 31-DWORD fixture is reconstructed from the earlier 124-byte candidate by
restoring its PS 3.0 version token. The reconstructed source must match the
originally recorded SHA-256 and FNV-1a identifiers before conversion proceeds.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

from audit_sm3_to_sm2 import audit_and_lower_ps3, fnv1a64

SOURCE_SHA256 = "caa2c3748bf2499a45b04431813b7d8b4063ee440ed4eac61a080cf0616a9f45"
SOURCE_FNV1A64 = "FAB61286135CA8B0"
CANDIDATE_SHA256 = "aaba6252fb29d5494e17eade0459033fe4077ef5ee710e44b5fc3fb3d68f2331"
SOURCE_WORDS = (
    0xFFFF0300, 0x0016FFFE, 0x42415443, 0x0000001C,
    0x00000023, 0xFFFF0300, 0x00000000, 0x00000000,
    0x20000108, 0x0000001C, 0x335F7370, 0x4D00305F,
    0x6F726369, 0x74666F73, 0x29522820, 0x534C4820,
    0x6853204C, 0x72656461, 0x6D6F4320, 0x656C6970,
    0x2E392072, 0x392E3332, 0x322E3934, 0x00383733,
    0x0200001F, 0x8000000A, 0x900F0000,
    0x02000001, 0x800F0800, 0x90E40000, 0x0000FFFF,
)


def build_candidate() -> tuple[bytes, dict[str, object]]:
    source = struct.pack("<" + "I" * len(SOURCE_WORDS), *SOURCE_WORDS)
    source_sha256 = hashlib.sha256(source).hexdigest()
    source_fnv = fnv1a64(source)
    if source_sha256 != SOURCE_SHA256 or source_fnv != SOURCE_FNV1A64:
        raise ValueError("reconstructed source does not match the recorded capture hashes")

    audit = audit_and_lower_ps3(source, max_samplers=16, dependent_read_limit=3)
    if not audit.get("eligible"):
        raise ValueError("capture rejected by converter: " + "; ".join(audit.get("reasons", [])))
    candidate = audit["output_bytecode"]
    candidate_sha256 = hashlib.sha256(candidate).hexdigest()
    if len(candidate) != 120 or candidate_sha256 != CANDIDATE_SHA256:
        raise ValueError("candidate differs from its deterministic reviewed output")
    if audit.get("input_dcl_repaired_count") != 1:
        raise ValueError("expected exactly one input DCL repair")
    if audit.get("ctab_metadata_retargeted_count") != 1:
        raise ValueError("expected exactly one CTAB metadata retarget")

    report = {
        "schema_version": 1,
        "source_sha256": source_sha256,
        "source_fnv1a64": source_fnv,
        "source_bytes": len(source),
        "candidate_sha256": candidate_sha256,
        "candidate_fnv1a64": fnv1a64(candidate),
        "candidate_bytes": len(candidate),
        "profile": "ps_2_0",
        "input_dcl_repaired_count": audit["input_dcl_repaired_count"],
        "ctab_metadata_retargeted_count": audit["ctab_metadata_retargeted_count"],
        "d3d9_device_acceptance": "pending_hosted_probe_and_target_pc_probe",
        "render_equivalence": "not_tested",
        "runtime_fallback_mapping": "not_created",
    }
    return candidate, report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    try:
        candidate, report = build_candidate()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(candidate)
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    except (OSError, ValueError, struct.error) as exc:
        parser.error(str(exc))
    print(json.dumps(report, indent=2))
    print(f"Wrote candidate: {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
