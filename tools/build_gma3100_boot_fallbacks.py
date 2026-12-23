#!/usr/bin/env python3
"""Build a first-playtest PS 3.0 -> PS 2.0 fallback set for GTA IV 1.0.4.0.

This is intentionally hash-locked to the nine pixel shaders captured from the
GMA 3100 target. Six shaders receive narrowly verified token rewrites. Three
known unsupported shaders receive one-pass, material-preserving approximations.
It does not translate arbitrary shaders or certify visual equivalence.
"""
from __future__ import annotations

import argparse
import json
import struct
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

PS30 = 0xFFFF0300
PS20 = 0xFFFF0200
END = 0x0000FFFF
COMMENT = 0xFFFE
OP_MOV = 1
OP_MUL = 5
OP_DCL = 31
OP_TEXLD = 66

# Captured input hashes are part of the safety boundary. Do not silently apply
# these recipes to a different shader merely because its instruction shape fits.
DIRECT = {"FAB61286135CA8B0": 124}
TEMP_OUTPUT = {
    "256F90B33236BB2C": (228, OP_MUL),
    "37DC75BF4A24ACB2": (204, OP_TEXLD),
    "55C45FB9808B7829": (220, OP_MUL),
    "5DFF8BA3BC106E6E": (192, OP_TEXLD),
    "ADBA2772BB07E492": (204, OP_TEXLD),
}
APPROX = {
    "067296A09097C74C": (636, "stipple_base_texture_tint"),
    "41E651FF2F5D948A": (4872, "single_pass_albedo_vertex_tint"),
    "E5B061EC6BC2B3AC": (248, "preserve_colour_drop_custom_depth"),
}
EXPECTED = {**DIRECT, **{k: v[0] for k, v in TEMP_OUTPUT.items()}, **{k: v[0] for k, v in APPROX.items()}}


