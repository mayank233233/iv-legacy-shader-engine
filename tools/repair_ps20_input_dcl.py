#!/usr/bin/env python3
"""Repair PS 2.0 input DCL instructions emitted with the PS 3.0 semantic form.

The PS 3.0 source form carries a usage token plus a destination register.
After the semantic has been mapped to a PS 2.0 v# or t# register, the PS 2.0
input declaration is a single-register DCL. Sampler DCL instructions retain
their declaration token and are deliberately left unchanged.
"""
from __future__ import annotations

import argparse
import struct
from pathlib import Path

PS2_VERSION = 0xFFFF0200
OP_DCL = 31
OP_COMMENT = 0xFFFE
OP_END = 0xFFFF
CTAB_FOURCC = 0x42415443
CTAB_HEADER_SIZE = 28
PS3_TARGET = b"ps_3_0"
PS2_TARGET = b"ps_2_0"
REG_INPUT = 1
REG_TEXTURE = 3


class RepairError(ValueError):
    pass


def register_type(token: int) -> int:
    return ((token & 0x70000000) >> 28) | ((token & 0x00001800) >> 8)


def repair_ps20_input_dcl(data: bytes) -> tuple[bytes, int]:
    if len(data) < 8 or len(data) % 4:
        raise RepairError("bytecode must be DWORD-aligned and contain a version plus END")
    words = list(struct.unpack("<" + "I" * (len(data) // 4), data))
    if words[0] != PS2_VERSION:
        raise RepairError(f"expected ps_2_0 token 0x{PS2_VERSION:08X}")

    output = [words[0]]
    cursor = 1
    repaired = 0
    found_end = False
    while cursor < len(words):
        token = words[cursor]
        cursor += 1
        opcode = token & 0xFFFF
        count = (token >> 24) & 0xF
        if opcode == OP_END:
            if count:
                raise RepairError("END instruction has unexpected parameter count")
            output.append(token)
            found_end = True
            if any(words[cursor:]):
                raise RepairError("non-zero DWORDs follow END")
            break
        if opcode == OP_COMMENT:
            comment_length = (token >> 16) & 0x7FFF
            if comment_length > len(words) - cursor:
                raise RepairError("COMMENT payload runs past end of bytecode")
            output.append(token)
            output.extend(words[cursor:cursor + comment_length])
            cursor += comment_length
            continue
        if count > len(words) - cursor:
            raise RepairError("instruction operands run past end of bytecode")
        operands = words[cursor:cursor + count]
        cursor += count

        if opcode == OP_DCL and count == 2:
            declaration, destination = operands
            destination_type = register_type(destination)
            if destination_type in (REG_INPUT, REG_TEXTURE):
                if not (declaration & 0x80000000):
                    raise RepairError("input DCL semantic token is missing its marker bit")
                if token & 0xF0000000:
                    raise RepairError("input DCL instruction has reserved/predication bits")
                token = (token & ~(0xF << 24)) | (1 << 24)
                operands = [destination]
                repaired += 1

        output.append(token)
        output.extend(operands)

    if not found_end:
        raise RepairError("missing END token")
    return struct.pack("<" + "I" * len(output), *output), repaired


def retarget_ps20_ctab_metadata(data: bytes) -> tuple[bytes, int]:
    """Retarget CTAB version/target metadata after PS 3.0 -> PS 2.0 lowering.

    D3DXSHADER_CONSTANTTABLE records both a shader Version DWORD and a Target
    string. Keep the COMMENT size and all unrelated bytes unchanged.
    """
    if len(data) < 8 or len(data) % 4:
        raise RepairError("bytecode must be DWORD-aligned and contain a version plus END")
    words = list(struct.unpack("<" + "I" * (len(data) // 4), data))
    if words[0] != PS2_VERSION:
        raise RepairError(f"expected ps_2_0 token 0x{PS2_VERSION:08X}")

    output = bytearray(data)
    cursor = 1
    found_end = False
    retargeted = 0
    while cursor < len(words):
        token = words[cursor]
        cursor += 1
        opcode = token & 0xFFFF
        if opcode == OP_END:
            if ((token >> 24) & 0xF) != 0:
                raise RepairError("END instruction has unexpected parameter count")
            found_end = True
            if any(words[cursor:]):
                raise RepairError("non-zero DWORDs follow END")
            break
        if opcode == OP_COMMENT:
            comment_length = (token >> 16) & 0x7FFF
            if comment_length > len(words) - cursor:
                raise RepairError("COMMENT payload runs past end of bytecode")
            if comment_length and words[cursor] == CTAB_FOURCC:
                # Payload word 0 is the CTAB FourCC. Offsets in the D3DX
                # constant-table header are relative to the following struct.
                if comment_length < 1 + CTAB_HEADER_SIZE // 4:
                    raise RepairError("CTAB comment is shorter than its fixed header")
                header_word = cursor + 1
                header_byte = header_word * 4
                comment_end = (cursor + comment_length) * 4
                struct_size = words[header_word]
                if struct_size < CTAB_HEADER_SIZE or struct_size > comment_end - header_byte:
                    raise RepairError("CTAB structure size is outside its comment payload")
                version_word = header_word + 2
                target_offset = words[header_word + 6]
                payload_struct_bytes = comment_end - header_byte
                if target_offset < struct_size or target_offset >= payload_struct_bytes:
                    raise RepairError("CTAB target offset is outside its string payload")
                target_byte = header_byte + target_offset
                terminator = output.find(b"\x00", target_byte, comment_end)
                if terminator < 0:
                    raise RepairError("CTAB target string is not NUL-terminated inside COMMENT")
                target = bytes(output[target_byte:terminator])
                version = words[version_word]
                if version == 0xFFFF0300 and target == PS3_TARGET:
                    struct.pack_into("<I", output, version_word * 4, PS2_VERSION)
                    output[target_byte + 3] = ord("2")
                    retargeted += 1
                elif version == PS2_VERSION and target == PS2_TARGET:
                    pass
                else:
                    raise RepairError(
                        f"unsupported or inconsistent CTAB metadata: version=0x{version:08X}, "
                        f"target={target!r}"
                    )
            cursor += comment_length
            continue
        count = (token >> 24) & 0xF
        if count > len(words) - cursor:
            raise RepairError("instruction operands run past end of bytecode")
        cursor += count

    if not found_end:
        raise RepairError("missing END token")
    return bytes(output), retargeted


def _self_test() -> None:
    # PS3 semantic COLOR0 has already been remapped to PS2 v0. The PS2 DCL
    # must contain one operand (the register), not the PS3 usage + register.
    color0 = [
        PS2_VERSION,
        (2 << 24) | OP_DCL, 0x8000000A, 0x900F0000,
        (2 << 24) | 1, 0x800F0800, 0x90E40000,
        OP_END,
    ]
    packed = struct.pack("<" + "I" * len(color0), *color0)
    fixed, count = repair_ps20_input_dcl(packed)
    fixed_words = struct.unpack("<" + "I" * (len(fixed) // 4), fixed)
    assert count == 1
    assert fixed_words[1] == (1 << 24) | OP_DCL
    assert fixed_words[2] == 0x900F0000
    assert len(fixed) == len(packed) - 4

    # Sampler declarations keep their two operands; do not rewrite them.
    sampler = [
        PS2_VERSION,
        (2 << 24) | OP_DCL, 0x90000000, 0xA00F0800,
        OP_END,
    ]
    sampler_bytes = struct.pack("<" + "I" * len(sampler), *sampler)
    unchanged, count = repair_ps20_input_dcl(sampler_bytes)
    assert count == 0 and unchanged == sampler_bytes

    # COMMENT payloads are opaque DWORD data, not instructions. Preserve them
    # verbatim, even when their contents resemble DCL instruction tokens.
    payload = [(2 << 24) | OP_DCL, 0x8000000A, 0x900F0000]
    comment = (len(payload) << 16) | OP_COMMENT
    with_comment = [PS2_VERSION, comment, *payload,
                    (2 << 24) | OP_DCL, 0x8000000A, 0x900F0000, OP_END]
    comment_bytes = struct.pack("<" + "I" * len(with_comment), *with_comment)
    comment_fixed, comment_count = repair_ps20_input_dcl(comment_bytes)
    comment_words = list(struct.unpack("<" + "I" * (len(comment_fixed) // 4), comment_fixed))
    assert comment_count == 1
    assert comment_words[1] == comment and comment_words[2:5] == payload
    assert comment_words[5] == (1 << 24) | OP_DCL
    assert comment_words[6] == 0x900F0000

    # CTAB stores both the shader Version DWORD and a Target string.
    ctab_words = [
        PS2_VERSION,
        (10 << 16) | OP_COMMENT,
        CTAB_FOURCC,
        28, 32, 0xFFFF0300, 0, 0, 0, 28,
        0x335F7370, 0x0000305F,  # "ps_3_0\0"
        OP_END,
    ]
    ctab_bytes = struct.pack("<" + "I" * len(ctab_words), *ctab_words)
    ctab_fixed, ctab_count = retarget_ps20_ctab_metadata(ctab_bytes)
    assert ctab_count == 1
    assert struct.unpack_from("<I", ctab_fixed, 20)[0] == PS2_VERSION
    assert ctab_fixed[40:47] == b"ps_2_0\0"
    ctab_again, ctab_again_count = retarget_ps20_ctab_metadata(ctab_fixed)
    assert ctab_again_count == 0 and ctab_again == ctab_fixed

    # Already-lowered one-operand input DCL is idempotent.
    again, count = repair_ps20_input_dcl(fixed)
    assert count == 0 and again == fixed
    print("PASS: PS 2.0 input DCL and CTAB metadata checks")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", nargs="?", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        _self_test()
        return 0
    if args.input is None or args.output is None:
        parser.error("input and --output are required unless --self-test is used")
    try:
        fixed, count = repair_ps20_input_dcl(args.input.read_bytes())
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(fixed)
    except (OSError, RepairError) as exc:
        parser.error(str(exc))
    print(f"Repaired {count} PS 2.0 input DCL instruction(s): {args.output} ({len(fixed)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
