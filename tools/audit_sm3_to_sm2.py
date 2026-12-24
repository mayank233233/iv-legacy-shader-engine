#!/usr/bin/env python3
"""Conservative ps_3_0 -> ps_2_0 bytecode downleveler.

This tool emits bytecode only for a deliberately narrow, mechanically checked
subset. It does not translate arbitrary SM3 shaders, vertex shaders, dynamic
flow control, or SM3-only material behavior. A successful audit is a structural
candidate, not proof that a particular driver accepts or renders it correctly.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Any

PS3_VERSION = 0xFFFF0300
PS2_VERSION = 0xFFFF0200
OP_END = 0xFFFF
OP_COMMENT = 0xFFFE
OP_DCL = 31
DCL_TOKEN_MARKER = 0x80000000
DCL_INPUT_ALLOWED_MASK = 0x800F000F
DCL_SAMPLER_ALLOWED_MASK = 0xF8000000
OP_DEF = 81
OP_TEXKILL = 65
OP_TEX = 66
OP_MOV = 1
OP_SINCOS = 37

# Shader Model 2.0 pixel-shader instruction set and arithmetic slot costs.
# Texture instructions are tracked separately from arithmetic instructions.
PS2_ARITHMETIC_SLOTS = {
    0: 1,   # nop
    1: 1,   # mov
    2: 1,   # add
    3: 1,   # sub
    4: 1,   # mad
    5: 1,   # mul
    6: 1,   # rcp
    7: 1,   # rsq
    8: 1,   # dp3
    9: 1,   # dp4
    10: 1,  # min
    11: 1,  # max
    12: 1,  # slt
    13: 1,  # sge
    14: 1,  # exp
    15: 1,  # log
    18: 2,  # lrp
    19: 1,  # frc
    20: 4,  # m4x4
    21: 3,  # m4x3
    22: 4,  # m3x4
    23: 3,  # m3x3
    24: 2,  # m3x2
    32: 3,  # pow
    33: 2,  # crs
    35: 1,  # abs
    36: 3,  # nrm
    37: 8,  # sincos (listed for complete PS 2.0 slot accounting; this lowerer rejects the SM3 form)
    88: 1,  # cmp
    90: 2,  # dp2add
}
PS2_TEXTURE_OPS = {OP_TEXKILL, OP_TEX}
PS2_ZERO_SLOT_OPS = {OP_DCL, OP_DEF}
MATRIX_OPCODES = {20, 21, 22, 23, 24}
PS2_ALLOWED_OPS = set(PS2_ARITHMETIC_SLOTS) | PS2_TEXTURE_OPS | PS2_ZERO_SLOT_OPS

# Instruction parameter-token counts for the subset supported here.
PARAMETER_COUNTS = {
    0: 0,
    1: 2, 2: 3, 3: 3, 4: 4, 5: 3, 6: 2, 7: 2, 8: 3, 9: 3,
    10: 3, 11: 3, 12: 3, 13: 3, 14: 2, 15: 2,
    18: 4, 19: 2, 20: 3, 21: 3, 22: 3, 23: 3, 24: 3,
    32: 3, 33: 3, 35: 2, 36: 2, 37: 4,
    65: 1, 66: 3,
    31: 2,
    81: 5,
    88: 4, 90: 4,
}

OPCODE_NAMES = {
    0: "nop", 1: "mov", 2: "add", 3: "sub", 4: "mad", 5: "mul",
    6: "rcp", 7: "rsq", 8: "dp3", 9: "dp4", 10: "min", 11: "max",
    12: "slt", 13: "sge", 14: "exp", 15: "log", 18: "lrp", 19: "frc",
    20: "m4x4", 21: "m4x3", 22: "m3x4", 23: "m3x3", 24: "m3x2",
    31: "dcl", 32: "pow", 33: "crs", 35: "abs", 36: "nrm",
    37: "sincos", 65: "texkill", 66: "texld/texldb/texldp",
    81: "def", 88: "cmp", 90: "dp2add",
}

# D3DSHADER_PARAM_REGISTER_TYPE
REG_TEMP = 0
REG_INPUT = 1
REG_CONST = 2
REG_TEXTURE = 3
REG_COLOROUT = 8
REG_DEPTHOUT = 9
REG_SAMPLER = 10

# PS 2.0 permits identity, scalar-replicate and three additional swizzles.
PS2_ALLOWED_SWIZZLES = {
    0xE4,  # xyzw
    0x00,  # xxxx
    0x55,  # yyyy
    0xAA,  # zzzz
    0xFF,  # wwww
    0xC9,  # yzxw
    0xD2,  # zxyw
    0x1B,  # wzyx
}
DEFAULT_SWIZZLE = 0xE4
SOURCE_MOD_NONE = 0
SOURCE_MOD_NEGATE = 1
DEST_MOD_NONE = 0
DEST_MOD_SATURATE = 1
DEST_MOD_PARTIAL_PRECISION = 2
DEST_MOD_CENTROID = 4
TEXLD_PROJECT = 1
TEXLD_BIAS = 2

# D3DDECLUSAGE values used by Direct3D pixel-shader input declarations.
USAGE_TEXCOORD = 5
USAGE_COLOR = 10


class AuditError(ValueError):
    """A structural problem in the shader token stream."""


@dataclass
class Instruction:
    offset: int
    token: int
    opcode: int
    operands: list[int]


def fnv1a64(data: bytes) -> str:
    value = 14695981039346656037
    for byte in data:
        value ^= byte
        value = (value * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{value:016X}"


def validate_fallback_prefix(value: str) -> str:
    normalized = value.replace("/", "\\").strip("\\")
    if not normalized or ":" in normalized:
        raise ValueError("fallback prefix must be a non-empty relative path")
    parts = normalized.split("\\")
    if any(part in ("", ".", "..") for part in parts):
        raise ValueError("fallback prefix cannot contain empty, dot or parent path components")
    return normalized


def normalize_approved_source_hashes(values: list[str]) -> set[str]:
    approved: set[str] = set()
    for value in values:
        normalized = value.strip().upper()
        if len(normalized) != 16 or any(ch not in "0123456789ABCDEF" for ch in normalized):
            raise ValueError(
                f"approved source hash must be exactly 16 hexadecimal characters: {value!r}"
            )
        approved.add(normalized)
    return approved


def write_fallback_ini(
    path: Path,
    records: list[dict[str, Any]],
    approved_source_hashes: set[str],
) -> int:
    if not approved_source_hashes:
        return 0
    entries = [
        (record["source_fnv1a64"], record["fallback_relative_path"])
        for record in records
        if record.get("eligible")
        and record.get("fallback_relative_path")
        and record.get("source_fnv1a64") in approved_source_hashes
    ]
    found_hashes = {key for key, _ in entries}
    missing_approvals = approved_source_hashes - found_hashes
    if missing_approvals:
        raise ValueError(
            "approved PS source hash(es) were not emitted as eligible candidates: "
            + ", ".join(sorted(missing_approvals))
        )
    section_lines = [
        "; Pixel shader fallback mappings generated by tools/audit_sm3_to_sm2.py",
        "[ShaderFallbacks]",
    ]
    seen: set[str] = set()
    for key, relative_path in entries:
        if key in seen:
            raise ValueError(f"duplicate source shader hash {key}; refusing ambiguous fallback map")
        seen.add(key)
        section_lines.append(f"{key}={relative_path}")

    # Preserve other stage maps, especially [VertexShaderFallbacks], when the
    # pixel and vertex converters write to the same runtime INI file.
    existing_lines = path.read_text(encoding="utf-8").splitlines() if path.exists() else []
    start = next(
        (index for index, line in enumerate(existing_lines)
         if line.strip().lower() == "[shaderfallbacks]"),
        None,
    )
    if start is None:
        combined = existing_lines + ([""] if existing_lines else []) + section_lines
    else:
        end = next(
            (index for index in range(start + 1, len(existing_lines))
             if existing_lines[index].strip().startswith("[")
             and existing_lines[index].strip().endswith("]")),
            len(existing_lines),
        )
        combined = existing_lines[:start] + section_lines + existing_lines[end:]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(combined) + "\n", encoding="utf-8")
    return len(entries)


def reg_type(token: int) -> int:
    return ((token & 0x70000000) >> 28) | ((token & 0x00001800) >> 8)


def reg_number(token: int) -> int:
    return token & 0x7FF


def replace_register(token: int, new_type: int, new_number: int) -> int:
    token &= ~(0x70000000 | 0x00001800 | 0x000007FF)
    token |= ((new_type & 0x7) << 28) | ((new_type & 0x18) << 8)
    token |= new_number & 0x7FF
    return token


def make_register(reg: int, number: int, mask: int = 0xF) -> int:
    return (
        0x80000000
        | (number & 0x7FF)
        | ((mask & 0xF) << 16)
        | ((reg & 0x7) << 28)
        | ((reg & 0x18) << 8)
    )


def make_source(reg: int, number: int, swizzle: int = DEFAULT_SWIZZLE,
                modifier: int = SOURCE_MOD_NONE) -> int:
    return (
        0x80000000
        | (number & 0x7FF)
        | ((swizzle & 0xFF) << 16)
        | ((modifier & 0xF) << 24)
        | ((reg & 0x7) << 28)
        | ((reg & 0x18) << 8)
    )


def make_instruction(opcode: int, *operands: int, controls: int = 0,
                     predicated: bool = False) -> int:
    token = (
        (opcode & 0xFFFF)
        | ((controls & 0xFF) << 16)
        | ((len(operands) & 0xF) << 24)
    )
    if predicated:
        token |= 1 << 28
    return token


def emit_instruction(words: list[int], opcode: int, *operands: int,
                     controls: int = 0, predicated: bool = False) -> None:
    """Append a complete instruction token followed by its parameter tokens."""
    words.append(make_instruction(
        opcode, *operands, controls=controls, predicated=predicated
    ))
    words.extend(operands)


def parse_ps3(data: bytes) -> tuple[list[int], list[Instruction]]:
    if len(data) < 8 or len(data) % 4:
        raise AuditError("bytecode must be DWORD-aligned and contain a version plus END")
    words = list(struct.unpack("<" + "I" * (len(data) // 4), data))
    if words[0] != PS3_VERSION:
        raise AuditError(f"expected ps_3_0 token 0x{PS3_VERSION:08X}, got 0x{words[0]:08X}")

    instructions: list[Instruction] = []
    cursor = 1
    found_end = False
    while cursor < len(words):
        start = cursor
        token = words[cursor]
        cursor += 1
        opcode = token & 0xFFFF

        if opcode == OP_END:
            found_end = True
            break
        if opcode == OP_COMMENT:
            comment_length = (token >> 16) & 0x7FFF
            if comment_length > len(words) - cursor:
                raise AuditError("COMMENT payload runs past end of bytecode")
            cursor += comment_length
            continue
        if opcode == 0xFFFD:
            raise AuditError("PHASE token is not legal in the supported ps_3_0 subset")

        parameter_count = (token >> 24) & 0xF
        if parameter_count > len(words) - cursor:
            raise AuditError(
                f"instruction at DWORD {start} claims {parameter_count} operands, "
                "but the bytecode ends early"
            )
        operands = words[cursor:cursor + parameter_count]
        cursor += parameter_count
        instructions.append(Instruction(start, token, opcode, operands))

    if not found_end:
        raise AuditError("missing D3DSIO_END token")
    if any(words[cursor:]):
        raise AuditError("non-zero DWORDs follow D3DSIO_END")
    return words, instructions


def _fail(reason: str) -> dict[str, Any]:
    return {"eligible": False, "reasons": [reason], "output_bytecode": None}



def _legalize_final_arithmetic_color_output(
    data: bytes,
    words: list[int],
    instructions: list[Instruction],
) -> tuple[bytes | None, dict[str, Any]]:
    """Legalize one final arithmetic oC0 write as temp + MOV, when provably safe.

    ps_2_0 requires the color output to be written by MOV. Some otherwise
    ps_2_0-compatible ps_3_0 programs write their final arithmetic result
    directly to oC0. Replacing that destination with a fresh temporary and
    appending MOV oC0, rN preserves the computed value. This deliberately
    accepts only one unpredicated, full-mask oC0 write that is the final
    executable instruction and has a free r0-r11 temporary.
    """
    output_writes = [
        ins for ins in instructions
        if ins.opcode != OP_DCL
        and ins.operands
        and reg_type(ins.operands[0]) == REG_COLOROUT
    ]
    base = {
        "applied": False,
        "kind": "final_arithmetic_color_output_to_temp_then_mov",
        "reason": "no safely legalizable final arithmetic oC0 write",
    }
    if len(output_writes) != 1:
        return None, {**base, "reason": f"found {len(output_writes)} color-output writes; exactly one is required"}

    output = output_writes[0]
    destination = output.operands[0]
    if reg_number(destination) != 0:
        return None, {**base, "reason": "only oC0 can be legalized"}
    if output.opcode == OP_MOV:
        return None, {**base, "reason": "oC0 is already written by MOV"}
    if output.opcode not in PS2_ARITHMETIC_SLOTS:
        return None, {**base, "reason": "output instruction is not a supported ps_2_0 arithmetic operation"}
    if instructions[-1] is not output:
        return None, {**base, "reason": "the oC0 write is not the final executable instruction"}
    if output.token & (1 << 28):
        return None, {**base, "reason": "predicated output writes cannot be legalized safely"}
    if ((output.token >> 16) & 0xFF) != 0:
        return None, {**base, "reason": "output instruction has control bits that cannot be normalized safely"}
    if (
        _dest_mask(destination) != 0xF
        or _dest_modifier(destination) != DEST_MOD_NONE
        or _dest_shift(destination) != 0
    ):
        return None, {**base, "reason": "output destination is not a full, unmodified, unshifted write"}

    used_temporaries = {
        reg_number(operand)
        for ins in instructions
        for operand in ins.operands
        if reg_type(operand) == REG_TEMP
    }
    temporary = next((index for index in range(12) if index not in used_temporaries), None)
    if temporary is None:
        return None, {**base, "reason": "no unused ps_2_0 temporary register is available"}

    normalized_words = list(words)
    normalized_words[output.offset + 1] = replace_register(
        destination, REG_TEMP, temporary
    )

    # Find END using the token stream so COMMENT blocks remain intact.
    cursor = 1
    while cursor < len(normalized_words):
        token = normalized_words[cursor]
        opcode = token & 0xFFFF
        if opcode == OP_END:
            break
        cursor += 1
        if opcode == OP_COMMENT:
            cursor += (token >> 16) & 0x7FFF
        else:
            cursor += (token >> 24) & 0xF
    if cursor >= len(normalized_words) or normalized_words[cursor] != OP_END:
        return None, {**base, "reason": "could not locate the terminal END token"}

    move_words: list[int] = []
    emit_instruction(
        move_words,
        OP_MOV,
        make_register(REG_COLOROUT, 0),
        make_source(REG_TEMP, temporary),
    )
    normalized_words[cursor:cursor] = move_words
    normalized = struct.pack("<" + "I" * len(normalized_words), *normalized_words)
    return normalized, {
        "applied": True,
        "kind": "final_arithmetic_color_output_to_temp_then_mov",
        "source_opcode": OPCODE_NAMES.get(output.opcode, f"opcode_{output.opcode}"),
        "source_dword_offset": output.offset,
        "temporary_register": temporary,
        "inserted_instruction": "mov oC0, r%d" % temporary,
        "reason": "final result is preserved in a fresh temporary and copied to oC0",
    }


def audit_and_lower_ps3(
    data: bytes,
    *,
    max_samplers: int = 16,
    dependent_read_limit: int = 3,
    max_arithmetic_slots: int = 64,
    max_texture_slots: int = 32,
) -> dict[str, Any]:
    if not 1 <= max_samplers <= 16:
        raise ValueError("max_samplers must be between 1 and 16")
    if dependent_read_limit < 0:
        raise ValueError("dependent_read_limit cannot be negative")

    try:
        original_words, instructions = parse_ps3(data)
    except AuditError as exc:
        return _fail(str(exc))

    normalized_data, source_normalization = _legalize_final_arithmetic_color_output(
        data, original_words, instructions
    )
    if normalized_data is not None:
        data = normalized_data
        original_words, instructions = parse_ps3(data)

    reasons: list[str] = []
    input_remap: dict[int, tuple[int, int]] = {}
    occupied_ps2_inputs: set[tuple[int, int]] = set()
    declared_samplers: set[int] = set()
    used_samplers: set[int] = set()
    arithmetic_slots = 0
    texture_slots = 0
    output_writes = 0
    temp_written: set[int] = set()
    temp_dependency_depth: dict[int, int] = {}
    max_seen_dependency = 0

    # First pass: gather input/sampler declarations so references can be
    # remapped regardless of declaration order in the token stream.
    for ins in instructions:
        if ins.opcode != OP_DCL:
            continue
        if len(ins.operands) != 2:
            reasons.append(f"DCL at DWORD {ins.offset} has an invalid operand count")
            continue

        declaration, destination = ins.operands
        destination_type = reg_type(destination)
        destination_number = reg_number(destination)

        if destination_type == REG_SAMPLER:
            if (declaration & DCL_TOKEN_MARKER) == 0:
                reasons.append(
                    f"sampler s{destination_number} DCL is missing the DCL declaration marker bit"
                )
            if declaration & ~DCL_SAMPLER_ALLOWED_MASK:
                reasons.append(
                    f"sampler s{destination_number} DCL contains unsupported reserved/control bits"
                )
            sampler_type = (declaration & 0x78000000) >> 27
            if sampler_type not in (2, 3, 4):
                reasons.append(
                    f"sampler s{destination_number} has an unknown or unsupported declaration type"
                )
            if destination_number >= max_samplers:
                reasons.append(
                    f"sampler s{destination_number} exceeds configured limit {max_samplers}"
                )
            if destination_number in declared_samplers:
                reasons.append(f"sampler s{destination_number} is declared more than once")
            declared_samplers.add(destination_number)
            continue

        if destination_type != REG_INPUT:
            reasons.append(
                f"DCL at DWORD {ins.offset} targets register type {destination_type}, "
                "which this lowerer does not handle"
            )
            continue

        source_register = destination_number
        if (declaration & DCL_TOKEN_MARKER) == 0:
            reasons.append(
                f"input v{source_register} DCL is missing the DCL declaration marker bit"
            )
        if declaration & ~DCL_INPUT_ALLOWED_MASK:
            reasons.append(
                f"input v{source_register} DCL contains unsupported interpolation/reserved bits"
            )
            continue
        if source_register > 9:
            reasons.append(f"ps_3_0 input v{source_register} exceeds the ten-input-register limit")
            continue
        usage = declaration & 0xF
        usage_index = (declaration >> 16) & 0xF

        if usage == USAGE_COLOR and usage_index in (0, 1):
            mapped = (REG_INPUT, usage_index)   # PS 2.0 v0/v1
        elif usage == USAGE_TEXCOORD and usage_index <= 7:
            mapped = (REG_TEXTURE, usage_index)  # PS 2.0 t0-t7
        else:
            reasons.append(
                f"input v{source_register} semantic usage={usage}, index={usage_index} "
                "has no supported ps_2_0 COLOR0/1 or TEXCOORD0-7 mapping"
            )
            continue

        if source_register in input_remap:
            reasons.append(f"ps_3_0 input v{source_register} has multiple declarations")
            continue
        if mapped in occupied_ps2_inputs:
            reasons.append(
                f"multiple ps_3_0 inputs map to ps_2_0 register type={mapped[0]} "
                f"index={mapped[1]}"
            )
            continue
        input_remap[source_register] = mapped
        occupied_ps2_inputs.add(mapped)

    # Second pass: prove every instruction/register/limit fits the PS 2.0 subset.
    for ins in instructions:
        opcode = ins.opcode
        name = OPCODE_NAMES.get(opcode, f"opcode_{opcode}")
        expected = PARAMETER_COUNTS.get(opcode)

        if opcode not in PS2_ALLOWED_OPS:
            reasons.append(
                f"{name} at DWORD {ins.offset} is not in the ps_2_0 instruction set"
            )
            continue
        if opcode == OP_SINCOS:
            reasons.append("sincos uses a version-sensitive operand form; bespoke rewrite required")
            continue
        if expected is None or len(ins.operands) != expected:
            reasons.append(
                f"{name} at DWORD {ins.offset} has {len(ins.operands)} operands; "
                f"expected {expected}"
            )
            continue
        if ins.token & 0xE0000000:
            reasons.append(
                f"{name} at DWORD {ins.offset} sets reserved instruction-token bits"
            )
        if ins.token & (1 << 28):
            reasons.append(
                f"{name} at DWORD {ins.offset} uses SM3 instruction predication"
            )
        controls = (ins.token >> 16) & 0xFF
        if opcode == OP_TEX:
            if controls not in (0, TEXLD_PROJECT, TEXLD_BIAS):
                reasons.append(
                    f"tex instruction at DWORD {ins.offset} uses unknown control bits 0x{controls:02X}"
                )
        elif controls != 0:
            reasons.append(
                f"{name} at DWORD {ins.offset} uses unsupported instruction control bits 0x{controls:02X}"
            )

        if opcode in PS2_ARITHMETIC_SLOTS:
            arithmetic_slots += PS2_ARITHMETIC_SLOTS[opcode]
        elif opcode in PS2_TEXTURE_OPS:
            texture_slots += 1

        if opcode == OP_DCL:
            continue
        if opcode == 0:  # nop has no operands
            continue
        if opcode == OP_DEF:
            destination = ins.operands[0]
            if reg_type(destination) != REG_CONST or reg_number(destination) > 31:
                reasons.append(
                    f"DEF at DWORD {ins.offset} defines a constant outside c0-c31"
                )
            continue

        if opcode in MATRIX_OPCODES:
            # Matrix source is a contiguous block of float constants.
            # D3D9 PS 2.0 forbids source modifiers on this operand.
            matrix_source = ins.operands[2]
            matrix_register_count = {
                20: 4,  # m4x4
                21: 3,  # m4x3
                22: 4,  # m3x4
                23: 3,  # m3x3
                24: 2,  # m3x2
            }[opcode]
            if reg_type(matrix_source) != REG_CONST:
                reasons.append(
                    f"{name} at DWORD {ins.offset} requires a float-constant matrix source"
                )
            elif reg_number(matrix_source) + matrix_register_count > 32:
                reasons.append(
                    f"{name} at DWORD {ins.offset} reads past the ps_2_0 c0-c31 constant range"
                )
            if (
                _source_modifier(matrix_source) != SOURCE_MOD_NONE
                or _source_swizzle(matrix_source) != DEFAULT_SWIZZLE
            ):
                reasons.append(
                    f"{name} at DWORD {ins.offset} uses a modifier or swizzle on its matrix source"
                )

        if opcode == OP_TEXKILL:
            source = ins.operands[0]
            source_type = reg_type(source)
            source_number = reg_number(source)
            if source_type not in (REG_TEMP, REG_TEXTURE):
                reasons.append(
                    f"texkill at DWORD {ins.offset} requires a temp or texcoord register"
                )
            if source_type == REG_TEMP and source_number > 11:
                reasons.append(f"texkill at DWORD {ins.offset} reads r{source_number}; ps_2_0 has r0-r11")
            if source_type == REG_TEXTURE and source_number > 7:
                reasons.append(f"texkill at DWORD {ins.offset} reads t{source_number}; ps_2_0 has t0-t7")
            if _dest_mask(source) != 0xF or _dest_modifier(source) != DEST_MOD_NONE or _dest_shift(source) != 0:
                reasons.append(f"texkill at DWORD {ins.offset} requires a full, unmodified coordinate operand")
            continue

        if opcode == OP_TEX:
            destination, coordinates, sampler = ins.operands
            if reg_type(destination) != REG_TEMP:
                reasons.append(f"texture result at DWORD {ins.offset} must target a temp register")
            if reg_number(destination) > 11:
                reasons.append(
                    f"texture result at DWORD {ins.offset} uses r{reg_number(destination)}; ps_2_0 has r0-r11"
                )
            if (
                _dest_mask(destination) != 0xF
                or _dest_modifier(destination) != DEST_MOD_NONE
                or _dest_shift(destination) != 0
            ):
                reasons.append(f"texture result at DWORD {ins.offset} needs a full, unmodified, unshifted destination")
            _check_source(coordinates, ins, reasons, input_remap, texture_coordinate=True)
            _check_source(sampler, ins, reasons, input_remap, sampler=True)
            sampler_number = reg_number(sampler)
            used_samplers.add(sampler_number)
            if sampler_number not in declared_samplers:
                reasons.append(f"texture instruction uses undeclared sampler s{sampler_number}")

            coordinate_type = reg_type(coordinates)
            destination_number = reg_number(destination)
            previous_destination_write = destination_number in temp_written
            coordinate_depth = (
                temp_dependency_depth.get(reg_number(coordinates), 0)
                if coordinate_type == REG_TEMP else 0
            )
            depth = 0
            if coordinate_type == REG_TEMP:
                depth = coordinate_depth + 1
            if previous_destination_write:
                depth = max(depth, 1)
            if dependent_read_limit > 0 and depth > dependent_read_limit:
                reasons.append(
                    f"texture instruction at DWORD {ins.offset} reaches dependent-read order {depth}; "
                    f"configured ps_2_0 limit is {dependent_read_limit}"
                )
            temp_dependency_depth[destination_number] = depth
            temp_written.add(destination_number)
            max_seen_dependency = max(max_seen_dependency, depth)
            continue

        destination = ins.operands[0]
        destination_type = reg_type(destination)
        destination_number = reg_number(destination)

        if destination_type == REG_COLOROUT:
            output_writes += 1
            if opcode != OP_MOV:
                reasons.append(
                    f"oC{destination_number} is written by {name}; ps_2_0 requires a mov"
                )
            if destination_number != 0:
                reasons.append(
                    f"oC{destination_number} requires multiple render targets; this lowerer only supports oC0"
                )
            if _dest_mask(destination) != 0xF or _dest_modifier(destination) != DEST_MOD_NONE or _dest_shift(destination) != 0:
                reasons.append("oC0 write must use the full mask and no destination modifier or shift")
            if len(ins.operands) >= 2:
                source = ins.operands[1]
                if _source_swizzle(source) != DEFAULT_SWIZZLE or _source_modifier(source) != SOURCE_MOD_NONE:
                    reasons.append("oC0 source must use default swizzle and no source modifier in this lowerer")
        elif destination_type == REG_TEMP:
            if destination_number > 11:
                reasons.append(
                    f"{name} at DWORD {ins.offset} writes r{destination_number}; ps_2_0 has r0-r11"
                )
            modifier = _dest_modifier(destination)
            if modifier not in (DEST_MOD_NONE, DEST_MOD_SATURATE, DEST_MOD_PARTIAL_PRECISION):
                reasons.append(
                    f"{name} at DWORD {ins.offset} uses unsupported destination modifier {modifier}"
                )
            if _dest_shift(destination) != 0:
                reasons.append(f"{name} at DWORD {ins.offset} uses destination scaling")
            source_depths = []
            for source in ins.operands[1:]:
                _check_source(source, ins, reasons, input_remap)
                if reg_type(source) == REG_TEMP:
                    source_depths.append(temp_dependency_depth.get(reg_number(source), 0))
            temp_dependency_depth[destination_number] = max(source_depths, default=0)
            temp_written.add(destination_number)
        else:
            reasons.append(
                f"{name} at DWORD {ins.offset} writes unsupported destination register type={destination_type}"
            )

        for source in ins.operands[1:]:
            _check_source(source, ins, reasons, input_remap)

    if output_writes == 0:
        reasons.append("shader never writes oC0, which is required by the supported ps_2_0 path")
    if output_writes > 1:
        reasons.append(
            f"shader writes pixel outputs {output_writes} times; ps_2_0 permits at most one oC# write"
        )
    if arithmetic_slots > max_arithmetic_slots:
        reasons.append(
            f"arithmetic slot count {arithmetic_slots} exceeds ps_2_0 limit {max_arithmetic_slots}"
        )
    if texture_slots > max_texture_slots:
        reasons.append(
            f"texture slot count {texture_slots} exceeds ps_2_0 limit {max_texture_slots}"
        )

    # Deduplicate repeated diagnostics while retaining their discovery order.
    reasons = list(dict.fromkeys(reasons))
    if reasons:
        return {
            "eligible": False,
            "reasons": reasons,
            "profile": "ps_3_0",
            "arithmetic_slots": arithmetic_slots,
            "texture_slots": texture_slots,
            "declared_samplers": sorted(declared_samplers),
            "used_samplers": sorted(used_samplers),
            "input_remap": {
                str(source): {"register_type": target[0], "register_index": target[1]}
                for source, target in sorted(input_remap.items())
            },
            "maximum_dependent_read_order": max_seen_dependency,
            "source_normalization": source_normalization,
            "output_bytecode": None,
        }

    lowered = _emit_ps2_bytecode(original_words, instructions, input_remap)
    return {
        "eligible": True,
        "reasons": [],
        "profile": "ps_2_0",
        "arithmetic_slots": arithmetic_slots,
        "texture_slots": texture_slots,
        "declared_samplers": sorted(declared_samplers),
        "used_samplers": sorted(used_samplers),
        "input_remap": {
            str(source): {"register_type": target[0], "register_index": target[1]}
            for source, target in sorted(input_remap.items())
        },
        "maximum_dependent_read_order": max_seen_dependency,
        "source_normalization": source_normalization,
        "output_bytecode": lowered,
    }


def _dest_mask(token: int) -> int:
    return (token >> 16) & 0xF


def _dest_modifier(token: int) -> int:
    return (token >> 20) & 0xF


def _dest_shift(token: int) -> int:
    return (token >> 24) & 0xF


def _source_swizzle(token: int) -> int:
    return (token >> 16) & 0xFF


def _source_modifier(token: int) -> int:
    return (token >> 24) & 0xF


def _check_source(
    token: int,
    ins: Instruction,
    reasons: list[str],
    input_remap: dict[int, tuple[int, int]],
    *,
    sampler: bool = False,
    texture_coordinate: bool = False,
) -> None:
    kind = reg_type(token)
    number = reg_number(token)
    modifier = _source_modifier(token)
    swizzle = _source_swizzle(token)

    if kind == REG_INPUT:
        if number > 9:
            reasons.append(
                f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
                f"references v{number}; ps_3_0 has v0-v9"
            )
        if number not in input_remap:
            reasons.append(
                f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
                f"reads undeclared ps_3_0 input v{number}"
            )
        mapped = input_remap.get(number)
        if mapped is not None and mapped[0] == REG_TEXTURE and mapped[1] > 7:
            reasons.append(f"mapped texture input t{mapped[1]} is outside ps_2_0 range")
        if texture_coordinate and mapped is not None and mapped[0] not in (REG_TEMP, REG_TEXTURE):
            reasons.append(
                f"texture coordinate input v{number} maps to a ps_2_0 COLOR register, "
                "but texture sampling requires t# or r#"
            )
    elif kind == REG_TEMP:
        if number > 11:
            reasons.append(
                f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
                f"reads r{number}; ps_2_0 has r0-r11"
            )
    elif kind == REG_CONST:
        if number > 31:
            reasons.append(
                f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
                f"reads c{number}; ps_2_0 has c0-c31"
            )
    elif kind == REG_TEXTURE:
        if number > 7:
            reasons.append(
                f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
                f"reads t{number}; ps_2_0 has t0-t7"
            )
        elif number not in {
            mapped_number
            for mapped_type, mapped_number in input_remap.values()
            if mapped_type == REG_TEXTURE
        }:
            reasons.append(
                f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
                f"reads undeclared texture-coordinate register t{number}"
            )
    elif kind == REG_SAMPLER:
        if not sampler:
            reasons.append(
                f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
                "uses a sampler in a non-sampler operand"
            )
    else:
        reasons.append(
            f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
            f"uses unsupported source register type={kind}"
        )

    if sampler or texture_coordinate:
        if modifier != SOURCE_MOD_NONE or swizzle != DEFAULT_SWIZZLE:
            reasons.append(
                f"texture instruction at DWORD {ins.offset} requires unmodified, unswizzled "
                "coordinate and sampler operands"
            )
        return

    if modifier not in (SOURCE_MOD_NONE, SOURCE_MOD_NEGATE):
        reasons.append(
            f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
            f"uses source modifier {modifier}, outside the supported ps_2_0 subset"
        )
    if swizzle not in PS2_ALLOWED_SWIZZLES:
        reasons.append(
            f"{OPCODE_NAMES.get(ins.opcode, 'instruction')} at DWORD {ins.offset} "
            f"uses non-ps_2_0 swizzle 0x{swizzle:02X}"
        )


def _emit_ps2_bytecode(
    original_words: list[int],
    instructions: list[Instruction],
    input_remap: dict[int, tuple[int, int]],
) -> bytes:
    words = list(original_words)
    words[0] = PS2_VERSION

    for ins in instructions:
        if ins.opcode == OP_DCL:
            destination_index = ins.offset + 2
            declaration_destination = words[destination_index]
            if reg_type(declaration_destination) == REG_INPUT:
                old_number = reg_number(declaration_destination)
                new_type, new_number = input_remap[old_number]
                words[destination_index] = replace_register(
                    declaration_destination, new_type, new_number
                )
            continue

        if ins.opcode in (OP_DEF,):
            continue

        # All ordinary instruction operands after the destination are sources.
        # TEXKILL has one source operand and is handled by the same remapping.
        source_start = ins.offset + 1
        if ins.opcode == OP_TEXKILL:
            source_indices = [source_start]
        else:
            source_indices = range(source_start + 1, source_start + len(ins.operands))

        for word_index in source_indices:
            token = words[word_index]
            if reg_type(token) == REG_INPUT:
                old_number = reg_number(token)
                new_type, new_number = input_remap[old_number]
                words[word_index] = replace_register(token, new_type, new_number)

    return struct.pack("<" + "I" * len(words), *words)


def audit_file(
    path: Path,
    *,
    emit_dir: Path | None,
    max_samplers: int,
    dependent_read_limit: int,
    fallback_prefix: str = "IVLegacyFallbacks",
) -> dict[str, Any]:
    data = path.read_bytes()
    base: dict[str, Any] = {
        "file": path.name,
        "sha256": hashlib.sha256(data).hexdigest(),
        "source_fnv1a64": fnv1a64(data),
        "bytes": len(data),
    }

    if len(data) >= 4:
        version = struct.unpack_from("<I", data)[0]
        if version == PS2_VERSION:
            base.update({
                "status": "already_ps_2_0",
                "eligible": False,
                "reasons": ["shader is already ps_2_0"],
            })
            return base
        if version != PS3_VERSION:
            base.update({
                "status": "unsupported_profile",
                "eligible": False,
                "reasons": [f"unsupported shader version token 0x{version:08X}"],
            })
            return base

    result = audit_and_lower_ps3(
        data,
        max_samplers=max_samplers,
        dependent_read_limit=dependent_read_limit,
    )
    base.update({key: value for key, value in result.items() if key != "output_bytecode"})
    if result["eligible"]:
        base["status"] = "ps2_candidate_emitted" if emit_dir else "ps2_candidate"
        if emit_dir:
            emit_dir.mkdir(parents=True, exist_ok=True)
            stem = path.stem
            output_path = emit_dir / f"{stem}.ps20.pso"
            output_path.write_bytes(result["output_bytecode"])
            base["output_file"] = str(output_path)
            base["output_sha256"] = hashlib.sha256(result["output_bytecode"]).hexdigest()
            base["fallback_relative_path"] = (
                fallback_prefix.replace("/", "\\") + "\\" + output_path.name
            )
    else:
        base["status"] = "requires_rewrite_or_manual_fallback"
    return base


def _self_test() -> None:
    # A small valid SM3 shader using only ps_2_0 operations. Inputs:
    # v0 = TEXCOORD0 -> t0, v1 = COLOR0 -> v0.
    words = [PS3_VERSION]
    emit_instruction(words, OP_DCL,
        (DCL_TOKEN_MARKER | USAGE_TEXCOORD | (0 << 16)),
        make_register(REG_INPUT, 0))
    emit_instruction(words, OP_DCL,
        (DCL_TOKEN_MARKER | USAGE_COLOR | (0 << 16)),
        make_register(REG_INPUT, 1))
    emit_instruction(words, OP_DCL,
        (DCL_TOKEN_MARKER | (2 << 27)),
        make_register(REG_SAMPLER, 0))
    assert (DCL_TOKEN_MARKER | USAGE_TEXCOORD) == 0x80000005
    assert (DCL_TOKEN_MARKER | (2 << 27)) == 0x90000000
    emit_instruction(words, OP_MOV,
        make_register(REG_TEMP, 0),
        make_source(REG_INPUT, 0))
    emit_instruction(words, OP_TEX,
        make_register(REG_TEMP, 1),
        make_source(REG_TEMP, 0),
        make_source(REG_SAMPLER, 0))
    emit_instruction(words, 2,
        make_register(REG_TEMP, 2),
        make_source(REG_TEMP, 1),
        make_source(REG_INPUT, 1))
    emit_instruction(words, OP_MOV,
        make_register(REG_COLOROUT, 0),
        make_source(REG_TEMP, 2))
    words.append(OP_END)

    source = struct.pack("<" + "I" * len(words), *words)
    audit = audit_and_lower_ps3(source)
    assert audit["eligible"], audit["reasons"]
    lowered = audit["output_bytecode"]
    lowered_words = list(struct.unpack("<" + "I" * (len(lowered) // 4), lowered))
    assert lowered_words[0] == PS2_VERSION
    # The first DCL input destination is now a t0 register (type 3).
    first_dcl_dest = lowered_words[3]
    assert reg_type(first_dcl_dest) == REG_TEXTURE and reg_number(first_dcl_dest) == 0
    # The second DCL input destination is now v0 (type 1).
    second_dcl_dest = lowered_words[6]
    assert reg_type(second_dcl_dest) == REG_INPUT and reg_number(second_dcl_dest) == 0
    # The source reference to original v0 is remapped to t0.
    mov_source = lowered_words[12]
    assert reg_type(mov_source) == REG_TEXTURE and reg_number(mov_source) == 0
    # The later source reference to original v1 is remapped to v0.
    add_source = lowered_words[20]
    assert reg_type(add_source) == REG_INPUT and reg_number(add_source) == 0

    # Legalize a final arithmetic oC0 write through a fresh temporary.
    direct_output_words = [PS3_VERSION]
    emit_instruction(
        direct_output_words, 5,
        make_register(REG_COLOROUT, 0),
        make_source(REG_CONST, 0),
        make_source(REG_CONST, 1),
    )
    direct_output_words.append(OP_END)
    direct_output = struct.pack("<" + "I" * len(direct_output_words), *direct_output_words)
    direct_output_result = audit_and_lower_ps3(direct_output)
    assert direct_output_result["eligible"], direct_output_result["reasons"]
    assert direct_output_result["source_normalization"]["applied"] is True
    assert direct_output_result["source_normalization"]["temporary_register"] == 0
    assert struct.unpack_from("<I", direct_output_result["output_bytecode"])[0] == PS2_VERSION

    # A non-final output write must not be rewritten because instruction order matters.
    nonfinal_words = [PS3_VERSION]
    emit_instruction(
        nonfinal_words, 5,
        make_register(REG_COLOROUT, 0),
        make_source(REG_CONST, 0),
        make_source(REG_CONST, 1),
    )
    emit_instruction(
        nonfinal_words, OP_MOV,
        make_register(REG_TEMP, 0),
        make_source(REG_CONST, 2),
    )
    nonfinal_words.append(OP_END)
    nonfinal_result = audit_and_lower_ps3(
        struct.pack("<" + "I" * len(nonfinal_words), *nonfinal_words)
    )
    assert not nonfinal_result["eligible"]
    assert nonfinal_result["source_normalization"]["applied"] is False

    # If all twelve ps_2_0 temporaries are occupied, do not invent a register.
    full_temps = [PS3_VERSION]
    for register in range(12):
        emit_instruction(
            full_temps, OP_MOV,
            make_register(REG_TEMP, register),
            make_source(REG_CONST, 0),
        )
    emit_instruction(
        full_temps, 5,
        make_register(REG_COLOROUT, 0),
        make_source(REG_TEMP, 0),
        make_source(REG_TEMP, 1),
    )
    full_temps.append(OP_END)
    full_temps_result = audit_and_lower_ps3(
        struct.pack("<" + "I" * len(full_temps), *full_temps)
    )
    assert not full_temps_result["eligible"]
    assert full_temps_result["source_normalization"]["applied"] is False
    assert "no unused ps_2_0 temporary" in full_temps_result["source_normalization"]["reason"]

    def pack_words(*items: int) -> bytes:
        return struct.pack("<" + "I" * len(items), *items)

    def one_shader(opcode: int, *operands: int) -> bytes:
        stream = [PS3_VERSION]
        emit_instruction(stream, opcode, *operands)
        stream.append(OP_END)
        return pack_words(*stream)

    # Reject SM3-only dynamic flow and gradient instructions.
    flow_shader = one_shader(
        41, make_source(REG_TEMP, 0), make_source(REG_TEMP, 1)
    )
    flow_result = audit_and_lower_ps3(flow_shader)
    assert not flow_result["eligible"] and any(
        "not in the ps_2_0 instruction set" in x for x in flow_result["reasons"]
    )

    dsx_shader = one_shader(
        91, make_register(REG_TEMP, 0), make_source(REG_TEMP, 1)
    )
    dsx_result = audit_and_lower_ps3(dsx_shader)
    assert not dsx_result["eligible"] and any(
        "not in the ps_2_0 instruction set" in x for x in dsx_result["reasons"]
    )

    # Reject r12, arbitrary swizzles and a masked oC0 write.
    high_temp_words = [PS3_VERSION]
    emit_instruction(high_temp_words, OP_MOV,
        make_register(REG_TEMP, 12), make_source(REG_CONST, 0))
    emit_instruction(high_temp_words, OP_MOV,
        make_register(REG_COLOROUT, 0), make_source(REG_TEMP, 12))
    high_temp_words.append(OP_END)
    assert not audit_and_lower_ps3(pack_words(*high_temp_words))["eligible"]

    arbitrary_swizzle = [PS3_VERSION]
    emit_instruction(arbitrary_swizzle, OP_MOV,
        make_register(REG_TEMP, 0),
        make_source(REG_CONST, 0, swizzle=0xE1))
    emit_instruction(arbitrary_swizzle, OP_MOV,
        make_register(REG_COLOROUT, 0), make_source(REG_TEMP, 0))
    arbitrary_swizzle.append(OP_END)
    assert not audit_and_lower_ps3(pack_words(*arbitrary_swizzle))["eligible"]

    masked_output = [PS3_VERSION]
    emit_instruction(masked_output, OP_MOV,
        make_register(REG_COLOROUT, 0, mask=0x7),
        make_source(REG_CONST, 0))
    masked_output.append(OP_END)
    assert not audit_and_lower_ps3(pack_words(*masked_output))["eligible"]

    # Reject PS3 input DCL flags that this semantic-remapping pass cannot preserve.
    flagged_dcl = [PS3_VERSION]
    emit_instruction(
        flagged_dcl, OP_DCL,
        DCL_TOKEN_MARKER | USAGE_TEXCOORD | (1 << 20),
        make_register(REG_INPUT, 0)
    )
    emit_instruction(flagged_dcl, OP_MOV,
        make_register(REG_COLOROUT, 0), make_source(REG_CONST, 0))
    flagged_dcl.append(OP_END)
    assert not audit_and_lower_ps3(pack_words(*flagged_dcl))["eligible"]

    # A declaration without D3DSP_DCL_USAGE's required bit-31 marker is invalid.
    missing_input_marker = [PS3_VERSION]
    emit_instruction(
        missing_input_marker, OP_DCL,
        USAGE_TEXCOORD,
        make_register(REG_INPUT, 0)
    )
    emit_instruction(
        missing_input_marker, OP_MOV,
        make_register(REG_COLOROUT, 0), make_source(REG_CONST, 0)
    )
    missing_input_marker.append(OP_END)
    missing_input_result = audit_and_lower_ps3(pack_words(*missing_input_marker))
    assert not missing_input_result["eligible"]
    assert any(
        "input v0 DCL is missing the DCL declaration marker bit" in reason
        for reason in missing_input_result["reasons"]
    )

    missing_sampler_marker = [PS3_VERSION]
    emit_instruction(
        missing_sampler_marker, OP_DCL,
        (2 << 27),
        make_register(REG_SAMPLER, 0)
    )
    missing_sampler_marker.append(OP_END)
    missing_sampler_result = audit_and_lower_ps3(pack_words(*missing_sampler_marker))
    assert not missing_sampler_result["eligible"]
    assert any(
        "sampler s0 DCL is missing the DCL declaration marker bit" in reason
        for reason in missing_sampler_result["reasons"]
    )

    # Matrix instructions need contiguous c# registers and cannot negate the matrix source.
    matrix_range = [PS3_VERSION]
    emit_instruction(matrix_range, 20,
        make_register(REG_TEMP, 0),
        make_source(REG_TEMP, 1),
        make_source(REG_CONST, 30))
    emit_instruction(matrix_range, OP_MOV,
        make_register(REG_COLOROUT, 0), make_source(REG_TEMP, 0))
    matrix_range.append(OP_END)
    range_result = audit_and_lower_ps3(pack_words(*matrix_range))
    assert not range_result["eligible"] and any(
        "constant range" in reason for reason in range_result["reasons"]
    )

    matrix_modifier = [PS3_VERSION]
    emit_instruction(matrix_modifier, 20,
        make_register(REG_TEMP, 0),
        make_source(REG_TEMP, 1),
        make_source(REG_CONST, 0, modifier=SOURCE_MOD_NEGATE))
    emit_instruction(matrix_modifier, OP_MOV,
        make_register(REG_COLOROUT, 0), make_source(REG_TEMP, 0))
    matrix_modifier.append(OP_END)
    modifier_result = audit_and_lower_ps3(pack_words(*matrix_modifier))
    assert not modifier_result["eligible"] and any(
        "modifier or swizzle on its matrix source" in reason
        for reason in modifier_result["reasons"]
    )

    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        source_path = root / "PS_3_0_SMOKE.bin"
        source_path.write_bytes(source)
        emit_dir = root / "IVLegacyFallbacks"
        record = audit_file(
            source_path,
            emit_dir=emit_dir,
            max_samplers=16,
            dependent_read_limit=3,
            fallback_prefix="IVLegacyFallbacks",
        )
        assert record["eligible"], record.get("reasons")
        assert record["source_fnv1a64"] == fnv1a64(source)
        map_path = root / "IVLegacyShaderFallbacks.ini"
        map_path.write_text(
            "[VertexShaderFallbacks]\\n"
            "FEDCBA9876543210=IVLegacyFallbacks\\smoke.vs20.vso\\n",
            encoding="utf-8",
        )
        original_map_text = map_path.read_text(encoding="utf-8")
        assert write_fallback_ini(map_path, [record], set()) == 0
        assert map_path.read_text(encoding="utf-8") == original_map_text
        count = write_fallback_ini(
            map_path, [record], {record["source_fnv1a64"]}
        )
        assert count == 1
        map_text = map_path.read_text(encoding="utf-8")
        assert f"{record['source_fnv1a64']}={record['fallback_relative_path']}" in map_text
        assert "[VertexShaderFallbacks]" in map_text
        assert "FEDCBA9876543210=IVLegacyFallbacks\\smoke.vs20.vso" in map_text

    print("PASS: conservative ps_3_0 to ps_2_0 downlevel and fallback-map self-tests")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", nargs="?", type=Path, help="A shader .bin/.pso file or capture directory")
    parser.add_argument("--emit-dir", type=Path, help="Write structurally eligible ps_2_0 candidates here")
    parser.add_argument("--fallback-ini", type=Path, help="Merge explicitly approved hashes into a runtime fallback map")
    parser.add_argument(
        "--approved-source-hash", action="append", default=[],
        help="Explicitly approve one 16-digit source FNV-1a hash after paired-interface and visual review",
    )
    parser.add_argument("--fallback-prefix", default="IVLegacyFallbacks",
                        help="Relative folder name stored in the fallback map")
    parser.add_argument("--report", type=Path, help="Write JSON audit report")
    parser.add_argument("--max-samplers", type=int, default=16)
    parser.add_argument("--dependent-read-limit", type=int, default=3,
                        help="Use 3 for the PS 2.0 dependent-read bound; use 0 only when device caps prove no limit")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        _self_test()
        return 0
    if args.input is None:
        parser.error("input is required unless --self-test is used")
    if args.fallback_ini and not args.emit_dir:
        parser.error("--fallback-ini requires --emit-dir")
    if args.approved_source_hash and not args.fallback_ini:
        parser.error("--approved-source-hash requires --fallback-ini")
    try:
        approved_source_hashes = normalize_approved_source_hashes(
            args.approved_source_hash
        )
        fallback_prefix = validate_fallback_prefix(args.fallback_prefix)
    except ValueError as exc:
        parser.error(str(exc))

    files = [args.input] if args.input.is_file() else sorted(
        p for p in args.input.glob("*.bin") if p.is_file()
    ) if args.input.is_dir() else []
    if not files:
        print(f"ERROR: no shader files found at {args.input}", file=sys.stderr)
        return 2

    records = []
    for path in files:
        try:
            records.append(audit_file(
                path,
                emit_dir=args.emit_dir,
                max_samplers=args.max_samplers,
                dependent_read_limit=args.dependent_read_limit,
                fallback_prefix=fallback_prefix,
            ))
        except (OSError, struct.error) as exc:
            records.append({
                "file": path.name,
                "status": "parse_error",
                "eligible": False,
                "reasons": [str(exc)],
            })

    report = {
        "schema_version": 1,
        "input": str(args.input),
        "audited_file_count": len(records),
        "eligible_count": sum(1 for r in records if r.get("eligible")),
        "rejected_count": sum(1 for r in records if not r.get("eligible")),
        "dependent_read_limit": args.dependent_read_limit,
        "max_samplers": args.max_samplers,
        "results": records,
        "scope_note": (
            "Only a constrained ps_3_0 pixel-shader subset is lowered. Vertex shaders, "
            "SM3-only instructions/features and unproven register/interface patterns "
            "are rejected. Emitted bytecode is structurally screened but must still be "
            "validated by D3D9 runtime/driver and rendered against the original material."
        ),
    }
    if args.fallback_ini:
        try:
            report["fallback_mapping_count"] = write_fallback_ini(
                args.fallback_ini, records, approved_source_hashes
            )
            report["fallback_ini"] = str(args.fallback_ini)
        except (OSError, ValueError) as exc:
            print(f"ERROR: could not write fallback map: {exc}", file=sys.stderr)
            return 1
    else:
        report["fallback_mapping_count"] = 0
        report["fallback_ini"] = None

    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    for record in records:
        print(f"{record['file']}: {record.get('status', 'error')}")
        for reason in record.get("reasons", []):
            print(f"  - {reason}")

    print(
        f"Audit complete: {report['eligible_count']} candidate(s), "
        f"{report['rejected_count']} rejected/unchanged."
    )
    return 0 if all(r.get("status") not in ("parse_error",) for r in records) else 1


if __name__ == "__main__":
    raise SystemExit(main())
