#!/usr/bin/env python3
"""Build a first-playtest PS 3.0 -> PS 2.0 fallback set for GTA IV 1.0.4.0.

This is intentionally hash-locked to the nine pixel shaders captured from the
GMA 3100 target. Seven shaders receive semantic-preserving token rewrites. Two known unsupported shaders receive one-pass, material-preserving approximations.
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
OP_DEF = 81
D3DDECLUSAGE_TEXCOORD = 5
D3DDECLUSAGE_COLOR = 10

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
DEPTH_APPROX = {
    "E5B061EC6BC2B3AC": 248,
}
APPROX = {
    "067296A09097C74C": (636, "stipple_base_texture_tint"),
    "41E651FF2F5D948A": (4872, "single_pass_albedo_vertex_tint"),
}
EXPECTED = {**DIRECT, **DEPTH_APPROX, **{k: v[0] for k, v in TEMP_OUTPUT.items()}, **{k: v[0] for k, v in APPROX.items()}}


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


def replace_register(token: int, target_type: int, target_index: int) -> int:
    """Change only register type/index, preserving masks, swizzles and modifiers."""
    type_bits = ((target_type & 0x7) << 28) | ((target_type & 0x18) << 8)
    return (token & ~(0x70001800 | 0x7FF)) | type_bits | (target_index & 0x7FF)


def ps2_input_target(declaration: Instruction) -> tuple[int, int]:
    if declaration.opcode != OP_DCL or len(declaration.operands) != 2:
        raise ValueError("not a two-operand input declaration")
    usage_token, destination = declaration.operands
    if reg_type(destination) != 1:
        raise ValueError("PS3 semantic declaration does not target generic input v#")
    usage = usage_token & 0xF
    usage_index = (usage_token >> 16) & 0xF
    if usage == D3DDECLUSAGE_TEXCOORD:
        if usage_index >= 8:
            raise ValueError(f"TEXCOORD{usage_index} has no ps_2_0 t# register")
        return 3, usage_index
    if usage == D3DDECLUSAGE_COLOR:
        if usage_index >= 2:
            raise ValueError(f"COLOR{usage_index} has no ps_2_0 v# register")
        return 1, usage_index
    raise ValueError(f"unsupported ps_2_0 input semantic usage={usage} index={usage_index}")


def rewrite_input_declarations(instructions: list[Instruction]) -> tuple[list[Instruction], dict[int, tuple[int, int]]]:
    """Convert PS3 semantic v# inputs to PS2 v# colors and t# texcoords."""
    mapping: dict[int, tuple[int, int]] = {}
    rewritten: list[Instruction] = []
    for inst in instructions:
        if inst.opcode == OP_DCL and len(inst.operands) == 2 and reg_type(inst.operands[1]) == 1:
            source_index = reg_num(inst.operands[1])
            target = ps2_input_target(inst)
            if source_index in mapping and mapping[source_index] != target:
                raise ValueError(f"PS3 input v{source_index} has conflicting semantics")
            mapping[source_index] = target
            destination = replace_register(inst.operands[1], target[0], target[1])
            # PS 2.0 input/texture DCL is a two-parameter instruction:
            # declaration token 0x80000000 followed by the v#/t# destination.
            rewritten.append(Instruction(0x02000000 | OP_DCL, (0x80000000, destination), inst.offset))
        else:
            rewritten.append(inst)

    final: list[Instruction] = []
    for inst in rewritten:
        if inst.opcode in (OP_DCL, OP_DEF):
            final.append(inst)
            continue
        if inst.opcode not in (OP_MOV, OP_MUL, OP_TEXLD):
            final.append(inst)
            continue
        operands = list(inst.operands)
        for index in range(1, len(operands)):
            token = operands[index]
            if reg_type(token) == 1:
                source_index = reg_num(token)
                if source_index not in mapping:
                    raise ValueError(f"shader reads undeclared/unmapped PS3 input v{source_index}")
                target_type, target_index = mapping[source_index]
                operands[index] = replace_register(token, target_type, target_index)
        final.append(Instruction(inst.token, tuple(operands), inst.offset))
    return final, mapping


