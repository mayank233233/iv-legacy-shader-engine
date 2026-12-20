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

    # Already-lowered one-operand input DCL is idempotent.
    again, count = repair_ps20_input_dcl(fixed)
    assert count == 0 and again == fixed
    print("PASS: PS 2.0 input DCL lowering checks")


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