def fnv1a64(data: bytes) -> str:
    value = 0xCBF29CE484222325
    for byte in data:
        value ^= byte
        value = (value * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{value:016X}"


def reg_type(token: int) -> int:
    return ((token >> 28) & 0x7) | ((token >> 8) & 0x18)


def reg_num(token: int) -> int:
    return token & 0x7FF


@dataclass(frozen=True)
class Instruction:
    token: int
    operands: tuple[int, ...]
    offset: int

    @property
    def opcode(self) -> int:
        return self.token & 0xFFFF


def parse_ps(data: bytes, expected_version: int) -> tuple[list[int], list[Instruction]]:
    if len(data) < 8 or len(data) % 4:
        raise ValueError("shader is not a complete DWORD stream")
    words = list(struct.unpack("<%dI" % (len(data) // 4), data))
    if words[0] != expected_version:
        raise ValueError(f"unexpected profile token 0x{words[0]:08X}")
    parsed: list[Instruction] = []
    i = 1
    while i < len(words):
        token = words[i]
        opcode = token & 0xFFFF
        if opcode == END:
            if i != len(words) - 1:
                raise ValueError("non-END words follow the END token")
            return words, parsed
        if opcode == COMMENT:
            comment_words = (token >> 16) & 0x7FFF
            if comment_words > len(words) - i - 1:
                raise ValueError("truncated comment block")
            i += 1 + comment_words
            continue
        operand_count = (token >> 24) & 0xF
        if operand_count == 0 or operand_count > len(words) - i - 1:
            raise ValueError(f"invalid instruction length at DWORD {i}")
        parsed.append(Instruction(token, tuple(words[i + 1:i + 1 + operand_count]), i))
        i += 1 + operand_count
    raise ValueError("missing END token")


def encode_instruction(opcode: int, operands: Iterable[int]) -> list[int]:
    values = list(operands)
    if not values or len(values) > 15:
        raise ValueError("invalid instruction operand count")
    return [((len(values) & 0xF) << 24) | opcode, *values]


def strip_comments_and_rebuild(instructions: Iterable[Instruction], version: int) -> list[int]:
    words = [version]
    for inst in instructions:
        words.append(inst.token)
        words.extend(inst.operands)
    words.append(END)
    return words


def output_color_dest(token: int) -> bool:
    return reg_type(token) == 8 and reg_num(token) == 0


def lower_simple(source_hash: str, data: bytes, check_expected_size: bool = True) -> tuple[bytes, str]:
    _, instructions = parse_ps(data, PS30)
    if source_hash in DIRECT:
        if len(instructions) != 2 or [x.opcode for x in instructions] != [OP_DCL, OP_MOV]:
            raise ValueError(f"{source_hash}: direct shader shape changed")
        mov = instructions[-1]
        if len(mov.operands) != 2 or not output_color_dest(mov.operands[0]):
            raise ValueError(f"{source_hash}: expected a single full colour output MOV")
        out = strip_comments_and_rebuild(instructions, PS20)
        return struct.pack("<%dI" % len(out), *out), "faithful_direct"

    expected_size, target_opcode = TEMP_OUTPUT[source_hash]
    if check_expected_size and len(data) != expected_size:
        raise ValueError(f"{source_hash}: source size changed")
    if len(instructions) < 3:
        raise ValueError(f"{source_hash}: too few instructions")
    outputs = [x for x in instructions if x.operands and output_color_dest(x.operands[0])]
    if len(outputs) != 1 or outputs[0].opcode != target_opcode:
        raise ValueError(f"{source_hash}: expected exactly one {target_opcode} oC0 write")
    if len(outputs[0].operands) != 3:
        raise ValueError(f"{source_hash}: malformed output instruction")
    # A full-precision r1 temp avoids PS2 output-destination restrictions.
    rewritten: list[Instruction] = []
    for inst in instructions:
        if inst is outputs[0]:
            operands = list(inst.operands)
            operands[0] = 0x800F0001  # r1.xyzw, no destination modifier
            rewritten.append(Instruction(inst.token, tuple(operands), inst.offset))
        else:
            rewritten.append(inst)
    # Move the completed temp into the sole PS2 colour output.
    rewritten.append(Instruction(0x02000001, (0x800F0800, 0x80E40001), -1))
    out = strip_comments_and_rebuild(rewritten, PS20)
    return struct.pack("<%dI" % len(out), *out), "faithful_output_rewrite"


def find_approx_decl(instructions: list[Instruction], usage: int, usage_index: int = 0) -> Instruction:
    matches = []
    for inst in instructions:
        if inst.opcode != OP_DCL or len(inst.operands) != 2:
            continue
        decl, dst = inst.operands
        if (decl & 0xF) == usage and ((decl >> 16) & 0xF) == usage_index and reg_type(dst) == 1:
            matches.append(inst)
    if len(matches) != 1:
        raise ValueError(f"expected exactly one input declaration for usage {usage}")
    return matches[0]


def find_sampler0_decl(instructions: list[Instruction]) -> Instruction:
    for inst in instructions:
        if inst.opcode == OP_DCL and len(inst.operands) == 2:
            if reg_type(inst.operands[1]) == 10 and reg_num(inst.operands[1]) == 0:
                return inst
    raise ValueError("source shader does not declare sampler s0")


def lower_approx(source_hash: str, data: bytes) -> tuple[bytes, str]:
    _, instructions = parse_ps(data, PS30)
    expected_size, recipe = APPROX[source_hash]
    if len(data) != expected_size:
        raise ValueError(f"{source_hash}: source size changed")

    if source_hash in ("067296A09097C74C", "41E651FF2F5D948A"):
        # Keep original TEXCOORD0/COLOR0 semantics and s0. Sample the base
        # material texture and tint it by vertex colour. This intentionally
        # omits screen-space stipple / per-pixel light and shadow calculations.
        texcoord = find_approx_decl(instructions, 5, 0)
        colour = find_approx_decl(instructions, 10, 0)
        sampler = find_sampler0_decl(instructions)
        texcoord_reg = texcoord.operands[1]
        colour_reg = colour.operands[1]
        if reg_type(texcoord_reg) != 1 or reg_type(colour_reg) != 1:
            raise ValueError(f"{source_hash}: expected interpolated TEXCOORD0 and COLOR0 inputs")
        texcoord_src = (texcoord_reg & 0xFF00FFFF) | 0x00E40000
        colour_src = (colour_reg & 0xFF00FFFF) | 0x00E40000
        out = [PS20]
        for inst in (texcoord, colour, sampler):
            out.extend([inst.token, *inst.operands])
        out.extend(encode_instruction(OP_TEXLD, [0x800F0000, texcoord_src, 0xA0E40800]))
        out.extend(encode_instruction(OP_MUL, [0x800F0000, 0x80E40000, colour_src]))
        out.extend(encode_instruction(OP_MOV, [0x800F0800, 0x80E40000]))
        out.append(END)
        return struct.pack("<%dI" % len(out), *out), recipe

    # Retain the exact material-colour expression, drop only the custom
    # sampled-depth write, and fall back to ordinary interpolated depth.
    movs = [x for x in instructions if x.opcode == OP_MOV and x.operands and output_color_dest(x.operands[0])]
    if len(movs) != 1 or len(movs[0].operands) != 2:
        raise ValueError(f"{source_hash}: expected one colour MOV")
    source = movs[0].operands[1]
    if reg_type(source) != 2 or reg_num(source) != 0 or ((source >> 16) & 0xFF) != 0x14:
        raise ValueError(f"{source_hash}: unexpected original c0 swizzle")
    out = [PS20, *encode_instruction(OP_MOV, [0x800F0800, source]), END]
    return struct.pack("<%dI" % len(out), *out), recipe


def validate_ps20(data: bytes) -> None:
    _, instructions = parse_ps(data, PS20)
    allowed = {OP_DCL, OP_MOV, OP_MUL, OP_TEXLD}
    for inst in instructions:
        if inst.opcode not in allowed:
            raise ValueError(f"generated shader contains unexpected opcode {inst.opcode}")
    outputs = [i for i in instructions if i.operands and output_color_dest(i.operands[0])]
    if len(outputs) != 1:
        raise ValueError("generated pixel shader must write oC0 exactly once")


def self_test() -> None:
    fake = [PS30]
    fake.extend(encode_instruction(OP_DCL, [0x80000005, 0x90030000]))
    fake.extend(encode_instruction(OP_DCL, [0x8000000A, 0x900F0001]))
    fake.extend(encode_instruction(OP_DCL, [0x90000000, 0xA00F0800]))
    fake.extend(encode_instruction(OP_MUL, [0x800F0800, 0x80E40000, 0x90E40001]))
    fake.append(END)
    lowered, _ = lower_simple(
        "256F90B33236BB2C",
        struct.pack("<%dI" % len(fake), *fake),
        check_expected_size=False,
    )
    validate_ps20(lowered)
    print("self-test: PASS")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", nargs="?", type=Path, help="IVLegacyCaptures directory")
    parser.add_argument("--output-dir", type=Path, default=Path("IVLegacyFallbacks"))
    parser.add_argument("--map-file", type=Path, default=Path("IVLegacyShaderFallbacks.ini"))
    parser.add_argument("--report", type=Path, default=Path("IVLegacyFallbackBuild.json"))
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.captures or not args.captures.is_dir():
        parser.error("captures must be an existing IVLegacyCaptures directory")

    args.output_dir.mkdir(parents=True, exist_ok=True)
    records, mapping, errors = [], [], []
    for source_hash, expected_size in EXPECTED.items():
        matches = list(args.captures.glob(f"*_{source_hash}.bin"))
        if len(matches) != 1:
            errors.append(f"{source_hash}: expected exactly one capture, found {len(matches)}")
            continue
        raw = matches[0].read_bytes()
        actual_hash = fnv1a64(raw)
        if len(raw) != expected_size or actual_hash != source_hash:
            errors.append(f"{source_hash}: capture verification failed (size={len(raw)}, fnv={actual_hash})")
            continue
        try:
            if source_hash in DIRECT or source_hash in TEMP_OUTPUT:
                lowered, classification = lower_simple(source_hash, raw)
            else:
                lowered, classification = lower_approx(source_hash, raw)
            validate_ps20(lowered)
        except Exception as exc:
            errors.append(f"{source_hash}: {exc}")
            continue
        filename = f"PS2_{source_hash}.pso"
        (args.output_dir / filename).write_bytes(lowered)
        relative = f"{args.output_dir.name}\\{filename}"
        mapping.append((source_hash, relative))
        records.append({
            "source_hash": source_hash,
            "source_bytes": len(raw),
            "fallback_bytes": len(lowered),
            "classification": classification,
            "fallback": relative,
            "target_profile": "ps_2_0",
            "validated": "structure_only_not_driver_or_visual",
        })

    if errors:
        print("ERROR: no complete fallback map was written", file=sys.stderr)
        for error in errors:
            print(f" - {error}", file=sys.stderr)
        return 2

    map_text = (
        "; Generated for GTA IV 1.0.4.0 + Intel GMA 3100.\n"
        "; Exact source-hash matches only.\n"
        "; Six entries are restricted bytecode rewrites; three are documented\n"
        "; one-pass approximations. This is a first-playtest set, not a visual\n"
        "; equivalence or driver-acceptance certification.\n"
        "[ShaderFallbacks]\n"
        + "".join(f"{source}={path}\n" for source, path in mapping)
    )
    args.map_file.parent.mkdir(parents=True, exist_ok=True)
    args.map_file.write_text(map_text, encoding="utf-8")
    report = {
        "target": "GTA IV 1.0.4.0 / Intel GMA 3100 / PS 2.0",
        "source_count": len(records),
        "faithful_or_structural_rewrites": sum(r["classification"].startswith("faithful") for r in records),
        "targeted_approximations": sum(r["classification"] in {v[1] for v in APPROX.values()} for r in records),
        "driver_tested": False,
        "visual_equivalence_tested": False,
        "records": records,
    }
    args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Created {len(records)} PS2 fallback shaders in {args.output_dir}")
    print(f"Created runtime map: {args.map_file}")
    for item in records:
        print(f"{item['source_hash']}  {item['classification']}  {item['fallback_bytes']} bytes")
    print("NOT VERIFIED: GMA driver acceptance, draw-pair correctness, image equivalence, or gameplay.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