def source_token_from_dcl(declaration: Instruction) -> int:
    target_type, target_index = ps2_input_target(declaration)
    destination = replace_register(declaration.operands[1], target_type, target_index)
    return replace_register((destination & 0xFF00FFFF) | 0x00E40000, target_type, target_index)


def lower_simple(source_hash: str, data: bytes, check_expected_size: bool = True) -> tuple[bytes, str]:
    _, original_instructions = parse_ps(data, PS30)
    instructions, _ = rewrite_input_declarations(original_instructions)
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
    rewritten: list[Instruction] = []
    for inst in instructions:
        if inst is outputs[0]:
            operands = list(inst.operands)
            operands[0] = 0x800F0001
            rewritten.append(Instruction(inst.token, tuple(operands), inst.offset))
        else:
            rewritten.append(inst)
    rewritten.append(Instruction(0x02000001, (0x800F0800, 0x80E40001), -1))
    out = strip_comments_and_rebuild(rewritten, PS20)
    return struct.pack("<%dI" % len(out), *out), "faithful_output_rewrite"


def lower_depth_preserving(source_hash: str, data: bytes) -> tuple[bytes, str]:
    if len(data) != DEPTH_PRESERVE[source_hash]:
        raise ValueError(f"{source_hash}: source size changed")
    _, original_instructions = parse_ps(data, PS30)
    instructions, _ = rewrite_input_declarations(original_instructions)
    opcodes = [inst.opcode for inst in instructions]
    if opcodes.count(OP_DEF) != 1 or opcodes.count(OP_TEXLD) != 1 or opcodes.count(OP_MOV) != 2:
        raise ValueError(f"{source_hash}: unexpected depth shader instruction shape")
    color_writes = [inst for inst in instructions if inst.opcode == OP_MOV and inst.operands and output_color_dest(inst.operands[0])]
    depth_writes = [inst for inst in instructions if inst.opcode == OP_MOV and inst.operands and reg_type(inst.operands[0]) == 9]
    if len(color_writes) != 1 or len(depth_writes) != 1:
        raise ValueError(f"{source_hash}: expected one oC0 and one oDepth write")
    out = strip_comments_and_rebuild(instructions, PS20)
    return struct.pack("<%dI" % len(out), *out), "faithful_depth_output"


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

    texcoord = find_approx_decl(instructions, D3DDECLUSAGE_TEXCOORD, 0)
    colour = find_approx_decl(instructions, D3DDECLUSAGE_COLOR, 0)
    sampler = find_sampler0_decl(instructions)
    # PS 2.0 input/texture DCL uses 0x80000000 plus the destination token.
    # Do not copy the PS 3.0 dcl_usage semantic token.
    texcoord_dcl = Instruction(0x02000000 | OP_DCL, (0x80000000, replace_register(texcoord.operands[1], 3, 0)), texcoord.offset)
    colour_destination = replace_register(colour.operands[1], 1, 0)
    # The 41E651... source declares COLOR0 with a partial x/w mask (0x9).
    # The GMA 3100 rejected the emitted PS2 shader; use a full v0 declaration
    # mask while retaining the actual source swizzle derived from the original.
    colour_destination = (colour_destination & ~0x000F0000) | 0x000F0000
    colour_dcl = Instruction(0x02000000 | OP_DCL, (0x80000000, colour_destination), colour.offset)
    texcoord_src = source_token_from_dcl(texcoord)
    colour_src = source_token_from_dcl(colour)
    out = [PS20]
    for inst in (texcoord_dcl, colour_dcl, sampler):
        out.extend([inst.token, *inst.operands])
    out.extend(encode_instruction(OP_TEXLD, [0x800F0000, texcoord_src, 0xA0E40800]))
    out.extend(encode_instruction(OP_MUL, [0x800F0000, 0x80E40000, colour_src]))
    out.extend(encode_instruction(OP_MOV, [0x800F0800, 0x80E40000]))
    out.append(END)
    return struct.pack("<%dI" % len(out), *out), recipe


