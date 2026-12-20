from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from repair_ps20_input_dcl import (  # noqa: E402
    OP_DCL, OP_END, PS2_VERSION, repair_ps20_input_dcl,
)


def pack(*words):
    return struct.pack("<" + "I" * len(words), *words)


def main():
    source = pack(
        PS2_VERSION,
        (2 << 24) | OP_DCL, 0x8000000A, 0x900F0000,
        (2 << 24) | 1, 0x800F0800, 0x90E40000,
        OP_END,
    )
    result, changed = repair_ps20_input_dcl(source)
    words = struct.unpack("<" + "I" * (len(result) // 4), result)
    assert changed == 1
    assert len(result) == len(source) - 4
    assert words[1] == (1 << 24) | OP_DCL
    assert words[2] == 0x900F0000
    assert words[-1] == OP_END
    print("PASS: PS 2.0 input DCL regression")


if __name__ == "__main__":
    main()
