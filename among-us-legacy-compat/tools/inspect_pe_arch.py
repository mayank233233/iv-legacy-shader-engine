#!/usr/bin/env python3
"""Read-only PE architecture inspector; never executes or modifies the target."""
import argparse
import struct
import sys
from pathlib import Path

def inspect(path: Path) -> int:
    try:
        data = path.read_bytes()
    except OSError as exc:
        print("ERROR:", exc)
        return 2
    if len(data) < 0x40 or data[:2] != b"MZ":
        print("ERROR: Not a valid PE executable.")
        return 2
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if pe + 26 > len(data) or data[pe:pe + 4] != b"PE\0\0":
        print("ERROR: Missing or truncated PE header.")
        return 2
    machine = struct.unpack_from("<H", data, pe + 4)[0]
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    machine_names = {0x014C: "x86", 0x8664: "x64", 0x01C0: "ARM", 0xAA64: "ARM64"}
    format_names = {0x10B: "PE32", 0x20B: "PE32+"}
    print("FILE:", path)
    print("MACHINE:", machine_names.get(machine, "unknown 0x%04X" % machine))
    print("FORMAT:", format_names.get(magic, "unknown 0x%04X" % magic))
    if machine == 0x8664 or magic == 0x20B:
        print("RESULT: 64-bit executable. It cannot run on 32-bit Windows.")
        return 1
    if machine == 0x014C and magic == 0x10B:
        print("RESULT: 32-bit x86 executable. Architecture is not the blocker.")
        return 0
    print("RESULT: Unsupported or unrecognized executable architecture.")
    return 1

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    sys.exit(inspect(parser.parse_args().executable))