def lower_depth_approx(source_hash: str, data: bytes) -> tuple[bytes, str]:
    """Replace the rejected oDepth write with a sampled-depth color output."""
    if len(data) != DEPTH_APPROX[source_hash]:
        raise ValueError(f"{source_hash}: source size changed")
    _, instructions = parse_ps(data, PS30)
    texcoord = find_approx_decl(instructions, D3DDECLUSAGE_TEXCOORD, 0)
    sampler = find_sampler0_decl(instructions)
    texture_reads = [inst for inst in instructions if inst.opcode == OP_TEXLD]
    color_writes = [
        inst for inst in instructions
        if inst.operands and output_color_dest(inst.operands[0])
    ]
    depth_writes = [
        inst for inst in instructions
        if inst.operands and reg_type(inst.operands[0]) == 9
    ]
    if len(texture_reads) != 1 or len(color_writes) != 1 or len(depth_writes) != 1:
        raise ValueError(f"{source_hash}: unexpected depth-map shader shape")

    texcoord_dcl = Instruction(
        0x02000000 | OP_DCL,
        (0x80000000, replace_register(texcoord.operands[1], 3, 0)),
        texcoord.offset,
    )
    texture_coord = source_token_from_dcl(texcoord)
    out = [PS20]
    for inst in (texcoord_dcl, sampler):
        out.extend([inst.token, *inst.operands])
    out.extend(encode_instruction(OP_TEXLD, [0x800F0000, texture_coord, 0xA0E40800]))
    out.extend(encode_instruction(OP_MOV, [0x800F0800, 0x80E40000]))
    out.append(END)
    return struct.pack("<%dI" % len(out), *out), "depth_sample_color_approximation"


def validate_ps20(data: bytes) -> None:
    _, instructions = parse_ps(data, PS20)
    allowed = {OP_DCL, OP_DEF, OP_MOV, OP_MUL, OP_TEXLD}
    arithmetic_slots = 0
    texture_slots = 0
    declared_inputs: set[tuple[int, int]] = set()
    declared_samplers: set[int] = set()
    for inst in instructions:
        if inst.opcode not in allowed:
            raise ValueError(f"generated shader contains unexpected opcode {inst.opcode}")
        if inst.opcode == OP_DCL:
            if len(inst.operands) != 2:
                raise ValueError("PS2 DCL must have declaration and destination operands")
            declaration_token, dcl_dest = inst.operands
            dtype, index = reg_type(dcl_dest), reg_num(dcl_dest)
            if dtype == 10:
                # Sampler DCL: 0x9xxxxxxx texture-type token, then s# destination.
                sampler_type = (declaration_token >> 27) & 0xF
                if (declaration_token & 0x80000000) == 0 or (declaration_token & 0x07FFFFFF) != 0:
                    raise ValueError("malformed PS2 sampler texture-type token")
                if sampler_type != 2:
                    raise ValueError("this fallback set only supports 2D sampler declarations")
                if index >= 16:
                    raise ValueError("PS2 sampler register exceeds s0-s15")
                declared_samplers.add(index)
            else:
                # Input/texture DCL: instruction length 2, 0x80000000 declaration,
                # and v#/t# destination. The one-operand form is invalid for PS 2.0.
                if declaration_token != 0x80000000:
                    raise ValueError("malformed PS2 input/texture declaration token")
                if dtype == 1:
                    if index >= 2:
                        raise ValueError("PS2 input color register exceeds v0-v1")
                    declared_inputs.add((1, index))
                elif dtype == 3:
                    if index >= 8:
                        raise ValueError("PS2 texture coordinate register exceeds t0-t7")
                    declared_inputs.add((3, index))
                else:
                    raise ValueError(
                        f"PS2 input DCL has unsupported destination register type {dtype}")
        elif inst.opcode == OP_DEF:
            if len(inst.operands) != 5 or reg_type(inst.operands[0]) != 2 or reg_num(inst.operands[0]) >= 32:
                raise ValueError("invalid PS2 DEF constant")
        else:
            if not inst.operands:
                raise ValueError("instruction has no destination")
            arithmetic_slots += inst.opcode != OP_TEXLD
            texture_slots += inst.opcode == OP_TEXLD
            dst = inst.operands[0]
            dtype, dindex = reg_type(dst), reg_num(dst)
            if dtype == 0 and dindex >= 12:
                raise ValueError("PS2 temporary register exceeds native 12-temp capability")
            if dtype == 8 and dindex != 0:
                raise ValueError("only oC0 is supported by the target's single render target")
            if dtype == 9 and dindex != 0:
                raise ValueError("invalid PS2 depth output register")
            if dtype not in (0, 8, 9):
                raise ValueError(f"unsupported PS2 instruction destination register type {dtype}")
            for source in inst.operands[1:]:
                stype, sindex = reg_type(source), reg_num(source)
                if stype == 0:
                    if sindex >= 12:
                        raise ValueError("PS2 source temporary exceeds native 12-temp capability")
                elif stype == 1:
                    if sindex >= 2 or (1, sindex) not in declared_inputs:
                        raise ValueError("PS2 source v# is not declared by a COLOR semantic")
                elif stype == 2:
                    if sindex >= 32:
                        raise ValueError("PS2 constant register exceeds c0-c31")
                elif stype == 3:
                    if sindex >= 8 or (3, sindex) not in declared_inputs:
                        raise ValueError("PS2 source t# is not declared by a TEXCOORD semantic")
                elif stype == 10:
                    if sindex >= 16 or sindex not in declared_samplers:
                        raise ValueError("PS2 sampler source is not declared")
                else:
                    raise ValueError(f"unsupported PS2 source register type {stype}")
    if arithmetic_slots > 64 or texture_slots > 32:
        raise ValueError(f"PS2 instruction slots exceeded: arithmetic={arithmetic_slots}, texture={texture_slots}")
    outputs = [i for i in instructions if i.operands and output_color_dest(i.operands[0])]
    if len(outputs) != 1:
        raise ValueError("generated pixel shader must write oC0 exactly once")


def self_test() -> None:
    fake = [PS30]
    fake.extend(encode_instruction(OP_DCL, [0x8000000A, 0x900F0000]))
    fake.extend(encode_instruction(OP_DCL, [0x80000005, 0x90030001]))
    fake.extend(encode_instruction(OP_DCL, [0x90000000, 0xA00F0800]))
    fake.extend(encode_instruction(OP_TEXLD, [0x800F0000, 0x90E40001, 0xA0E40800]))
    fake.extend(encode_instruction(OP_MUL, [0x800F0800, 0x80E40000, 0x90E40000]))
    fake.append(END)
    lowered, _ = lower_simple(
        "256F90B33236BB2C",
        struct.pack("<%dI" % len(fake), *fake),
        check_expected_size=False,
    )
    _, out_instructions = parse_ps(lowered, PS20)
    dcls = [i for i in out_instructions if i.opcode == OP_DCL]
    assert len(dcls[0].operands) == 2 and dcls[0].token == (0x02000000 | OP_DCL)
    assert len(dcls[1].operands) == 2 and dcls[1].token == (0x02000000 | OP_DCL)
    assert dcls[0].operands[0] == 0x80000000 and dcls[1].operands[0] == 0x80000000
    assert reg_type(dcls[0].operands[1]) == 1 and reg_num(dcls[0].operands[1]) == 0
    assert reg_type(dcls[1].operands[1]) == 3 and reg_num(dcls[1].operands[1]) == 0
    assert len(dcls[2].operands) == 2
    assert ((dcls[2].operands[0] >> 27) & 0xF) == 2
    assert reg_type(dcls[2].operands[1]) == 10
    texld = next(i for i in out_instructions if i.opcode == OP_TEXLD)
    assert reg_type(texld.operands[1]) == 3 and reg_num(texld.operands[1]) == 0
    validate_ps20(lowered)

    # Reject the malformed one-operand DCL emitted by the previous converter.
    malformed = struct.pack("<4I", PS20, 0x01000000 | OP_DCL, 0x900F0000, END)
    try:
        validate_ps20(malformed)
    except ValueError:
        pass
    else:
        raise AssertionError("one-operand PS2 DCL was incorrectly accepted")

    # Exercise the exact partial COLOR0 declaration-mask case found in 41E...
    approx_source = [PS30]
    approx_instruction_words = []
    approx_instruction_words.extend(encode_instruction(OP_DCL, [0x80000005, 0x90030000]))
    approx_instruction_words.extend(encode_instruction(OP_DCL, [0x8000000A, 0x90090001]))
    approx_instruction_words.extend(encode_instruction(OP_DCL, [0x90000000, 0xA00F0800]))
    approx_instruction_words.extend(encode_instruction(OP_TEXLD, [0x800F0000, 0x90E40000, 0xA0E40800]))
    approx_instruction_words.extend(encode_instruction(OP_MUL, [0x800F0000, 0x80E40000, 0x90E40001]))
    approx_instruction_words.extend(encode_instruction(OP_MOV, [0x800F0800, 0x80E40000]))
    target_words = APPROX["41E651FF2F5D948A"][0] // 4
    padding_words = target_words - (1 + len(approx_instruction_words) + 1) - 1
    approx_source.extend([(padding_words << 16) | COMMENT, *([0] * padding_words)])
    approx_source.extend(approx_instruction_words)
    approx_source.append(END)
    approx_bytes = struct.pack("<%dI" % len(approx_source), *approx_source)
    lowered_approx, _ = lower_approx("41E651FF2F5D948A", approx_bytes)
    _, approx_instructions = parse_ps(lowered_approx, PS20)
    approx_dcls = [i for i in approx_instructions if i.opcode == OP_DCL]
    assert ((approx_dcls[1].operands[1] >> 16) & 0xF) == 0xF
    validate_ps20(lowered_approx)

    # Exercise the depth-map approximation without writing the rejected oDepth register.
    depth_source = [PS30]
    depth_source.extend(encode_instruction(OP_DEF, [0xA00F0000, 0x3F800000, 0, 0, 0]))
    depth_source.extend(encode_instruction(OP_DCL, [0x80000005, 0x90030000]))
    depth_source.extend(encode_instruction(OP_DCL, [0x90000000, 0xA00F0800]))
    depth_source.extend(encode_instruction(OP_MOV, [0x800F0800, 0xA0140000]))
    depth_source.extend(encode_instruction(OP_TEXLD, [0x800F0000, 0x90E40000, 0xA0E40800]))
    depth_source.extend(encode_instruction(OP_MOV, [0x900F0800, 0x80000000]))
    depth_source.append(END)
    depth_bytes = struct.pack("<%dI" % len(depth_source), *depth_source)
    depth_words = list(struct.unpack("<%dI" % (len(depth_bytes) // 4), depth_bytes))
    padding_words = (DEPTH_PRESERVE["E5B061EC6BC2B3AC"] // 4) - len(depth_words) - 1
    depth_padded = [depth_words[0], (padding_words << 16) | COMMENT, *([0] * padding_words), *depth_words[1:]]
    depth_bytes = struct.pack("<%dI" % len(depth_padded), *depth_padded)
    lowered_depth, _ = lower_depth_approx("E5B061EC6BC2B3AC", depth_bytes)
    _, depth_instructions = parse_ps(lowered_depth, PS20)
    assert any(i.opcode == OP_TEXLD for i in depth_instructions)
    assert sum(i.opcode == OP_MOV and output_color_dest(i.operands[0]) for i in depth_instructions) == 1
    assert not any(i.operands and reg_type(i.operands[0]) == 9 for i in depth_instructions)
    validate_ps20(lowered_depth)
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
            if source_hash in DEPTH_APPROX:
                lowered, classification = lower_depth_approx(source_hash, raw)
            elif source_hash in DIRECT or source_hash in TEMP_OUTPUT:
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
        "; Seven entries use semantic-preserving PS2 rewrites; two are one-pass\n"
        "; approximations scoped to exact source hashes. One depth fallback\n"
        "; writes sampled depth to color instead of oDepth. Not driver-tested or\n"
        "; certified visually equivalent.\n"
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
